#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace light_maze_ui {

struct Point { double x, y; };
enum class Material { Wall, Mirror, Glass };
struct Surface { Point a, b; Material material; int objectId; double index; };
struct Receiver { Point center; double radius; };
struct Ray { Point origin, direction; };

struct Level {
    std::string name;
    std::vector<Surface> surfaces;
    Ray source;
    std::vector<Receiver> receivers;
    std::vector<std::size_t> movableMirrors;
    bool spectrum=false;
};

struct Segment { Point a, b; double wavelength=0; double energy=1; };
struct Interaction { Point hit, normal, incoming, outgoing; };
struct TraceView {
    std::vector<Segment> segments;
    std::vector<Interaction> interactions;
    std::vector<bool> illuminated;
    bool reachedLimit = false;
};

using Evaluate = std::function<TraceView(const Level&)>;
void run(const std::vector<Level>& levels, Evaluate evaluate, int width = 960, int height = 640);

}
