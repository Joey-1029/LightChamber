// 关卡数据与模块适配层。负责镜面和玻璃几何构造、参考解、场景求值与实验参数配置。
#include "levels.hpp"

#include <array>
#include <cmath>
#include <stdexcept>

namespace levels {
namespace {
namespace ui = light_maze_ui;
constexpr double pi = 3.14159265358979323846;

ui::Point at(double x, double y) { return {x, y}; }

// 画布四周的墙体，四段共享 objectId 0。
// 四条墙面围成游戏区域，作为每关共享的外边界和光路终止面。
std::vector<ui::Surface> room() {
    const std::vector<ui::Surface> walls{
        {at(20, 20), at(980, 20), ui::Material::Wall, 0, 1},
        {at(980, 20), at(980, 580), ui::Material::Wall, 0, 1},
        {at(980, 580), at(20, 580), ui::Material::Wall, 0, 1},
        {at(20, 580), at(20, 20), ui::Material::Wall, 0, 1}};
    return walls;
}

// 用两端点的欧氏距离获取镜长，生成参考姿态和扫描配置时会复用。
double lengthOf(const ui::Surface& surface) {
    return std::hypot(surface.b.x - surface.a.x, surface.b.y - surface.a.y);
}

// 中点是位置的统一表示，也是玩家旋转镜面时的轴心。
ui::Point centerOf(const ui::Surface& surface) {
    return {(surface.a.x + surface.b.x) * 0.5, (surface.a.y + surface.b.y) * 0.5};
}

}  // namespace

// 由中点、长度和角度构造对称端点，保证旋转或应用参考解时镜长一致。
ui::Surface makeMirror(ui::Point center, double length, double degrees) {
    if (!(length > 0) || !std::isfinite(degrees))
        throw std::invalid_argument("Mirror length and angle must be valid");
    const double radians = degrees * pi / 180.0;
    const ui::Point arm{std::cos(radians) * length * 0.5, std::sin(radians) * length * 0.5};
    return {{center.x - arm.x, center.y - arm.y},
            {center.x + arm.x, center.y + arm.y},
            ui::Material::Mirror, 1, 1.0};
}

// 以局部长轴和厚度轴构造旋转矩形玻璃。半长与半厚分别沿两轴应用。
std::vector<ui::Surface> makeGlass(ui::Point center, double halfLength, double halfThickness,
                                   double degrees, int objectId, double index) {
    if (!(halfLength > 0) || !(halfThickness > 0) || !(index > 0) || objectId < 0)
        throw std::invalid_argument("Invalid glass block");
    const double radians = degrees * pi / 180.0;
    const ui::Point u{std::cos(radians), std::sin(radians)};
    // v 是 u 在二维坐标中的垂直方向。长轴使用 u，厚度轴使用 v，因此旋转后边仍然互相垂直。
    const ui::Point v{-std::sin(radians), std::cos(radians)};
    // 正负系数组合给出四个顶点。相邻顶点连边，最后一边回到第一个顶点形成闭合轮廓。
    const auto corner = [&](double signU, double signV) {
        return ui::Point{center.x + u.x * halfLength * signU + v.x * halfThickness * signV,
                         center.y + u.y * halfLength * signU + v.y * halfThickness * signV};
    };
    const std::array<ui::Point, 4> c{corner(1, 1), corner(-1, 1), corner(-1, -1), corner(1, -1)};
    std::vector<ui::Surface> edges;
    // 同一玻璃的四条边共享 objectId 与折射率，追踪时才能识别进入和离开同一介质。
    for (std::size_t i = 0; i < c.size(); ++i)
        edges.push_back({c[i], c[(i + 1) % c.size()], ui::Material::Glass, objectId, index});
    return edges;
}

// 按展示顺序创建单镜反射、双镜绕墙和玻璃折射三关。可动索引指向各自的 surfaces 数组。
std::vector<ui::Level> build() {
    std::vector<ui::Level> rounds;

    // 第 1 关：一面可动镜面。光源水平向右，正解需把光束转成竖直向下。
    ui::Level first;
    first.name = "1 Mirror link";
    first.surfaces = room();
    // 光源和镜面中点同处 y=300。镜面保持原中点并转到 45 度时，水平光在 (500,300) 反射后沿 x=500 向下，正好经过目标圆心。
    first.source = {{100, 300}, {1, 0}};
    first.receivers = {{{500, 500}, 15}};
    first.surfaces.push_back(makeMirror({500, 300}, 220, 20));  // 初始 20 度
    first.movableMirrors = {first.surfaces.size() - 1};
    rounds.push_back(first);

    // 第 2 关：两面镜面、一面隔墙、两个接收器。初始水平光束被隔墙截断。
    ui::Level second;
    second.name = "2 Double bounce";
    second.surfaces = room();
    // 隔墙竖直放在 x=480，覆盖 y=120 到 420。参考解最后一段位于 y=470，可从隔墙下方通过。
    second.surfaces.push_back({at(480, 120), at(480, 420), ui::Material::Wall, 3, 1});
    second.surfaces.push_back(makeMirror({300, 200}, 220, 25));   // 初始 25 度
    second.surfaces.push_back(makeMirror({300, 470}, 220, 60));   // 初始 60 度
    second.source = {{100, 200}, {1, 0}};
    // 两个接收器分别落在参考解的向下段和最终向右段，测试要同时检查两者是否点亮。
    second.receivers = {{{300, 350}, 13}, {{700, 470}, 15}};
    second.movableMirrors = {5, 6};
    rounds.push_back(second);

    // 第 3 关：固定矩形玻璃块 + 一面可动镜面。倾角 40 度的玻璃使竖直光束产生折射。
    ui::Level third;
    third.name = "3 Glass slab";
    third.surfaces = room();
    // 玻璃块以中心、两个半轴长度和倾角定义，第三关用固定玻璃与可动镜面组合。
    const auto glass = makeGlass({560, 380}, 120, 45, 40, 11, 1.52);
    third.surfaces.insert(third.surfaces.end(), glass.begin(), glass.end());
    third.surfaces.push_back(makeMirror({580, 120}, 220, 55));    // 初始 55 度
    third.source = {{100, 120}, {1, 0}};
    // 探测器横坐标与上方镜面中心不同，用于承接平板出射的横向位移。半径给出了有限的命中容差。
    third.receivers = {{{554, 505}, 15}};
    third.movableMirrors = {8};
    rounds.push_back(third);

    // 构造完成后检查可动索引，保证界面只会修改有效镜面。
    for (const auto& round : rounds) {
        if (round.receivers.empty()) throw std::logic_error("Every level needs a receiver");
        for (const auto i : round.movableMirrors)
            if (i >= round.surfaces.size() || round.surfaces[i].material != ui::Material::Mirror)
                throw std::logic_error("Movable surface must be a mirror");
    }
    return rounds;
}

// 参考解保存目标镜面索引、中点与角度，供自动测试和实验图复用。
std::vector<Solution> solutions() {
    // 参考解只给出一组可行姿态。实际游戏允许连续转动，是否通关取决于光路与各接收器的距离。
    const Solution first{"Level 1", {{4, {500, 300}, 45}}};
    const Solution second{"Level 2", {{5, {300, 200}, 45}, {6, {300, 470}, 45}}};
    const Solution third{"Level 3", {{8, {580, 120}, 45}}};
    return {first, second, third};
}

// 在关卡副本上应用参考姿态，读取原本长度重建线段。
ui::Level solved(const ui::Level& level, const Solution& solution) {
    ui::Level copy = level;
    for (const auto& pose : solution.mirrors) {
        if (pose.surface >= copy.surfaces.size())
            throw std::invalid_argument("Solution references an unknown surface");
        const auto& target = copy.surfaces[pose.surface];
        if (target.material != ui::Material::Mirror)
            throw std::invalid_argument("Solution must reference a mirror");
        const int objectId = target.objectId;
        copy.surfaces[pose.surface] =
            makeMirror(pose.center, lengthOf(target), pose.degrees);
        copy.surfaces[pose.surface].objectId = objectId;
    }
    return copy;
}

// 将界面层表面数据转换为光学场景，保留材料、边序、物体编号和折射率。
optics::Scene toScene(const ui::Level& level) {
    optics::Scene scene;
    scene.surfaces.reserve(level.surfaces.size());
    for (const auto& surface : level.surfaces) {
        optics::Material material = optics::Material::Wall;
        if (surface.material == ui::Material::Mirror) material = optics::Material::Mirror;
        else if (surface.material == ui::Material::Glass) material = optics::Material::Glass;
        const optics::Surface converted{{surface.a.x, surface.a.y},
                                        {surface.b.x, surface.b.y},
                                        material, surface.objectId, surface.index};
        scene.surfaces.push_back(converted);
    }
    return scene;
}

// 把关卡转换成射线和场景，追踪后生成绘制线段、原理箭头和接收器状态。
ui::TraceView evaluate(const ui::Level& level) {
    const optics::Scene scene = toScene(level);
    const optics::Ray ray{{level.source.origin.x, level.source.origin.y},
                          {level.source.direction.x, level.source.direction.y}};
    // 先形成普通路径。无论是否启用光谱，它都提供可对应实际交点的解释箭头数据。
    const auto path = optics::trace(scene, ray);
    ui::TraceView view;
    view.reachedLimit = path.reachedLimit;
    for (std::size_t i = 0; i < path.segments.size(); ++i) {
        const auto& segment = path.segments[i];
        const ui::Segment drawn{{segment.a.x, segment.a.y}, {segment.b.x, segment.b.y}};
        // 普通线段的波长和能量使用默认值。交点标注在下面另行构造，撞墙后没有下一段时不生成出射箭头。
        view.segments.push_back(drawn);
        // 只有有效命中且存在下一段时才生成交点标注，出射方向由相邻的下一线段提供。
        if (segment.surfaceId < 0 || i + 1 == path.segments.size()) continue;
        const auto& surface = scene.surfaces[segment.surfaceId];
        const auto edge = surface.b - surface.a;
        auto normal = optics::normalized({-edge.y, edge.x});
        const auto incoming = optics::normalized(segment.b - segment.a);
        if (optics::dot(incoming, normal) > 0) normal = normal * -1;
        // 后一段提供出射方向，当前段的方向作为入射方向。法线统一指向入射侧。
        const auto& next = path.segments[i + 1];
        // 直接取下一段的方向，而不使用下一段的原点减交点。起点有防自交偏移，绘制箭头时会再归一化方向。
        const optics::Vec2 outgoing = next.b - next.a;
        const ui::Interaction event{{segment.b.x, segment.b.y},
                                    {normal.x, normal.y},
                                    {incoming.x, incoming.y},
                                    {outgoing.x, outgoing.y}};
        view.interactions.push_back(event);
    }
    // 按原顺序求每个接收器的命中状态，绘制层可按索引对应接收器。
    for (const auto& receiver : level.receivers) {
        const optics::Receiver probe{{receiver.center.x, receiver.center.y}, receiver.radius};
        view.illuminated.push_back(optics::illuminated(path, probe));
    }
    // 光谱模式替换显示线段和点亮结果。交点箭头沿用此前普通路径整理的参考数据。
    if(level.spectrum) {
        view.segments.clear();
        const auto spectrum=optics::traceSpectrum(scene,ray);
        for(const auto& beam:spectrum)
            view.segments.push_back({{beam.geometry.a.x,beam.geometry.a.y},
                {beam.geometry.b.x,beam.geometry.b.y},beam.wavelength,beam.energy});
        view.illuminated.clear();
        for(const auto& receiver:level.receivers) {
            optics::TraceResult visible;
            for(const auto& beam:spectrum)
                // 只将能量至少为 0.05 的光谱线段送入几何命中检查，判断基于单条合格支路。
                if(beam.energy>=0.05) visible.segments.push_back(beam.geometry);
            view.illuminated.push_back(optics::illuminated(visible,
                {{receiver.center.x,receiver.center.y},receiver.radius}));
        }
    }
    return view;
}

// 跨测试与工具共享的全点亮判定，空接收器列表不视为通关。
bool allIlluminated(const ui::TraceView& view) {
    if (view.illuminated.empty()) return false;
    for (const bool lit : view.illuminated)
        if (!lit) return false;
    return true;
}

// 在副本上改镜面角度，保留原中点与长度，用于角度扫描实验。
ui::Level withMirrorAngle(const ui::Level& level, std::size_t surface, double degrees) {
    if (surface >= level.surfaces.size()) throw std::invalid_argument("Unknown surface");
    ui::Level copy = level;
    const auto& target = copy.surfaces[surface];
    const int objectId = target.objectId;
    copy.surfaces[surface] = makeMirror(centerOf(target), lengthOf(target), degrees);
    copy.surfaces[surface].objectId = objectId;
    return copy;
}

// 在副本上更新指定玻璃的全部边，确保同一介质的折射率一致。
ui::Level withGlassIndex(const ui::Level& level, int objectId, double index) {
    if (!(index > 0)) throw std::invalid_argument("Invalid refractive index");
    ui::Level copy = level;
    for (auto& surface : copy.surfaces)
        if (surface.material == ui::Material::Glass && surface.objectId == objectId)
            surface.index = index;
    return copy;
}

}  // namespace levels
