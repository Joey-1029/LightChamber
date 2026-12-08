#include "light_maze_ui.hpp"

#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace light_maze_ui {
namespace {
constexpr char window[] = "Light Maze";
constexpr int hudHeight = 80;
constexpr double pickRadius = 12.0;

Point operator+(Point a, Point b) { return {a.x + b.x, a.y + b.y}; }
Point operator-(Point a, Point b) { return {a.x - b.x, a.y - b.y}; }
Point operator*(Point a, double k) { return {a.x * k, a.y * k}; }
double dot(Point a, Point b) { return a.x * b.x + a.y * b.y; }
cv::Point pixel(Point a) { return {cvRound(a.x), cvRound(a.y)}; }

double distanceSquared(Point p, const Surface& surface) {
    const Point edge = surface.b - surface.a;
    const double lengthSquared = dot(edge, edge);
    const double t = lengthSquared > 0
        ? std::max(0.0, std::min(1.0, dot(p - surface.a, edge) / lengthSquared))
        : 0.0;
    const Point difference = p - (surface.a + edge * t);
    return dot(difference, difference);
}

class Game {
public:
    Game(const std::vector<Level>& levels, Evaluate evaluate, int width, int height)
        : levels_(levels), evaluate_(std::move(evaluate)), width_(width), height_(height) {
        reset();
    }

    void loop() {
        while (cv::getWindowProperty(window, cv::WND_PROP_AUTOSIZE) >= 0) {
            draw();
            const int key = cv::waitKey(16);
            if (!handleKey(key)) return;
            if(cleared()) {
                if(!waiting_) { waiting_=true; clearTime_=std::chrono::steady_clock::now(); }
                if(std::chrono::steady_clock::now()-clearTime_>std::chrono::seconds(3)) advance();
            } else waiting_=false;
        }
    }

    bool handleKey(int key) {
            switch (key < 0 ? key : key & 255) {
                case 27: return false;
                case 'r': case 'R': reset(); break;
                case 'c': case 'C': level_.spectrum=!level_.spectrum; refresh(); break;
                case 'h': case 'H': theory_ = !theory_; break;
                case 'a': case 'A': rotate(-1); break;
                case 'd': case 'D': rotate(1); break;
                case 10: case 13: case 'n': case 'N':
                    if (cleared()) advance();
                    break;
                default: break;
            }
        return true;
    }

    bool checkInteraction() {
        const Point center{500, 300};
        if (cleared() || !handleKey('n') || index_ != 0) return false;
        handleMouse(cv::EVENT_LBUTTONDOWN, {100, 100}, cv::EVENT_FLAG_LBUTTON);
        if (dragging_) return false;
        handleMouse(cv::EVENT_LBUTTONDOWN, center, cv::EVENT_FLAG_LBUTTON);
        if (!dragging_ || selected_ != 4) return false;
        handleMouse(cv::EVENT_MOUSEMOVE, {510, 310}, cv::EVENT_FLAG_LBUTTON);
        handleMouse(cv::EVENT_LBUTTONUP, {510, 310}, 0);
        if (!dirty_ || dragging_ || level_.surfaces[4].a.x != 410) return false;
        handleKey('a');
        if (level_.surfaces[4].a.y <= 230) return false;
        handleKey('h');
        if (!theory_) return false;
        handleKey('r');
        if (selected_ != level_.surfaces.size() || level_.surfaces[4].a.x != 400 ||
            level_.surfaces[4].a.y != 220 || cleared()) return false;
        handleMouse(cv::EVENT_LBUTTONDOWN, center, cv::EVENT_FLAG_LBUTTON);
        handleMouse(cv::EVENT_LBUTTONUP, center, 0);
        handleKey('d');
        refresh();
        if (!cleared() || path_.interactions.empty()) return false;
        handleKey('n');
        return index_ == 1 && !cleared() && !handleKey(27);
    }

    static void mouse(int event, int x, int y, int flags, void* context) {
        static_cast<Game*>(context)->handleMouse(event, {double(x), double(y)}, flags);
    }

private:
    void refresh() {
        path_ = evaluate_(level_);
        if (path_.illuminated.size() != level_.receivers.size())
            throw std::logic_error("Evaluator must return one result per receiver");
    }

    void advance() {
        index_=(index_+1)%levels_.size();
        reset();
    }
    void reset() {
        waiting_=false;
        level_ = levels_[index_];
        selected_ = level_.surfaces.size();
        dragging_ = false;
        refresh();
    }

    bool cleared() const {
        return !path_.reachedLimit && !path_.illuminated.empty() &&
            std::all_of(path_.illuminated.begin(), path_.illuminated.end(), [](bool v) { return v; });
    }

    bool inside(Point p) const {
        return p.x >= 0 && p.y >= 0 && p.x < width_ && p.y < height_;
    }

    void handleMouse(int event, Point p, int flags) {
        if (event == cv::EVENT_LBUTTONDOWN) {
            selected_ = level_.surfaces.size();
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
        } else if (event == cv::EVENT_MOUSEMOVE && dragging_) {
            if (!(flags & cv::EVENT_FLAG_LBUTTON)) { dragging_ = false; return; }
            auto& surface = level_.surfaces[selected_];
            const auto delta = p - previous_;
            const Point a = surface.a + delta, b = surface.b + delta;
            if (inside(a) && inside(b)) {
                surface.a = a;
                surface.b = b;
                previous_ = p;
                dirty_ = true;
            }
        }
    }

    void rotate(int direction) {
        if (selected_ >= level_.surfaces.size()) return;
        auto& surface = level_.surfaces[selected_];
        const Point center = (surface.a + surface.b) * 0.5;
        const Point half = surface.b - center;
        const double angle = direction * std::acos(-1.0) / 36.0;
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
        const Point offset = direction * (32.0 / length);
        cv::arrowedLine(image, pixel(incoming ? at - offset : at),
                        pixel(incoming ? at : at + offset), color, 2, cv::LINE_AA);
    }

    void draw() {
        if (dirty_) { refresh(); dirty_ = false; }
        cv::Mat frame(height_ + hudHeight, width_, CV_8UC3, cv::Scalar(23, 21, 18));
        cv::Mat canvas = frame(cv::Rect(0, 0, width_, height_));
        for (std::size_t i = 0; i < level_.surfaces.size(); ++i) {
            const auto& s = level_.surfaces[i];
            const cv::Scalar color = s.material == Material::Glass ? cv::Scalar(215, 170, 66)
                : s.material == Material::Wall ? cv::Scalar(105, 105, 105)
                : cv::Scalar(245, 234, 215);
            if (i == selected_)
                cv::line(canvas, pixel(s.a), pixel(s.b), {255, 190, 60}, 9, cv::LINE_AA);
            cv::line(canvas, pixel(s.a), pixel(s.b), color, 3, cv::LINE_AA);
        }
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
        for (std::size_t i = 0; i < level_.receivers.size(); ++i) {
            const auto& r = level_.receivers[i];
            const cv::Scalar color = path_.illuminated[i] ? cv::Scalar(90, 235, 90)
                                                         : cv::Scalar(110, 110, 235);
            cv::circle(canvas, pixel(r.center), cvRound(r.radius), color, 2, cv::LINE_AA);
        }
        if (theory_) {
            for (const auto& event : path_.interactions) {
                arrow(canvas, event.hit, event.normal, {255, 210, 65});
                arrow(canvas, event.hit, event.incoming, {90, 135, 255}, true);
                arrow(canvas, event.hit, event.outgoing, {110, 255, 130});
            }
        }
        const auto label = [&](const std::string& message, int y) {
            cv::putText(frame, message, {12, height_ + y}, cv::FONT_HERSHEY_SIMPLEX,
                        0.52, {226, 226, 226}, 1, cv::LINE_AA);
        };
        label(std::to_string(index_ + 1) + "/" + std::to_string(levels_.size()) + "  " + level_.name +
              (cleared() ? (index_ + 1 == levels_.size() ? "  Cleared - restarting in 3s" :
                            "  Cleared - next in 3s / N") : "") +
              (path_.reachedLimit ? "  [Trace limit reached]" : ""), 22);
        label("Drag mirror   A/D Rotate   R Reset   H Theory   C Spectrum   Esc Exit", 46);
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

bool checkInteraction(const Level& level, Evaluate evaluate) {
    const std::vector<Level> levels{level, level};
    return Game(levels, std::move(evaluate), 1000, 600).checkInteraction();
}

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
    } catch (...) {
        cv::destroyAllWindows();
        throw;
    }
    if (cv::getWindowProperty(window, cv::WND_PROP_AUTOSIZE) >= 0) cv::destroyWindow(window);
}
}
