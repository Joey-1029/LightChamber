// OpenCV 交互层。保留关卡模板，维护玩家当前操作的关卡副本，并使用求值回调刷新光路。
#include "light_maze_ui.hpp"

#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include "rotation_input.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace light_maze_ui {
namespace {
constexpr char window[] = "Light Maze";
constexpr int hudHeight = 80;
constexpr double pickRadius = 12.0;
constexpr double radiansPerDegree = 3.14159265358979323846 / 180.0;
constexpr double turnSpeed = 18.0;  // 度/秒。按住 Shift 时降速，便于在双镜关卡微调。
constexpr double fineSpeed = 2.0;

Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(Point a, double k) { return {a.x * k, a.y * k}; }
double dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
// 几何运算使用 double，提交给 OpenCV 的像素绘制命令时才四舍五入。
cv::Point pixel(Point a) { return {cvRound(a.x), cvRound(a.y)}; }
double mirrorDegrees(const Surface& mirror) {
    const Point edge = mirror.b - mirror.a;
    return std::atan2(edge.y, edge.x) / radiansPerDegree;
}

// 点到有限镜面的距离平方。投影超出线段时，钳制参数使最近点落在相应端点。
double distanceSquared(Point p, const Surface& surface) {
    const Point edge = surface.b - surface.a;
    const double lengthSquared = dot(edge, edge);
    // 未钳制的参数表示投影点在直线上的相对位置，例如 0.5 对应镜面中点。若线段退化，直接取 a 作为最近点。
    const double t = lengthSquared > 0
        ? std::max(0.0, std::min(1.0, dot(p - surface.a, edge) / lengthSquared))
        : 0.0;
    const Point difference = p - (surface.a + edge * t);
    return dot(difference, difference);
}

// 一个 Game 实例管理当前关卡、鼠标操作状态、最近一次求值结果和通关计时。
class Game {
public:
    Game(const std::vector<Level>& levels, Evaluate evaluate, int width, int height)
        : levels_(levels), evaluate_(std::move(evaluate)), width_(width), height_(height) {
        reset();
    }

    // 窗口循环负责绘制、处理键盘和更新计时。waitKey 同时让 HighGUI 分发窗口和鼠标事件。
    void loop() {
        RotationInput input;
        auto previousFrame = std::chrono::steady_clock::now();
        while (cv::getWindowProperty(window, cv::WND_PROP_AUTOSIZE) >= 0) {
            draw();
            // waitKey 分发鼠标事件、处理普通快捷键。即使没有新的按键事件，也要检查 A/D 是否仍按下。
            // 部分 HighGUI 后端把 Shift 等修饰键放在高位，普通快捷键和长按检测统一取低八位。
            const int rawKey = cv::waitKey(16);
            const int key = rawKey < 0 ? -1 : (rawKey & 255);
            const RotationKeys keys = input.poll(key);
            const auto now = std::chrono::steady_clock::now();
            const double elapsed = std::chrono::duration<double>(now - previousFrame).count();
            previousFrame = now;
            updateMotion(keys, elapsed);
            // 先更新光路再检查 N、Enter 和自动切关，避免使用镜子转动前的旧命中状态。
            if (!handleKey(key)) return;
            if(cleared()) {
                if(!waiting_) { waiting_=true; clearTime_=now; }
                if(now-clearTime_>std::chrono::seconds(3)) advance();
            } else waiting_=false;
        }
    }

    // 单次快捷键单独处理。系统自动重复发来的 A/D 不再额外叠加角度。
    bool handleKey(int key) {
        switch (key) {
            case 27: return false;
            case 'r': case 'R': reset(); break;
            case 'c': case 'C': level_.spectrum=!level_.spectrum; refresh(); break;
            case 'h': case 'H': theory_ = !theory_; break;
            case 10: case 13: case 'n': case 'N':
                if (cleared()) advance();
                break;
            default: break;
        }
        return true;
    }

    // 用实际关卡和确定的帧时长驱动同一个更新函数，不依赖机器帧率和真实键盘。
    bool checkInteraction() {
        if (levels_.size() != 3 || level_.surfaces.size() <= 4) return false;
        const auto closeEnough = [](double x, double y) { return std::abs(x-y) < 1e-8; };
        const auto select = [&](Point p) {
            handleMouse(cv::EVENT_LBUTTONDOWN, p, cv::EVENT_FLAG_LBUTTON);
            handleMouse(cv::EVENT_LBUTTONUP, p, 0);
        };
        const RotationKeys left{true, false, false}, right{false, true, false};
        const auto hold = [&](RotationKeys keys, double seconds, int frames) {
            for (int i=0; i<frames; ++i) updateMotion(keys, seconds/frames);
        };
        const Point center{500, 300};
        const auto first = level_.surfaces[4];
        if (cleared() || !handleKey('n') || index_ != 0) return false;
        select({100, 100});
        updateMotion(right, 0.02);
        if (selected_ < level_.surfaces.size() || !closeEnough(mirrorDegrees(level_.surfaces[4]),20)) return false;
        handleMouse(cv::EVENT_LBUTTONDOWN, center, cv::EVENT_FLAG_LBUTTON);
        if (!dragging_ || selected_ != 4) return false;
        handleMouse(cv::EVENT_MOUSEMOVE, {510, 310}, cv::EVENT_FLAG_LBUTTON);
        handleMouse(cv::EVENT_LBUTTONUP, {510, 310}, 0);
        if (!dirty_ || dragging_ || !closeEnough(level_.surfaces[4].a.x, first.a.x+10)) return false;
        updateMotion(left, 0.025);
        const auto& moved = level_.surfaces[4];
        const Point mid = (moved.a+moved.b)*0.5;
        if (!closeEnough(mid.x,510) || !closeEnough(mid.y,310) || !closeEnough(mirrorDegrees(moved),19.55) ||
            !closeEnough(std::hypot(moved.b.x-moved.a.x,moved.b.y-moved.a.y),220)) return false;
        // 松键、同时按下两键或只收到系统自动重复事件，均不额外改变角度。
        handleKey('a');
        updateMotion({}, 0.05);
        updateMotion({true,true,false}, 0.05);
        if (!closeEnough(mirrorDegrees(moved),19.55)) return false;
        updateMotion({false,true,true}, 0.05);
        if (!closeEnough(mirrorDegrees(moved),19.65)) return false;
        handleKey('h');
        if (!theory_) return false;
        handleKey('r');
        if (selected_ != level_.surfaces.size() || !closeEnough(level_.surfaces[4].a.x,first.a.x) ||
            !closeEnough(level_.surfaces[4].a.y,first.a.y) || cleared()) return false;
        select(center);
        // 相同的按住时间分成不同帧数，角位移相同。连续旋转恰好到两条切线时均应点亮。
        hold(right, 0.5, 15);
        hold(left, 0.5, 60);
        if (!closeEnough(mirrorDegrees(level_.surfaces[4]),20)) return false;
        const double delta = std::asin(15.0/200.0) / (2*radiansPerDegree);
        hold(right, (25-delta)/turnSpeed, 100);
        if (!cleared() || path_.interactions.empty()) return false;
        hold(right, 2*delta/turnSpeed, 25);
        if (!cleared()) return false;
        updateMotion(right, 0.01);
        if (cleared()) return false;
        updateMotion(left, 0.02);
        handleKey('n');
        if (index_ != 1 || cleared()) return false;
        select({300,200});
        hold(right, 20/turnSpeed, 60);
        select({300,470});
        hold(left, 15/turnSpeed, 60);
        if (!cleared()) return false;
        handleKey(13);
        if (index_ != 2 || cleared()) return false;
        select({580,120});
        hold(left, 10/turnSpeed, 40);
        if (!cleared()) return false;
        handleKey('c');
        if (!cleared() || !level_.spectrum) return false;
        handleKey('n');
        return index_ == 0 && !level_.spectrum && !cleared() && !handleKey(27);
    }

    // HighGUI 将注册时保存的 Game 地址作为 context 传回，由静态入口转发给对应实例。
    static void mouse(int event, int x, int y, int flags, void* context) {
        static_cast<Game*>(context)->handleMouse(event, {double(x), double(y)}, flags);
    }

private:
    // 求值回调把当前关卡转换为光路和接收器状态。校验状态数量后才供绘制与通关逻辑使用。
    void refresh() {
        // 回调接收当前关卡副本，返回光路线段、交点标注和接收器状态。这一步是交互层与光学计算的连接处。
        path_ = evaluate_(level_);
        dirty_ = false;
        if (path_.illuminated.size() != level_.receivers.size())
            throw std::logic_error("Evaluator must return one result per receiver");
    }

    // 按关卡数量取模，最后一关之后回到第一关。下一关从自身的原始配置开始。
    void advance() {
        index_=(index_+1)%levels_.size();
        reset();
    }
    // 从关卡模板复制当前关，清掉拖动和选择并立即求值。表面数量用作无选择的哨兵索引。
    void reset() {
        waiting_=false;
        level_ = levels_[index_];
        // 表面数永远比合法最大索引大一。用它表示未选中，可以和索引边界共用一次检查。
        selected_ = level_.surfaces.size();
        dragging_ = false;
        refresh();
    }

    // 所有接收器都必须点亮。额外检查非空，避免 all_of 对空区间返回 true。
    bool cleared() const {
        return !path_.reachedLimit && !path_.illuminated.empty() &&
            std::all_of(path_.illuminated.begin(), path_.illuminated.end(), [](bool v) { return v; });
    }

    // 以画布宽高检查合法像素范围。底部状态栏不属于可操作区域。
    bool inside(Point p) const {
        return p.x >= 0 && p.y >= 0 && p.x < width_ && p.y < height_;
    }

    // 分别处理左键按下、松开和拖动。按下时只在关卡声明的可动镜面中挑选最近者。
    void handleMouse(int event, Point p, int flags) {
        if (event == cv::EVENT_LBUTTONDOWN) {
            // 表面数永远比合法最大索引大一。用它表示未选中，可以和索引边界共用一次检查。
            selected_ = level_.surfaces.size();
            // best 初始是可拾取距离的平方。发现更近的镜面便更新，所以只会选择拾取范围内距离最短的一面。
            double best = pickRadius * pickRadius;
            if (inside(p)) {
                for (const auto i : level_.movableMirrors) {
                    const double distance = distanceSquared(p, level_.surfaces[i]);
                    if (distance < best) { selected_ = i; best = distance; }
                }
            }
            dragging_ = selected_ < level_.surfaces.size();
            previous_ = p;
        } else if (event == cv::EVENT_LBUTTONUP) {
            dragging_ = false;
        // 拖动用相邻鼠标位置的差值平移镜面两个端点，因此保留长度和朝向。
        } else if (event == cv::EVENT_MOUSEMOVE && dragging_) {
            // 鼠标移动时再次检查当前按键位。即使没收到松开事件，发现左键已抬起也会结束拖动。
            if (!(flags & cv::EVENT_FLAG_LBUTTON)) { dragging_ = false; return; }
            // 引用绑定到当前关卡的真实镜面。写回端点会更新 level_，下一次求值即可读取新几何。
            auto& surface = level_.surfaces[selected_];
            const auto delta = p - previous_;
            // 两端加相同位移，b−a 不变。镜面朝向和长度不变，但相对光源的位置会变，交点也可能移动。
            const Point a = surface.a + delta, b = surface.b + delta;
            // 先检查候选端点，再提交修改。被边界拒绝时仍保留上一次有效鼠标位置。
            if (inside(a) && inside(b)) {
                surface.a = a;
                surface.b = b;
                previous_ = p;
                dirty_ = true;
            }
        }
    }

    // 角位移 = 角速度 × 本帧经过的秒数。A 和 D 同时按住时抵消，松开后没有惯性。
    // 只对异常长帧限时，防止从断点、窗口阻塞或机器休眠返回后镜面突然大幅跳转。
    void updateMotion(RotationKeys keys, double seconds) {
        const int direction = int(keys.d) - int(keys.a);
        if (direction != 0 && seconds > 0) {
            const double speed = keys.fine ? fineSpeed : turnSpeed;
            rotate(direction * speed * std::min(seconds, 0.1) * radiansPerDegree);
        }
        // 本帧可能既拖动又旋转了镜子，合并所有几何修改后只求值一次。
        if (dirty_) refresh();
    }

    // angle 为本帧的有符号弧度。屏幕 y 轴向下，正角表现为顺时针。
    void rotate(double angle) {
        if (selected_ >= level_.surfaces.size()) return;
        // 引用绑定到当前关卡的真实镜面。写回端点会更新 level_，下一次求值即可读取新几何。
        auto& surface = level_.surfaces[selected_];
        const Point center = (surface.a + surface.b) * 0.5;
        // 先把 b 表示成相对中点的向量。旋转后用中心加减同一半臂，避免端点绕画布原点转动。
        const Point half = surface.b - center;
        // 二维旋转矩阵作用在半臂向量上。旋转矩阵保持长度，所以新镜长等于原镜长。
        const Point arm{half.x * std::cos(angle) - half.y * std::sin(angle),
                        half.x * std::sin(angle) + half.y * std::cos(angle)};
        if (inside(center - arm) && inside(center + arm)) {
            surface.a = center - arm;
            surface.b = center + arm;
            dirty_ = true;
        }
    }

    static void arrow(cv::Mat& image, Point at, Point direction, const cv::Scalar& color,
                      bool incoming = false) {
        const double length = std::sqrt(dot(direction, direction));
        if (length <= 0) return;
        // 把方向归一化后统一画成 32 像素长，长光路和短光路的箭头具有相同视觉尺度。
        const Point offset = direction * (32.0 / length);
        cv::arrowedLine(image, pixel(incoming ? at - offset : at),
                        pixel(incoming ? at : at + offset), color, 2, cv::LINE_AA);
    }

    // updateMotion 已经完成本帧求值。画面和通关计时共用同一份光路。
    void draw() {
        cv::Mat frame(height_ + hudHeight, width_, CV_8UC3, cv::Scalar(23, 21, 18));
        cv::Mat canvas = frame(cv::Rect(0, 0, width_, height_));
        // 按材料选择线段表现，选中的镜面额外显示高亮，便于辨认操作目标。
        for (std::size_t i = 0; i < level_.surfaces.size(); ++i) {
            const auto& s = level_.surfaces[i];
            const cv::Scalar color = s.material == Material::Glass ? cv::Scalar(215, 170, 66)
                : s.material == Material::Wall ? cv::Scalar(105, 105, 105)
                : cv::Scalar(245, 234, 215);
            if (i == selected_)
                cv::line(canvas, pixel(s.a), pixel(s.b), {255, 190, 60}, 9, cv::LINE_AA);
            cv::line(canvas, pixel(s.a), pixel(s.b), color, 3, cv::LINE_AA);
        }
        // 普通模式绘制单条光路。光谱支路的波长决定绘制通道，能量控制该支路的亮度。
        for (const auto& segment : path_.segments) {
            cv::Scalar color(45,225,255);
            if(segment.wavelength>0) {
                double brightness=std::max(0.15,std::sqrt(segment.energy));
                color=segment.wavelength>600?cv::Scalar(0,0,255):
                    segment.wavelength>500?cv::Scalar(0,255,0):cv::Scalar(255,0,0);
                color*=brightness;
            }
            if(segment.wavelength>0) {
                cv::Mat beam=cv::Mat::zeros(canvas.size(),canvas.type());
                cv::line(beam,pixel(segment.a),pixel(segment.b),color,2,cv::LINE_AA);
                cv::add(canvas,beam,canvas);
            } else cv::line(canvas,pixel(segment.a),pixel(segment.b),color,2,cv::LINE_AA);
        }
        cv::circle(canvas, pixel(level_.source.origin), 6, {45, 225, 255}, -1, cv::LINE_AA);
        // 接收器依关卡中的原有顺序绘制，并用求值结果中同索引的状态决定颜色。
        for (std::size_t i = 0; i < level_.receivers.size(); ++i) {
            const auto& r = level_.receivers[i];
            const cv::Scalar color = path_.illuminated[i] ? cv::Scalar(90, 235, 90)
                                                         : cv::Scalar(110, 110, 235);
            cv::circle(canvas, pixel(r.center), cvRound(r.radius), color, 2, cv::LINE_AA);
        }
        // 原理模式在交点画法线与入射、出射方向，使用求值阶段已整理的交互记录。
        if (theory_) {
            for (const auto& event : path_.interactions) {
                arrow(canvas, event.hit, event.normal, {255, 210, 65});
                arrow(canvas, event.hit, event.incoming, {90, 135, 255}, true);
                arrow(canvas, event.hit, event.outgoing, {110, 255, 130});
            }
        }
        // 状态栏独立于游戏画布，集中显示当前关卡、通关提示和键盘操作。
        const auto label = [&](const std::string& message, int y) {
            cv::putText(frame, message, {12, height_ + y}, cv::FONT_HERSHEY_SIMPLEX,
                        0.52, {226, 226, 226}, 1, cv::LINE_AA);
        };
        // 保留两位小数仅用于显示，几何计算全程保留 double 精度，不吸附到整数角或参考解。
        std::ostringstream angleText;
        if (selected_ < level_.surfaces.size())
            angleText << "    Angle " << std::fixed << std::setprecision(2)
                      << mirrorDegrees(level_.surfaces[selected_]) << " deg";
        label(std::to_string(index_ + 1) + "/" + std::to_string(levels_.size()) + "  " + level_.name + angleText.str() +
              (cleared() ? (index_ + 1 == levels_.size() ? "  Cleared - restarting in 3s" :
                            "  Cleared - next in 3s / N") : "") +
              (path_.reachedLimit ? "  [Trace limit reached]" : ""), 22);
        label("Drag mirror   Hold A/D Rotate   Shift Fine   R Reset   H Theory   C Spectrum   Esc Exit", 46);
        if (theory_) label("Cyan: normal   Orange: incoming   Green: outgoing", 69);
        cv::imshow(window, frame);
    }

    const std::vector<Level>& levels_;
    Evaluate evaluate_;
    int width_, height_;
    std::size_t index_ = 0, selected_ = 0;
    Level level_;
    TraceView path_;
    Point previous_{};
    bool waiting_=false;
    std::chrono::steady_clock::time_point clearTime_;
    bool dragging_ = false, theory_ = false, dirty_ = false;
};
}

// 与正式窗口复用同一个 Game 类，检查不创建系统窗口。
bool checkInteraction(const std::vector<Level>& levels, Evaluate evaluate) {
    if (levels.empty()) return false;
    return Game(levels, std::move(evaluate), 1000, 600).checkInteraction();
}

// 校验运行参数与可动镜面索引，再建立窗口、注册回调并进入主循环。
void run(const std::vector<Level>& levels, Evaluate evaluate, int width, int height) {
    if (levels.empty() || !evaluate || width <= 0 || height <= 0)
        throw std::invalid_argument("Game requires levels, an evaluator and a positive canvas size");
    for (const auto& level : levels)
        for (const auto i : level.movableMirrors)
            if (i >= level.surfaces.size() || level.surfaces[i].material != Material::Mirror)
                throw std::invalid_argument("Movable object must reference a mirror");
    Game game(levels, std::move(evaluate), width, height);
    cv::namedWindow(window, cv::WINDOW_AUTOSIZE);
    try {
        // Show a frame before querying visibility on Windows HighGUI.
        cv::imshow(window, cv::Mat(height + hudHeight, width, CV_8UC3, cv::Scalar()));
        cv::setMouseCallback(window, Game::mouse, &game);
        game.loop();
    // 异常路径也销毁窗口后重新抛出，调用者仍可收到原始错误。
    } catch (...) {
        cv::destroyAllWindows();
        throw;
    }
    if (cv::getWindowProperty(window, cv::WND_PROP_AUTOSIZE) >= 0) cv::destroyWindow(window);
}
}
