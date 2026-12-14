// 离线出图与数据采集工具。复用正式关卡和求值函数生成 SVG 与 CSV。
// 关卡与效果评估的出图与取数工具（同学 B）。
// 只依赖 optics 与 levels，不依赖 OpenCV，可在任意有 g++ 的机器上运行。
// 用法：light_maze_lab [输出目录]，默认 docs/figures。

#include "levels.hpp"
#include "optics.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(path) ::_mkdir(path)
#else
#include <sys/stat.h>
#define MAKE_DIR(path) ::mkdir(path, 0755)
#endif

namespace ui = light_maze_ui;

namespace {

constexpr double pi = 3.14159265358979323846;

const char* const kBackground = "#0d1522";
const char* const kInk = "#e8ecf3";
const char* const kMuted = "#8d9aab";
const char* const kWall = "#5f6b7d";
const char* const kMirror = "#f6ecd9";
const char* const kGlassEdge = "#f0c96b";
const char* const kSolution = "#4ee39b";
const char* const kInitial = "#ef5b5b";
const char* const kSource = "#4ec8ff";
const char* const kAxis = "#43516b";

// 集中控制输出小数位，保证图例与 CSV 中用于比较的值格式一致。
std::string num(double value, int digits = 1) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(digits) << value;
    return out.str();
}

// 将接收器中心投影到有限线段上，计算光束与目标的几何距离。
double pointSegmentDistance(const ui::Point& p, const ui::Segment& segment) {
    const double ex = segment.b.x - segment.a.x;
    const double ey = segment.b.y - segment.a.y;
    const double lengthSquared = ex * ex + ey * ey;
    const double t = lengthSquared > 0
        ? std::max(0.0, std::min(1.0,
              ((p.x - segment.a.x) * ex + (p.y - segment.a.y) * ey) / lengthSquared))
        : 0.0;
    const double dx = p.x - (segment.a.x + ex * t);
    const double dy = p.y - (segment.a.y + ey * t);
    return std::hypot(dx, dy);
}

// 遍历整条路径求与目标的最近距离，可区分差一点命中和明显脱靶。
double nearestDistance(const ui::TraceView& view, const ui::Point& p) {
    if (view.segments.empty()) return 1e9;
    double best = 1e9;
    for (const auto& segment : view.segments) best = std::min(best, pointSegmentDistance(p, segment));
    return best;
}

// 求线段单位方向。退化线段用默认方向保护绘图与测量辅助逻辑。
ui::Point direction(const ui::Segment& segment) {
    const double length = std::hypot(segment.b.x - segment.a.x, segment.b.y - segment.a.y);
    if (!(length > 0)) return {1, 0};
    return {(segment.b.x - segment.a.x) / length, (segment.b.y - segment.a.y) / length};
}

// 与竖直向下方向的夹角，向右为正、向左为负，单位度。
// 使用屏幕坐标衡量方向相对向下竖直轴的有符号偏角。
double tiltFromVertical(const ui::Point& d) { return std::atan2(d.x, d.y) * 180.0 / pi; }

// 封装 SVG 元素输出和场景坐标变换。调用者可用相同绘图逻辑画原图和放大区域。
class Svg {
public:
    Svg(int width, int height) : width_(width), height_(height) {
        body_ << "<svg xmlns='http://www.w3.org/2000/svg' width='" << width << "' height='" << height
              << "' viewBox='0 0 " << width << " " << height << "'>\n"
              << "<rect x='0' y='0' width='" << width << "' height='" << height << "' fill='"
              << kBackground << "'/>\n";
    }

    // 调整缩放和平移，后续元素会用当前视图把关卡坐标转换到 SVG 坐标。
    void setView(double scale, double offsetX, double offsetY) {
        scale_ = scale;
        offsetX_ = offsetX;
        offsetY_ = offsetY;
    }

    double mapX(double x) const { return offsetX_ + x * scale_; }
    double mapY(double y) const { return offsetY_ + y * scale_; }

    void raw(const std::string& text) { body_ << text << "\n"; }

    void line(const ui::Point& a, const ui::Point& b, const std::string& color, double width,
              bool dashed = false) {
        body_ << "<line x1='" << mapX(a.x) << "' y1='" << mapY(a.y) << "' x2='" << mapX(b.x)
              << "' y2='" << mapY(b.y) << "' stroke='" << color << "' stroke-width='" << width
              << "' stroke-linecap='round'";
        if (dashed) body_ << " stroke-dasharray='7 7'";
        body_ << "/>\n";
    }

    void segment(const ui::Segment& s, const std::string& color, double width) {
        line(s.a, s.b, color, width);
    }

    void circle(const ui::Point& center, double radius, const std::string& stroke, double width,
                const std::string& fill = "none") {
        body_ << "<circle cx='" << mapX(center.x) << "' cy='" << mapY(center.y) << "' r='"
              << radius * scale_ << "' stroke='" << stroke << "' stroke-width='" << width
              << "' fill='" << fill << "'/>\n";
    }

    void dot(const ui::Point& center, double radius, const std::string& color) {
        circle(center, radius, color, 1.5, color);
    }

    void polygon(const std::vector<ui::Point>& points, const std::string& stroke, double width,
                 const std::string& fill, double opacity) {
        body_ << "<polygon points='";
        for (std::size_t i = 0; i < points.size(); ++i) {
            if (i) body_ << " ";
            body_ << mapX(points[i].x) << "," << mapY(points[i].y);
        }
        body_ << "' fill='" << fill << "' fill-opacity='" << opacity << "' stroke='" << stroke
              << "' stroke-width='" << width << "'/>\n";
    }

    void rect(double x, double y, double width, double height, const std::string& fill,
              double opacity) {
        body_ << "<rect x='" << x << "' y='" << y << "' width='" << width << "' height='" << height
              << "' fill='" << fill << "' fill-opacity='" << opacity << "'/>\n";
    }

    void text(double x, double y, const std::string& value, double size, const std::string& color,
              const std::string& anchor = "start", bool bold = false) {
        body_ << "<text x='" << x << "' y='" << y
              << "' font-family='Microsoft YaHei,Noto Sans CJK SC,sans-serif' font-size='" << size
              << "' fill='" << color << "' text-anchor='" << anchor << "'"
              << (bold ? " font-weight='bold'" : "") << ">" << value << "</text>\n";
    }

    // 把暂存的元素内容写入完整 SVG，附带画布定义供浏览器和报告插图使用。
    void save(const std::string& path) const {
        std::ofstream file(path.c_str());
        if (!file) throw std::runtime_error("Cannot write " + path);
        file << body_.str() << "</svg>\n";
    }

private:
    int width_, height_;
    double scale_ = 1.0, offsetX_ = 0.0, offsetY_ = 0.0;
    std::ostringstream body_;
};

// 实验关卡只有一块目标玻璃，整理出其编号后可以筛选同一物体的所有边。
int glassObjectId(const ui::Level& level) {
    for (const auto& surface : level.surfaces)
        if (surface.material == ui::Material::Glass) return surface.objectId;
    return -1;
}

// 按场景边的既定顺序收集顶点，供 SVG 绘制玻璃填充轮廓。
std::vector<ui::Point> glassOutline(const ui::Level& level, int objectId) {
    std::vector<ui::Point> outline;
    for (const auto& surface : level.surfaces)
        if (surface.material == ui::Material::Glass && surface.objectId == objectId)
            outline.push_back(surface.a);
    return outline;
}

// 绘制场景中的墙与玻璃轮廓，光束和接收器由后续图层添加。
void drawShell(Svg& svg, const ui::Level& level) {
    const int id = glassObjectId(level);
    if (id >= 0) {
        const std::vector<ui::Point> outline = glassOutline(level, id);
        if (outline.size() >= 3) svg.polygon(outline, kGlassEdge, 2.5, kGlassEdge, 0.16);
        for (const auto& surface : level.surfaces)
            if (surface.material == ui::Material::Glass)
                svg.segment({surface.a, surface.b}, kGlassEdge, 2.5);
    }
    for (const auto& surface : level.surfaces) {
        if (surface.material == ui::Material::Wall)
            svg.segment({surface.a, surface.b}, kWall, 3.5);
        else if (surface.material == ui::Material::Mirror)
            svg.segment({surface.a, surface.b}, kMirror, 3.5);
    }
}

void drawBeams(Svg& svg, const ui::TraceView& view, const std::string& color, double width) {
    for (const auto& segment : view.segments) svg.segment(segment, color, width);
}

// 接收器使用求值结果中的同索引状态区分点亮与未点亮。
void drawReceivers(Svg& svg, const ui::Level& level, const ui::TraceView& view) {
    for (std::size_t i = 0; i < level.receivers.size(); ++i) {
        const auto& receiver = level.receivers[i];
        const bool lit = i < view.illuminated.size() && view.illuminated[i];
        svg.circle(receiver.center, receiver.radius, lit ? kSolution : kInitial, 2.0,
                   lit ? "rgba(78,227,155,0.16)" : "none");
        svg.text(svg.mapX(receiver.center.x), svg.mapY(receiver.center.y - receiver.radius) - 9,
                 std::string("R") + std::to_string(i + 1) + (lit ? " 亮" : " 暗"), 13,
                 lit ? kSolution : kMuted, "middle");
    }
}

std::vector<ui::Surface> roomWalls(const ui::Level& level) {
    std::vector<ui::Surface> walls;
    for (const auto& surface : level.surfaces)
        if (surface.material == ui::Material::Wall && surface.objectId == 0) walls.push_back(surface);
    return walls;
}

// ---- 三关初始 / 正解对比图 ----
// 在同一关卡图上叠加初始与参考解的光路，便于把关卡变化与光路变化对应起来。
void writeLevelFigure(const std::string& directory, std::size_t index,
                      const std::vector<std::string>& notes) {
    const auto rounds = levels::build();
    const auto solutions = levels::solutions();
    const auto& level = rounds[index];
    const auto solved = levels::solved(level, solutions[index]);
    // 初始状态和参考姿态都走正式求值接口。图表里展示的段与游戏根据相同几何算出的结果一致。
    const auto startView = levels::evaluate(level);
    const auto solvedView = levels::evaluate(solved);

    Svg svg(1000, 800);
    svg.text(24, 42, "第 " + std::to_string(index + 1) + " 关　" + level.name.substr(2), 24, kInk,
             "start", true);
    svg.text(24, 70, "红色：初始光路　绿色：参考正解光路　虚线：镜面初始角度　实线：镜面正解角度", 13,
             kMuted);
    svg.setView(1.0, 0.0, 92.0);
    drawShell(svg, solved);

    for (std::size_t i = 0; i < level.surfaces.size(); ++i) {
        bool movable = false;
        for (const auto m : level.movableMirrors) movable = movable || (m == i);
        if (!movable) continue;
        svg.line(level.surfaces[i].a, level.surfaces[i].b, kMirror, 2.5, true);
        svg.segment({solved.surfaces[i].a, solved.surfaces[i].b}, kSolution, 3.5);
    }

    drawBeams(svg, startView, kInitial, 2.0);
    drawBeams(svg, solvedView, kSolution, 2.6);
    svg.dot(level.source.origin, 6.0, kSource);
    svg.text(svg.mapX(level.source.origin.x) + 12, svg.mapY(level.source.origin.y) - 8, "S", 14,
             kSource);
    drawReceivers(svg, level, solvedView);

    double y = 730.0;
    for (const auto& note : notes) {
        svg.text(24, y, note, 14, kInk);
        y += 24.0;
    }
    svg.save(directory + "/level_" + std::to_string(index + 1) + ".svg");
}

// ---- 第 1 关镜面角度扫描 ----
// 只改变第一关镜面角度，比较光束位置和接收器命中情况。
void writeAngleSweep(const std::string& directory) {
    const auto rounds = levels::build();
    const auto& level = rounds[0];
    const int angles[5] = {35, 40, 45, 50, 55};
    const std::vector<std::string> colors{"#ef5b5b", "#ffa94d", "#4ee39b", "#63b3ff", "#c084fc"};

    Svg svg(1000, 800);
    svg.text(24, 42, "第 1 关　镜面角度扫描", 24, kInk, "start", true);
    svg.text(24, 70, "镜面可连续旋转。图中选取五个采样角度，观察接收器 R1（半径 15 px）是否点亮", 13, kMuted);
    svg.setView(1.0, 0.0, 92.0);
    drawShell(svg, level);
    svg.segment({level.surfaces[4].a, level.surfaces[4].b}, kMirror, 3.0);
    svg.circle(level.receivers[0].center, level.receivers[0].radius, kMirror, 2.0);

    std::vector<std::string> legend;
    for (int i = 0; i < 5; ++i) {
        const auto shifted = levels::withMirrorAngle(level, 4, angles[i]);
        const auto view = levels::evaluate(shifted);
        // 第一段是公共入射段，只画一次；其余段按角度着色
        if (i == 0) svg.segment(view.segments.front(), "#c8d4e4", 2.0);
        for (std::size_t s = 1; s < view.segments.size(); ++s)
            svg.segment(view.segments[s], colors[i], 2.4);
        legend.push_back(num(angles[i], 0) + " 度" + (view.illuminated[0] ? "（正解）" : ""));
    }
    svg.setView(1.0, 0.0, 0.0);
    for (int i = 0; i < 5; ++i) {
        const double x = 30.0 + i * 150.0;
        svg.line({x, 724}, {x + 26, 724}, colors[i], 4.0);
        svg.text(x + 32, 730, legend[i], 14, colors[i]);
    }
    svg.text(24, 758,
             "五个样本中只有 45 度点亮 R1。连续转动时，命中范围约为 45 ± 2.15 度，恰好相切也可点亮。",
             14, kInk);
    svg.save(directory + "/angle_sweep.svg");
}

// ---- 附加对照场景：同一入射点、不同入射角 ----
// 构造专门用于入射角对比的平板场景，固定玻璃几何和介质编号。
ui::Level slabScene() {
    const auto rounds = levels::build();
    ui::Level scene;
    scene.name = "glass slab";
    scene.surfaces = roomWalls(rounds.front());
    const auto glass = levels::makeGlass({500, 340}, 220, 60, 0, 21, 1.52);
    scene.surfaces.insert(scene.surfaces.end(), glass.begin(), glass.end());
    scene.source = {{300, 60}, {1, 0}};
    return scene;
}

// 改变射线方向观察不同入射角，并将各组结果绘制在同一平板图中。
void writeIncidenceFan(const std::string& directory) {
    const ui::Level base = slabScene();
    const int angles[4] = {20, 30, 40, 50};
    const std::vector<std::string> colors{"#63b3ff", "#4ee39b", "#ffa94d", "#c084fc"};
    const ui::Point entry{500, 280};
    const double runUp = 240.0;

    Svg svg(1000, 800);
    svg.text(24, 42, "玻璃平板　不同入射角对比", 24, kInk, "start", true);
    svg.text(24, 70, "同一入射点 P、同一块玻璃（n=1.52，厚 120 px），入射角 20 / 30 / 40 / 50 度", 13,
             kMuted);
    svg.setView(1.0, 0.0, 92.0);
    drawShell(svg, base);
    svg.text(svg.mapX(entry.x) + 26, svg.mapY(entry.y) - 8, "P", 15, kMirror);

    std::vector<std::string> rows;
    for (int i = 0; i < 4; ++i) {
        const double radians = angles[i] * pi / 180.0;
        const ui::Point d{std::sin(radians), std::cos(radians)};
        ui::Level scene = base;
        scene.source = {{entry.x - d.x * runUp, entry.y - d.y * runUp}, d};
        const auto view = levels::evaluate(scene);
        drawBeams(svg, view, colors[i], 2.2);
        const double inside = std::abs(tiltFromVertical(direction(view.segments[1])));
        const double deviation = angles[i] - inside;
        rows.push_back(std::to_string(angles[i]) + " 度入射 → 折射 " + num(inside) +
                       " 度（光线偏离 " + num(deviation) + " 度）");
    }
    svg.text(24, 700, "四束光都从同一入射点 P 进入玻璃：入射角越大，折射角越大，出射光平移越多。", 14, kInk);
    double y = 730.0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        svg.text(24, y, rows[i], 14, colors[i]);
        y += 22.0;
    }
    svg.save(directory + "/incidence_fan.svg");
}

// ---- 斯涅尔定律曲线 ----
// 绘制斯涅尔关系曲线。横轴是入射角，纵轴是折射角，并显示临界角附近的变化。
void writeSnellCurve(const std::string& directory) {
    const double left = 120.0, right = 880.0, top = 130.0, bottom = 630.0;
    Svg svg(1000, 800);
    svg.text(24, 42, "折射角与入射角的关系", 24, kInk, "start", true);
    svg.text(24, 70, "横轴：入射角（度）　纵轴：折射角（度）　红色虚线为玻璃射向空气时的全反射临界角", 13,
             kMuted);

    // 将角度从 0–90 度线性映射到绘图区。yOf 反向映射是因为 SVG 的纵坐标向下增长。
    const auto xOf = [&](double deg) { return left + deg / 90.0 * (right - left); };
    const auto yOf = [&](double deg) { return bottom - deg / 90.0 * (bottom - top); };

    svg.rect(left, top, right - left, bottom - top, "#16233a", 1.0);
    for (int deg = 0; deg <= 90; deg += 15) {
        svg.line({xOf(deg), top}, {xOf(deg), bottom}, kAxis, 1.0);
        svg.line({left, yOf(deg)}, {right, yOf(deg)}, kAxis, 1.0);
        svg.text(xOf(deg), bottom + 22, std::to_string(deg), 12, kMuted, "middle");
        svg.text(left - 12, yOf(deg) + 5, std::to_string(deg), 12, kMuted, "end");
    }
    svg.text((left + right) * 0.5, bottom + 50, "入射角", 14, kInk, "middle");
    svg.text(left - 54, (top + bottom) * 0.5, "折射角", 14, kInk, "middle");

    const double critical = std::asin(1.0 / 1.52) * 180.0 / pi;
    svg.line({xOf(critical), top}, {xOf(critical), bottom}, "#ef5b5b", 1.5, true);
    svg.text(xOf(critical) + 8, top + 20, "临界角 " + num(critical, 2) + " 度", 13, "#ef5b5b");

    // 分别按空气到玻璃和玻璃到空气计算曲线。超出反正弦定义域表示全反射。
    const auto plot = [&](double n, const std::string& color, bool fromGlass, double width) {
        std::ostringstream path;
        bool first = true;
        for (int step = 0; step <= 900; ++step) {
            const double incident = step / 10.0;
            const double radians = incident * pi / 180.0;
            const double sinValue = fromGlass ? n * std::sin(radians) : std::sin(radians) / n;
            if (sinValue > 1.0) break;
            const double refracted = std::asin(sinValue) * 180.0 / pi;
            if (!first) path << " ";
            path << xOf(incident) << "," << yOf(refracted);
            first = false;
        }
        svg.raw("<polyline points='" + path.str() + "' fill='none' stroke='" + color +
                "' stroke-width='" + num(width, 1) + "'/>");
    };

    plot(1.30, "#63b3ff", false, 2.0);
    plot(1.52, "#4ee39b", false, 2.8);
    plot(1.80, "#ffa94d", false, 2.0);
    plot(1.52, "#ef5b5b", true, 2.0);

    svg.text(560, 528, "空气 → 玻璃（n=1.30）", 13, "#63b3ff");
    svg.text(560, 554, "空气 → 玻璃（n=1.52，本关）", 13, "#4ee39b");
    svg.text(560, 580, "空气 → 玻璃（n=1.80）", 13, "#ffa94d");
    svg.text(560, 606, "玻璃 → 空气（n=1.52）", 13, "#ef5b5b");

    svg.text(24, 724, "空气进入玻璃：折射角随入射角单调增大，始终小于入射角，不存在临界角。", 14, kInk);
    svg.text(24, 752, "玻璃射向空气：入射角超过 " + num(critical, 1) +
             " 度后 sin 值大于 1，算法判为全反射并改用反射方向。", 14, kInk);
    svg.save(directory + "/snell_curve.svg");
}

// ---- 第 3 关不同折射率对比 ----
// 固定第三关参考解和玻璃几何，仅改变玻璃折射率，比较出射横移与命中结果。
void writeIndexSweep(const std::string& directory) {
    const auto rounds = levels::build();
    const auto solutions = levels::solutions();
    const auto& level = rounds[2];
    const auto solved = levels::solved(level, solutions[2]);
    const double indices[5] = {1.30, 1.40, 1.52, 1.65, 1.80};
    const std::vector<std::string> colors{"#63b3ff", "#ffa94d", "#4ee39b", "#c084fc", "#ef5b5b"};

    Svg svg(1000, 780);
    svg.text(24, 42, "第 3 关　不同折射率对比", 24, kInk, "start", true);
    svg.text(24, 70, "同一正解光路、同一块玻璃，只改折射率；左侧为全场景，右侧为出射区放大 2.4 倍",
             13, kMuted);

    svg.setView(0.55, 20.0, 100.0);
    drawShell(svg, solved);
    svg.circle(level.receivers[0].center, level.receivers[0].radius, kMirror, 3.0);
    for (std::size_t i = 0; i < 5; ++i)
        drawBeams(svg, levels::evaluate(levels::withGlassIndex(solved, 11, indices[i])),
                  colors[i], 2.0);

    const double zoom = 2.4, cropX = 505.0, cropY = 330.0;
    const double panelX = 640.0, panelY = 110.0;
    const double panelWidth = (645.0 - cropX) * zoom;
    const double panelHeight = (555.0 - cropY) * zoom;
    svg.setView(1.0, 0.0, 0.0);
    svg.raw("<clipPath id='zoom'><rect x='" + num(panelX, 0) + "' y='" + num(panelY, 0) +
            "' width='" + num(panelWidth, 0) + "' height='" + num(panelHeight, 0) +
            "'/></clipPath>");
    svg.raw("<g clip-path='url(#zoom)'>");
    svg.setView(zoom, panelX - cropX * zoom, panelY - cropY * zoom);
    drawShell(svg, solved);
    for (std::size_t i = 0; i < 5; ++i)
        drawBeams(svg, levels::evaluate(levels::withGlassIndex(solved, 11, indices[i])),
                  colors[i], 1.8);
    svg.raw("</g>");
    svg.setView(1.0, 0.0, 0.0);
    svg.raw("<rect x='" + num(panelX, 0) + "' y='" + num(panelY, 0) + "' width='" +
            num(panelWidth, 0) + "' height='" + num(panelHeight, 0) + "' fill='none' stroke='" +
            kAxis + "' stroke-width='1'/>");
    svg.text(panelX + 8, panelY - 8, "出射区放大", 13, kMuted);

    double y = 500.0;
    svg.text(24, y, "折射率　出射位置　横移量　接收器", 13, kMuted);
    y += 26.0;
    for (std::size_t i = 0; i < 5; ++i) {
        const auto view = levels::evaluate(levels::withGlassIndex(solved, 11, indices[i]));
        const double entryX = view.segments[1].a.x;
        const double exitX = view.segments[3].a.x;
        const bool lit = view.illuminated[0];
        svg.text(24, y, num(indices[i], 2), 14, colors[i]);
        svg.text(104, y, "x = " + num(exitX), 14, colors[i]);
        svg.text(200, y, num(entryX - exitX) + " px", 14, colors[i]);
        svg.text(290, y, lit ? "亮" : "暗", 14, lit ? kSolution : kInitial);
        y += 24.0;
    }
    svg.text(24, 668, "玻璃越密，光在玻璃内越靠近法线，出射光相对入射光的横移越大。", 14, kInk);
    svg.text(24, 696, "本关玻璃固定为 n=1.52（横移 25.7 px）；接收器半径 15 px 使 n 在 1.30 附近仍可命中，"
                      "说明关卡对介质参数的容差较宽。", 14, kInk);
    svg.save(directory + "/index_sweep.svg");
}

// ---- 数据表 ----
// 输出绘图对应的数据表，记录角度、折射率、位移、点亮状态及关卡汇总。
void writeTables(const std::string& directory) {
    const auto rounds = levels::build();
    const auto solutions = levels::solutions();

    {
        std::ofstream csv((directory + "/angle_sweep.csv").c_str());
        csv << "mirror_angle_deg,lit,nearest_receiver_distance_px\n";
        for (int angle = 25; angle <= 65; angle += 5) {
            const auto view = levels::evaluate(levels::withMirrorAngle(rounds[0], 4, angle));
            csv << angle << "," << (view.illuminated[0] ? "1" : "0") << ","
                << num(nearestDistance(view, rounds[0].receivers[0].center)) << "\n";
        }
    }

    {
        std::ofstream csv((directory + "/index_sweep.csv").c_str());
        csv << "index,entry_x,entry_y,exit_x,exit_y,inside_tilt_deg,shift_px,lit\n";
        const auto solved = levels::solved(rounds[2], solutions[2]);
        // 折射率扫描用整数步数生成采样点，避免用浮点数持续累加作为循环终止条件。
        for (int step = 0; step <= 14; ++step) {
            const double index = 1.20 + step * 0.05;
            const auto view = levels::evaluate(levels::withGlassIndex(solved, 11, index));
            const double entryX = view.segments[1].b.x, entryY = view.segments[1].b.y;
            const double exitX = view.segments[2].b.x, exitY = view.segments[2].b.y;
            const double tilt = tiltFromVertical(direction(view.segments[2]));
            csv << num(index, 2) << "," << num(entryX) << "," << num(entryY) << "," << num(exitX)
                << "," << num(exitY) << "," << num(tilt) << "," << num(entryX - exitX) << ","
                << (view.illuminated[0] ? "1" : "0") << "\n";
        }
    }

    {
        std::ofstream csv((directory + "/snell_samples.csv").c_str());
        csv << "incident_deg,refract_air_to_glass_1.52,refract_glass_to_air_1.52,tir\n";
        for (int incident = 0; incident <= 90; incident += 5) {
            const double radians = incident * pi / 180.0;
            const double forward = std::sin(radians) / 1.52;
            // 超过临界角的样本用 TIR 表示，避免对大于一的值调用 asin。
            // 玻璃射向空气时 n1/n2 大于一，sin θt 可能超过一。对应样本记录为全反射。
            const double backward = 1.52 * std::sin(radians);
            const bool tir = backward > 1.0;
            csv << incident << "," << num(std::asin(forward) * 180.0 / pi, 2) << ","
                << (tir ? std::string("TIR") : num(std::asin(backward) * 180.0 / pi, 2)) << ","
                << (tir ? "1" : "0") << "\n";
        }
    }

    {
        std::ofstream csv((directory + "/levels.csv").c_str());
        csv << "level,receivers,movable_mirrors,initial_segments,initial_lit,solution_segments,"
               "solution_lit,trace_limit_hit\n";
        for (std::size_t i = 0; i < rounds.size(); ++i) {
            const auto start = levels::evaluate(rounds[i]);
            const auto finish = levels::evaluate(levels::solved(rounds[i], solutions[i]));
            csv << i + 1 << "," << rounds[i].receivers.size() << ","
                << rounds[i].movableMirrors.size() << "," << start.segments.size() << ","
                << (levels::allIlluminated(start) ? "1" : "0") << "," << finish.segments.size()
                << "," << (levels::allIlluminated(finish) ? "1" : "0") << ","
                << (finish.reachedLimit ? "1" : "0") << "\n";
        }
    }
}

}  // namespace

// 命令行可指定图表目录，默认写入 docs/figures。生成异常时以非零状态退出。
int main(int argc, char** argv) {
    const std::string directory = argc > 1 ? argv[1] : std::string("docs/figures");
    MAKE_DIR(directory.c_str());

    try {
        writeLevelFigure(directory, 0,
                         {"初始：镜面 20 度，反射光斜落右下墙面，接收器未亮。",
                          "正解：按住 D 将镜面转至 45 度，光束竖直下落点亮 R1，共 2 段光路。",
                          "容差：镜面偏差约 2.15 度时光束与接收器相切，恰好相切也算命中。"});
        writeLevelFigure(directory, 1,
                         {"初始：水平光束在 x=480 处被隔墙截断，两个接收器都不亮。",
                          "正解：两面镜面均为 45 度，光路折两次（右行、下行、再右行），两个接收器同时点亮。",
                          "遮挡：第二段竖直光路从隔墙下沿 y=420 之外通过，第三段沿 y=470 右行。"});
        writeLevelFigure(directory, 2,
                         {"初始：镜面 55 度，光束斜穿玻璃后落在左下墙面，接收器未亮。",
                          "正解：镜面 45 度把光束竖直送进倾角 40 度的玻璃，出射光平行向左偏移 25.7 px 点亮 R1。",
                          "容差：光路线段与接收器圆心的最近距离不超过 15 px 即命中，包括相切。"});
        writeAngleSweep(directory);
        writeIncidenceFan(directory);
        writeSnellCurve(directory);
        writeIndexSweep(directory);
        writeTables(directory);
    } catch (const std::exception& error) {
        std::cerr << "level lab failed: " << error.what() << "\n";
        return 1;
    }

    const auto rounds = levels::build();
    const auto solutions = levels::solutions();
    for (std::size_t i = 0; i < rounds.size(); ++i) {
        const auto start = levels::evaluate(rounds[i]);
        const auto finish = levels::evaluate(levels::solved(rounds[i], solutions[i]));
        std::cout << "level " << i + 1 << "  initial_segments=" << start.segments.size()
                  << "  solution_segments=" << finish.segments.size() << "  solved="
                  << (levels::allIlluminated(finish) ? "yes" : "no") << "\n";
    }
    std::cout << "figures and tables written to " << directory << "\n";
    return 0;
}
