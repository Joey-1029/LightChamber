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
std::vector<ui::Surface> room() {
    const std::vector<ui::Surface> walls{
        {at(20, 20), at(980, 20), ui::Material::Wall, 0, 1},
        {at(980, 20), at(980, 580), ui::Material::Wall, 0, 1},
        {at(980, 580), at(20, 580), ui::Material::Wall, 0, 1},
        {at(20, 580), at(20, 20), ui::Material::Wall, 0, 1}};
    return walls;
}

double lengthOf(const ui::Surface& surface) {
    return std::hypot(surface.b.x - surface.a.x, surface.b.y - surface.a.y);
}

ui::Point centerOf(const ui::Surface& surface) {
    return {(surface.a.x + surface.b.x) * 0.5, (surface.a.y + surface.b.y) * 0.5};
}

double degreesOf(const ui::Surface& surface) {
    return std::atan2(surface.b.y - surface.a.y, surface.b.x - surface.a.x) * 180.0 / pi;
}
}  // namespace

ui::Surface makeMirror(ui::Point center, double length, double degrees) {
    if (!(length > 0) || !std::isfinite(degrees))
        throw std::invalid_argument("Mirror length and angle must be valid");
    const double radians = degrees * pi / 180.0;
    const ui::Point arm{std::cos(radians) * length * 0.5, std::sin(radians) * length * 0.5};
    return {{center.x - arm.x, center.y - arm.y},
            {center.x + arm.x, center.y + arm.y},
            ui::Material::Mirror, 1, 1.0};
}

std::vector<ui::Surface> makeGlass(ui::Point center, double halfLength, double halfThickness,
                                   double degrees, int objectId, double index) {
    if (!(halfLength > 0) || !(halfThickness > 0) || !(index > 0) || objectId < 0)
        throw std::invalid_argument("Invalid glass block");
    const double radians = degrees * pi / 180.0;
    const ui::Point u{std::cos(radians), std::sin(radians)};
    const ui::Point v{-std::sin(radians), std::cos(radians)};
    const auto corner = [&](double signU, double signV) {
        return ui::Point{center.x + u.x * halfLength * signU + v.x * halfThickness * signV,
                         center.y + u.y * halfLength * signU + v.y * halfThickness * signV};
    };
    const std::array<ui::Point, 4> c{corner(1, 1), corner(-1, 1), corner(-1, -1), corner(1, -1)};
    std::vector<ui::Surface> edges;
    for (std::size_t i = 0; i < c.size(); ++i)
        edges.push_back({c[i], c[(i + 1) % c.size()], ui::Material::Glass, objectId, index});
    return edges;
}

std::vector<ui::Level> build() {
    std::vector<ui::Level> rounds;

    // 第 1 关：一面可动镜面。光源水平向右，正解需把光束转成竖直向下。
    ui::Level first;
    first.name = "1 Mirror link";
    first.surfaces = room();
    first.source = {{100, 300}, {1, 0}};
    first.receivers = {{{500, 500}, 15}};
    first.surfaces.push_back(makeMirror({500, 300}, 220, 20));  // 初始 20 度
    first.movableMirrors = {first.surfaces.size() - 1};
    rounds.push_back(first);

    // 第 2 关：两面镜面、一面隔墙、两个接收器。初始水平光束被隔墙截断。
    ui::Level second;
    second.name = "2 Double bounce";
    second.surfaces = room();
    second.surfaces.push_back({at(480, 120), at(480, 420), ui::Material::Wall, 3, 1});
    second.surfaces.push_back(makeMirror({300, 200}, 220, 25));   // 初始 25 度
    second.surfaces.push_back(makeMirror({300, 470}, 220, 60));   // 初始 60 度
    second.source = {{100, 200}, {1, 0}};
    second.receivers = {{{300, 350}, 13}, {{700, 470}, 15}};
    second.movableMirrors = {5, 6};
    rounds.push_back(second);

    // 第 3 关：固定矩形玻璃块 + 一面可动镜面。倾角 40 度的玻璃使竖直光束产生折射。
    ui::Level third;
    third.name = "3 Glass slab";
    third.surfaces = room();
    const auto glass = makeGlass({560, 380}, 120, 45, 40, 11, 1.52);
    third.surfaces.insert(third.surfaces.end(), glass.begin(), glass.end());
    third.surfaces.push_back(makeMirror({580, 120}, 220, 55));    // 初始 55 度
    third.source = {{100, 120}, {1, 0}};
    third.receivers = {{{554, 505}, 15}};
    third.movableMirrors = {8};
    rounds.push_back(third);

    for (const auto& round : rounds) {
        if (round.receivers.empty()) throw std::logic_error("Every level needs a receiver");
        for (const auto i : round.movableMirrors)
            if (i >= round.surfaces.size() || round.surfaces[i].material != ui::Material::Mirror)
                throw std::logic_error("Movable surface must be a mirror");
    }
    return rounds;
}

std::vector<Solution> solutions() {
    // 镜面绕自身中点旋转 5 度的整数倍即可达到正解角度，长度与中点保持不变。
    const Solution first{"Level 1", {{4, {500, 300}, 45}}};
    const Solution second{"Level 2", {{5, {300, 200}, 45}, {6, {300, 470}, 45}}};
    const Solution third{"Level 3", {{8, {580, 120}, 45}}};
    return {first, second, third};
}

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

bool reachableBySteps(const ui::Level& level, const MirrorPose& pose) {
    if (pose.surface >= level.surfaces.size()) return false;
    const auto& surface = level.surfaces[pose.surface];
    const ui::Point center = centerOf(surface);
    const double start = degreesOf(surface);
    const double delta = pose.degrees - start;
    const bool sameCenter = std::hypot(center.x - pose.center.x, center.y - pose.center.y) < 1e-9;
    const double steps = delta / 5.0;
    return sameCenter && std::abs(steps - std::round(steps)) < 1e-9 &&
           std::abs(delta) <= 360.0;
}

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

ui::TraceView evaluate(const ui::Level& level) {
    const optics::Scene scene = toScene(level);
    const optics::Ray ray{{level.source.origin.x, level.source.origin.y},
                          {level.source.direction.x, level.source.direction.y}};
    const auto path = optics::trace(scene, ray);
    ui::TraceView view;
    view.reachedLimit = path.reachedLimit;
    for (std::size_t i = 0; i < path.segments.size(); ++i) {
        const auto& segment = path.segments[i];
        const ui::Segment drawn{{segment.a.x, segment.a.y}, {segment.b.x, segment.b.y}};
        view.segments.push_back(drawn);
        if (segment.surfaceId < 0 || i + 1 == path.segments.size()) continue;
        const auto& surface = scene.surfaces[segment.surfaceId];
        const auto edge = surface.b - surface.a;
        auto normal = optics::normalized({-edge.y, edge.x});
        const auto incoming = optics::normalized(segment.b - segment.a);
        if (optics::dot(incoming, normal) > 0) normal = normal * -1;
        const auto& next = path.segments[i + 1];
        const optics::Vec2 outgoing = next.b - next.a;
        const ui::Interaction event{{segment.b.x, segment.b.y},
                                    {normal.x, normal.y},
                                    {incoming.x, incoming.y},
                                    {outgoing.x, outgoing.y}};
        view.interactions.push_back(event);
    }
    for (const auto& receiver : level.receivers) {
        const optics::Receiver probe{{receiver.center.x, receiver.center.y}, receiver.radius};
        view.illuminated.push_back(optics::illuminated(path, probe));
    }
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
                if(beam.energy>=0.05) visible.segments.push_back(beam.geometry);
            view.illuminated.push_back(optics::illuminated(visible,
                {{receiver.center.x,receiver.center.y},receiver.radius}));
        }
    }
    return view;
}

bool allIlluminated(const ui::TraceView& view) {
    if (view.illuminated.empty()) return false;
    for (const bool lit : view.illuminated)
        if (!lit) return false;
    return true;
}

ui::Level withMirrorAngle(const ui::Level& level, std::size_t surface, double degrees) {
    if (surface >= level.surfaces.size()) throw std::invalid_argument("Unknown surface");
    ui::Level copy = level;
    const auto& target = copy.surfaces[surface];
    const int objectId = target.objectId;
    copy.surfaces[surface] = makeMirror(centerOf(target), lengthOf(target), degrees);
    copy.surfaces[surface].objectId = objectId;
    return copy;
}

ui::Level withGlassIndex(const ui::Level& level, int objectId, double index) {
    if (!(index > 0)) throw std::invalid_argument("Invalid refractive index");
    ui::Level copy = level;
    for (auto& surface : copy.surfaces)
        if (surface.material == ui::Material::Glass && surface.objectId == objectId)
            surface.index = index;
    return copy;
}

}  // namespace levels
