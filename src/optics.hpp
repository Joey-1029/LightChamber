// 光学模块公共类型与接口。上层传入几何场景和射线，取得路径及接收器判定。
#pragma once
#include <vector>
namespace optics {
// 二维向量既可表示位置也可表示方向，坐标单位由调用者保持一致。
struct Vec2 {
    double x=0, y=0;
    Vec2 operator+(Vec2 b) const { return {x+b.x,y+b.y}; }
    Vec2 operator-(Vec2 b) const { return {x-b.x,y-b.y}; }
    Vec2 operator*(double s) const { return {x*s,y*s}; }
};
double dot(Vec2 a, Vec2 b);
// 返回单位向量。零长、近零或非有限长度方向属于无效输入。
Vec2 normalized(Vec2 v);
Vec2 reflect(Vec2 direction, Vec2 normal);
// normal points toward incident medium. False means total internal reflection.
bool refract(Vec2 direction, Vec2 normal, double fromIndex, double toIndex, Vec2& result);
// 墙终止传播，镜面反射，玻璃边界参与介质切换。
enum class Material { Wall, Mirror, Glass };
// a、b 是有限边的端点。玻璃边的 objectId 标识所属介质，index 是折射率。
struct Surface { Vec2 a,b; Material material; int objectId; double index=1.5; };
// Glass surfaces must form closed, non-overlapping polygons.
// Emitters start outside glass. Indices must be positive.
struct Scene { std::vector<Surface> surfaces; };
// direction 可为非单位向量，追踪入口会归一化。
struct Ray { Vec2 origin,direction; };
// 一段路径及其终点命中的表面索引。surfaceId 为 -1 表示终点未命中表面。
struct Segment { Vec2 a,b; int surfaceId; };
// 接收器是圆形检测区域，其几何用于命中判断。
struct Receiver { Vec2 center; double radius=10; };
// 线段按传播顺序记录。reachedLimit 表示普通追踪耗尽段数预算。
struct TraceResult {
    std::vector<Segment> segments;
    bool reachedLimit=false;
};
// 默认最多追踪 64 段，传播长度预算为 5000，位置和长度沿用场景单位。
TraceResult trace(const Scene& scene, Ray ray, int maxBounces=64, double maxDistance=5000);
// 光谱线段附带纳米波长与相对能量，绘制和点亮判断可以分别使用这些值。
struct SpectralSegment {
    Segment geometry;
    double wavelength;
    double energy;
};
// 从空气追踪三个代表波长并收集所有保留的支路线段。
std::vector<SpectralSegment> traceSpectrum(const Scene& scene, Ray ray);
// 接收器是闭圆盘，线段中部或端点恰好相切也命中。超出有限线段的延长线不参与判定。
bool illuminated(const TraceResult& path, const Receiver& receiver);
}
