#include "light_maze_ui.hpp"
#include "optics.hpp"

namespace light_maze_ui { bool checkInteraction(const Level& level, Evaluate evaluate); }

namespace {
namespace ui = light_maze_ui;

optics::Vec2 toOptics(ui::Point p) { return {p.x, p.y}; }
ui::Point toUi(optics::Vec2 p) { return {p.x, p.y}; }

optics::Material toOptics(ui::Material material) {
    switch (material) {
        case ui::Material::Mirror: return optics::Material::Mirror;
        case ui::Material::Glass: return optics::Material::Glass;
        default: return optics::Material::Wall;
    }
}

ui::TraceView evaluate(const ui::Level& level) {
    optics::Scene scene;
    for (const auto& surface : level.surfaces)
        scene.surfaces.push_back({toOptics(surface.a), toOptics(surface.b),
                                  toOptics(surface.material), surface.objectId, surface.index});
    const auto path = optics::trace(scene, {toOptics(level.source.origin), toOptics(level.source.direction)});
    ui::TraceView view;
    view.reachedLimit = path.reachedLimit;
    for (std::size_t i = 0; i < path.segments.size(); ++i) {
        const auto& segment = path.segments[i];
        view.segments.push_back({toUi(segment.a), toUi(segment.b)});
        if (segment.surfaceId < 0 || i + 1 == path.segments.size()) continue;
        const auto& surface = scene.surfaces[segment.surfaceId];
        const auto edge = surface.b - surface.a;
        auto normal = optics::normalized({-edge.y, edge.x});
        const auto incoming = optics::normalized(segment.b - segment.a);
        if (optics::dot(incoming, normal) > 0) normal = normal * -1;
        const auto& next = path.segments[i + 1];
        view.interactions.push_back({toUi(segment.b), toUi(normal), toUi(incoming),
                                     toUi(optics::normalized(next.b - next.a))});
    }
    for (const auto& receiver : level.receivers)
        view.illuminated.push_back(optics::illuminated(path, {toOptics(receiver.center), receiver.radius}));
    return view;
}

std::vector<ui::Level> demonstrationLevels() {
    using M = ui::Material;
    const std::vector<ui::Surface> walls{
        {{20, 20}, {980, 20}, M::Wall, 0, 1},
        {{980, 20}, {980, 580}, M::Wall, 0, 1},
        {{980, 580}, {20, 580}, M::Wall, 0, 1},
        {{20, 580}, {20, 20}, M::Wall, 0, 1}
    };
    ui::Level first{"Mirror demo", walls, {{100, 300}, {1, 0}}, {{{500, 500}, 15}}, {4}};
    first.surfaces.push_back({{400, 220}, {600, 380}, M::Mirror, 1, 1});
    return {first};
}
}

int main(int argc, char** argv) {
    const auto levels = demonstrationLevels();
    if (argc == 2 && std::string(argv[1]) == "--check") {
        auto level = levels.front();
        if (evaluate(level).illuminated.front()) return 1;
        level.surfaces[4].a = {400, 200};
        level.surfaces[4].b = {600, 400};
        const auto result = evaluate(level);
        return result.segments.size() == 2 && result.interactions.size() == 1 &&
               result.illuminated.front() && !result.reachedLimit &&
               ui::checkInteraction(levels.front(), evaluate) ? 0 : 1;
    }
    ui::run(levels, evaluate, 1000, 600);
}
