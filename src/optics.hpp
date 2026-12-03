#pragma once
#include <vector>
namespace optics {
struct Vec2 {
    double x=0, y=0;
    Vec2 operator+(Vec2 b) const { return {x+b.x,y+b.y}; }
    Vec2 operator-(Vec2 b) const { return {x-b.x,y-b.y}; }
    Vec2 operator*(double s) const { return {x*s,y*s}; }
};
double dot(Vec2 a, Vec2 b);
Vec2 normalized(Vec2 v);
Vec2 reflect(Vec2 direction, Vec2 normal);
// normal points toward incident medium. False means total internal reflection.
bool refract(Vec2 direction, Vec2 normal, double fromIndex, double toIndex, Vec2& result);
enum class Material { Wall, Mirror, Glass };
struct Surface { Vec2 a,b; Material material; int objectId; double index=1.5; };
// Glass surfaces must form closed, non-overlapping polygons.
// Emitters start outside glass. Indices must be positive.
struct Scene { std::vector<Surface> surfaces; };
struct Ray { Vec2 origin,direction; };
struct Segment { Vec2 a,b; int surfaceId; };
struct Receiver { Vec2 center; double radius=10; };
struct TraceResult {
    std::vector<Segment> segments;
    bool reachedLimit=false;
};
TraceResult trace(const Scene& scene, Ray ray, int maxBounces=64, double maxDistance=5000);
struct SpectralSegment {
    Segment geometry;
    double wavelength;
    double energy;
};
std::vector<SpectralSegment> traceSpectrum(const Scene& scene, Ray ray);
bool illuminated(const TraceResult& path, const Receiver& receiver);
}
