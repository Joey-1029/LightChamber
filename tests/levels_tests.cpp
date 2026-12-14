// 面向正式关卡的回归测试。使用游戏相同的关卡构造与求值函数检查设计意图。
#include "levels.hpp"
#include "optics.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
namespace ui = light_maze_ui;

int failures = 0;

// 累积失败数量，允许一趟测试同时报告多个关卡与参数问题。
void check(bool value, const std::string& message) {
    if (value) {
        std::cout << "PASS " << message << "\n";
    } else {
        std::cout << "FAIL " << message << "\n";
        ++failures;
    }
}

bool near(double a, double b, double tolerance = 1e-6) { return std::abs(a - b) <= tolerance; }

ui::TraceView viewOf(const ui::Level& level) { return levels::evaluate(level); }

double segmentLength(const ui::Segment& segment) {
    return std::hypot(segment.b.x - segment.a.x, segment.b.y - segment.a.y);
}

// 根据线段方向归一化，使方向断言不受各段长度影响。
ui::Point direction(const ui::Segment& segment) {
    const double length = segmentLength(segment);
    return {(segment.b.x - segment.a.x) / length, (segment.b.y - segment.a.y) / length};
}
}  // namespace

// 从配置完整性开始，再验证参考解、几何约束、容差和第三关折射效果。
int main() {
    const auto rounds = levels::build();
    const auto solutions = levels::solutions();

    // --- 关卡数据完整性 ---
    check(rounds.size() == 3, "three levels are configured");
    check(solutions.size() == rounds.size(), "every level has a reference solution");
    for (std::size_t i = 0; i < rounds.size(); ++i) {
        // 逐关检查可动索引、镜长和光源方向，并求值确认初始状态可供玩家解谜。
        const auto& level = rounds[i];
        check(!level.receivers.empty(), "level " + std::to_string(i + 1) + " has a receiver");
        check(!level.movableMirrors.empty(),
              "level " + std::to_string(i + 1) + " has a movable mirror");
        for (const auto index : level.movableMirrors) {
            check(index < level.surfaces.size(), "movable index inside level " + std::to_string(i + 1));
            check(level.surfaces[index].material == ui::Material::Mirror,
                  "movable object is a mirror in level " + std::to_string(i + 1));
            check(segmentLength({level.surfaces[index].a, level.surfaces[index].b}) > 100,
                  "movable mirror is long enough to pick in level " + std::to_string(i + 1));
        }
        const double dx = level.source.direction.x, dy = level.source.direction.y;
        check(std::hypot(dx, dy) > 0, "level " + std::to_string(i + 1) + " has a light source");
        const auto start = viewOf(level);
        check(start.illuminated.size() == level.receivers.size(),
              "evaluate returns one flag per receiver in level " + std::to_string(i + 1));
        check(!levels::allIlluminated(start),
              "level " + std::to_string(i + 1) + " is unsolved at start");
        check(!start.reachedLimit, "level " + std::to_string(i + 1) + " starts below the trace limit");
    }

    // --- 第三关玻璃块：闭合多边形、共享 objectId 与折射率 ---
    {
        const auto& level = rounds[2];
        std::vector<std::size_t> glass;
        for (std::size_t i = 0; i < level.surfaces.size(); ++i)
            if (level.surfaces[i].material == ui::Material::Glass) glass.push_back(i);
        check(glass.size() == 4, "glass block has four edges");
        const int objectId = level.surfaces[glass[0]].objectId;
        check(objectId >= 0, "glass object id is non negative");
        bool shared = true, closed = true;
        const double index = level.surfaces[glass[0]].index;
        check(index > 1.0, "glass index is above air");
        for (std::size_t i = 0; i < glass.size(); ++i) {
            // 依边的存储顺序检查端点相接，最后一边通过取模接至首边。
            const auto& surface = level.surfaces[glass[i]];
            shared = shared && surface.objectId == objectId && near(surface.index, index);
            const auto& next = level.surfaces[glass[(i + 1) % glass.size()]];
            closed = closed && near(surface.b.x, next.a.x) && near(surface.b.y, next.a.y);
        }
        check(shared, "glass edges share object id and index");
        check(closed, "glass polygon is closed");
    }

    // --- 参考正解 ---
    // 光路段数对应一面镜子、两面镜子，以及一面镜子加两次玻璃穿越。
    const std::size_t expectedSegments[3] = {2, 3, 4};
    for (std::size_t i = 0; i < rounds.size(); ++i) {
        const auto solvedLevel = levels::solved(rounds[i], solutions[i]);
        const auto view = viewOf(solvedLevel);
        check(levels::allIlluminated(view),
              "reference solution clears level " + std::to_string(i + 1));
        check(!view.reachedLimit,
              "reference solution stays below the trace limit in level " + std::to_string(i + 1));
        check(view.segments.size() == expectedSegments[i],
              "reference solution produces the designed number of segments in level " +
                  std::to_string(i + 1));
        // 长度不变：正解只是绕中点旋转，镜面长度必须与初始配置一致
        bool lengthKept = true, centerKept = true;
        for (const auto& pose : solutions[i].mirrors) {
            const auto& before = rounds[i].surfaces[pose.surface];
            const auto& after = solvedLevel.surfaces[pose.surface];
            lengthKept = lengthKept && near(segmentLength({before.a, before.b}),
                                            segmentLength({after.a, after.b}));
            centerKept = centerKept && near((before.a.x + before.b.x) * 0.5, pose.center.x) &&
                         near((before.a.y + before.b.y) * 0.5, pose.center.y);
        }
        check(lengthKept, "solution keeps mirror length in level " + std::to_string(i + 1));
        // 原理标注的交互数对应连续路径的内部分界点，末段之后没有出射标注。
        check(centerKept, "solution rotates around the mirror midpoint in level " + std::to_string(i + 1));
        check(view.interactions.size() + 1 == view.segments.size(),
              "interaction list matches hit count in level " + std::to_string(i + 1));
    }

    // --- 关卡 1：连续角度下，正解附近有一个可命中的闭区间，两个边界对应相切 ---
    {
        const auto& level = rounds[0];
        check(near(solutions[0].mirrors[0].degrees, 45), "level 1 target angle is 45 degrees");
        // 镜面偏转 δ 时，反射方向偏转 2δ。圆心距反射点 200，故两条切线满足 200 sin(2δ) = 15。
        const double tangentDelta = std::asin(15.0 / 200.0) * 90.0 / std::acos(-1.0);
        for (bool spectrum : {false, true}) {
            for (double side : {-1.0, 1.0}) {
                const auto litAt = [&](double delta) {
                    auto tilted = levels::withMirrorAngle(level, 4, 45.0 + side * delta);
                    tilted.spectrum = spectrum;
                    return levels::allIlluminated(viewOf(tilted));
                };
                check(litAt(tangentDelta - 0.00001), "just inside the tangent lights R1");
                check(litAt(tangentDelta), "exact tangent lights R1");
                check(!litAt(tangentDelta + 0.00001), "just outside the tangent misses R1");
            }
        }
        for (int delta = -10; delta <= 10; delta += 5) {
            if (delta == 0) continue;
            const auto shifted =
                levels::withMirrorAngle(level, 4, solutions[0].mirrors[0].degrees + delta);
            check(!levels::allIlluminated(viewOf(shifted)),
                  "level 1 stays dark at " + std::to_string(delta) + " degrees off");
        }
        // 沿镜面自身方向平移不改变光路：解是一族而不是单点
        const levels::Solution alongTheLine{"slide", {{4, {520, 320}, 45}}};
        check(levels::allIlluminated(viewOf(levels::solved(level, alongTheLine))),
              "level 1 stays solved when the mirror slides along its own line");
        check(viewOf(levels::solved(level, alongTheLine)).segments.size() == 2,
              "sliding along the line keeps the two segment path");
        // 垂直镜面方向平移 10 px 仍命中，11 px 起脱靶（等效光路偏移 14.1 / 15.6 px）
        const levels::Solution sideways{"side", {{4, {507, 293}, 45}}};
        check(levels::allIlluminated(viewOf(levels::solved(level, sideways))),
              "level 1 tolerates a 14 pixel shift of the beam");
        const levels::Solution beyond{"beyond", {{4, {508, 292}, 45}}};
        check(!levels::allIlluminated(viewOf(levels::solved(level, beyond))),
              "level 1 fails once the beam shift exceeds the receiver radius");
    }

    // --- 关卡 2：初始光束被隔墙截断，两个接收器都要亮 ---
    {
        const auto start = viewOf(rounds[1]);
        check(start.segments.size() == 2, "level 2 initial beam is cut by the inner wall");
        check(near(start.segments[1].b.x, 480, 0.5), "level 2 inner wall stops the beam at x=480");
        check(viewOf(rounds[1]).illuminated.size() == 2, "level 2 has two receivers");
        const auto solvedLevel = levels::solved(rounds[1], solutions[1]);
        const auto view = viewOf(solvedLevel);
        // 两个目标分开断言，验证光束穿过第一处探测器后仍能传播到第二处。
        check(view.illuminated[0] && view.illuminated[1], "level 2 lights both receivers");
        check(view.interactions.size() == 2, "level 2 has two mirror interactions");
        const auto first = direction(view.segments[0]);
        const auto second = direction(view.segments[1]);
        const auto third = direction(view.segments[2]);
        check(near(first.x, 1) && near(first.y, 0), "level 2 first leg runs to the right");
        check(near(second.x, 0) && near(second.y, 1), "level 2 second leg runs down");
        check(near(third.x, 1) && near(third.y, 0), "level 2 third leg runs to the right");
        for (int delta = -10; delta <= 10; delta += 5) {
            if (delta == 0) continue;
            const auto shifted =
                levels::withMirrorAngle(solvedLevel, 5, solutions[1].mirrors[0].degrees + delta);
            check(!levels::allIlluminated(viewOf(shifted)),
                  "level 2 first mirror rejects " + std::to_string(delta) + " degrees");
            const auto shifted2 =
                levels::withMirrorAngle(solvedLevel, 6, solutions[1].mirrors[1].degrees + delta);
            check(!levels::allIlluminated(viewOf(shifted2)),
                  "level 2 second mirror rejects " + std::to_string(delta) + " degrees");
        }
    }

    // --- 关卡 3：玻璃折射后出射与入射平行、有横向位移 ---
    {
        const auto solvedLevel = levels::solved(rounds[2], solutions[2]);
        const auto view = viewOf(solvedLevel);
        check(view.interactions.size() == 3, "level 3 has one mirror hit and two glass crossings");
        const auto incident = direction(view.segments[1]);
        const auto inside = direction(view.segments[2]);
        const auto exit = direction(view.segments[3]);
        check(near(incident.x, 0) && near(incident.y, 1), "level 3 incident beam is vertical");
        check(inside.x < -0.2, "level 3 beam bends toward the normal inside the glass");
        const double bend = std::atan2(std::abs(inside.x), inside.y) * 180.0 / 3.14159265358979323846;
        check(bend > 13.0 && bend < 17.0,
              "level 3 internal angle is about 15 degrees from the incident direction");
        check(near(exit.x, 0) && near(exit.y, 1), "level 3 exit beam is parallel to the incident beam");
        // 入射段与出射段都接近竖直，比较它们的 x 坐标即可得到横向位移。允许范围给浮点计算和关卡几何留出余量。
        const double shift = view.segments[1].a.x - view.segments[3].a.x;
        check(shift > 20.0 && shift < 32.0, "level 3 lateral shift is between 20 and 32 pixels");
        // 折射率扫描：改变折射率会改变横向位移，说明该关依赖介质参数
        const auto lowIndex = levels::withGlassIndex(rounds[2], 11, 1.30);
        const auto lowView = viewOf(levels::solved(lowIndex, solutions[2]));
        const double lowShift = lowView.segments[1].a.x - lowView.segments[3].a.x;
        check(lowShift < shift, "lower index bends the beam less");
        const auto highIndex = levels::withGlassIndex(rounds[2], 11, 1.80);
        const auto highView = viewOf(levels::solved(highIndex, solutions[2]));
        const double highShift = highView.segments[1].a.x - highView.segments[3].a.x;
        check(highShift > shift, "higher index bends the beam more");
        for (int delta = -10; delta <= 10; delta += 5) {
            if (delta == 0) continue;
            const auto shifted =
                levels::withMirrorAngle(solvedLevel, 8, solutions[2].mirrors[0].degrees + delta);
            check(!levels::allIlluminated(viewOf(shifted)),
                  "level 3 stays dark at " + std::to_string(delta) + " degrees off");
        }
    }

    std::cout << (failures == 0 ? "all level checks passed\n"
                                : std::to_string(failures) + " level checks failed\n");
    return failures == 0 ? 0 : 1;
}
