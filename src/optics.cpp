#include "optics.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace optics {
namespace {
constexpr double epsilon=1e-7;
double cross(Vec2 a,Vec2 b) { return a.x*b.y-a.y*b.x; }
}
double dot(Vec2 a,Vec2 b) { return a.x*b.x+a.y*b.y; }
Vec2 normalized(Vec2 v) {
    double length=std::hypot(v.x,v.y);
    if (!std::isfinite(length) || length<epsilon) throw std::invalid_argument("Invalid vector");
    return v*(1.0/length);
}
Vec2 reflect(Vec2 direction,Vec2 normal) {
    direction=normalized(direction); normal=normalized(normal);
    return normalized(direction-normal*(2*dot(direction,normal)));
}
bool refract(Vec2 direction,Vec2 normal,double fromIndex,double toIndex,Vec2& result) {
    if (!(fromIndex>0) || !(toIndex>0) || !std::isfinite(fromIndex+toIndex))
        throw std::invalid_argument("Invalid refractive index");
    direction=normalized(direction); normal=normalized(normal);
    if(dot(direction,normal)>0) normal=normal*(-1);
    double cosine=std::max(0.0,std::min(1.0,-dot(direction,normal)));
    double ratio=fromIndex/toIndex;
    double discriminant=1-ratio*ratio*(1-cosine*cosine);
    if(discriminant < -epsilon) return false;
    result=normalized(direction*ratio+normal*(ratio*cosine-std::sqrt(std::max(0.0,discriminant))));
    return true;
}
TraceResult trace(const Scene& scene,Ray ray,int maxBounces,double maxDistance) {
    if(maxBounces<=0 || !(maxDistance>0) || !std::isfinite(maxDistance))
        throw std::invalid_argument("Invalid trace limits");
    ray.direction=normalized(ray.direction);
    TraceResult result;
    int mediumId=-1;
    double mediumIndex=1.0;
    double remaining=maxDistance;
    for(int bounce=0;bounce<maxBounces;++bounce) {
        double nearest=remaining;
        int hit=-1;
        for(std::size_t i=0;i<scene.surfaces.size();++i) {
            const auto& surface=scene.surfaces[i];
            Vec2 edge=surface.b-surface.a;
            double denominator=cross(ray.direction,edge);
            if(std::abs(denominator)<epsilon) continue;
            Vec2 offset=surface.a-ray.origin;
            double distance=cross(offset,edge)/denominator;
            double fraction=cross(offset,ray.direction)/denominator;
            if(distance>epsilon && distance<nearest && fraction>=0 && fraction<=1) {
                nearest=distance; hit=static_cast<int>(i);
            }
        }
        Vec2 end=ray.origin+ray.direction*nearest;
        result.segments.push_back({ray.origin,end,hit});
        remaining-=nearest;
        if(hit<0) return result;
        const auto& surface=scene.surfaces[hit];
        if(surface.material==Material::Wall || remaining<=epsilon) return result;
        Vec2 edge=surface.b-surface.a;
        Vec2 normal=normalized({-edge.y,edge.x});
        if(dot(normal,ray.direction)>0) normal=normal*(-1);
        Vec2 next;
        if(surface.material==Material::Mirror) next=reflect(ray.direction,normal);
        else {
            bool leaving=mediumId==surface.objectId;
            double targetIndex=leaving?1.0:surface.index;
            if(refract(ray.direction,normal,mediumIndex,targetIndex,next)) {
                mediumId=leaving?-1:surface.objectId;
                mediumIndex=targetIndex;
            } else next=reflect(ray.direction,normal);
        }
        ray.origin=end+next*(epsilon*10);
        ray.direction=next;
        remaining-=epsilon*10;
        if(remaining<=epsilon) return result;
    }
    result.reachedLimit=true;
    return result;
}
bool illuminated(const TraceResult& path,const Receiver& receiver) {
    if(receiver.radius<0) throw std::invalid_argument("Invalid receiver radius");
    for(const auto& segment:path.segments) {
        Vec2 edge=segment.b-segment.a;
        double squaredLength=dot(edge,edge);
        double fraction=squaredLength>0?dot(receiver.center-segment.a,edge)/squaredLength:0;
        fraction=std::max(0.0,std::min(1.0,fraction));
        Vec2 difference=receiver.center-(segment.a+edge*fraction);
        if(dot(difference,difference)<=receiver.radius*receiver.radius) return true;
    }
    return false;
}
}
