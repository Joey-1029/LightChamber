// 二维几何光学核心。普通追踪返回一条连续路径，光谱追踪则保留各波长的反射与透射支路。
#include "optics.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace optics {
namespace {
// 短射线与无效方向的保护阈值。边界接触的容差更小，单位为场景像素。
constexpr double epsilon=1e-7;
constexpr double contactTolerance=1e-9;
// 二维叉积的标量形式。符号表示向量相对转向，接近零时两向量接近平行。
double cross(Vec2 a,Vec2 b) { return a.x*b.y-a.y*b.x; }

// 光线恰好经过玻璃顶点时，两条邻边都可能报告同一个交点。
// 看两条边的另一端落在射线的哪侧：分居两侧说明真正穿越；
// 同侧或沿边掠过只算相切，不能切换介质或产生虚假的菲涅耳分光。
bool crossesGlassCorner(const Scene& scene, int objectId, Vec2 corner, Vec2 direction) {
    bool positive=false, negative=false;
    const auto samePoint=[&](Vec2 p) {
        return std::hypot(p.x-corner.x, p.y-corner.y)<=contactTolerance;
    };
    for(const auto& side:scene.surfaces) {
        if(side.material!=Material::Glass || side.objectId!=objectId) continue;
        Vec2 other;
        if(samePoint(side.a)) other=side.b;
        else if(samePoint(side.b)) other=side.a;
        else continue;
        const double sign=cross(direction,other-corner);
        if(sign>contactTolerance) positive=true;
        if(sign<-contactTolerance) negative=true;
    }
    return positive && negative;
}
}
double dot(Vec2 a,Vec2 b) { return a.x*b.x+a.y*b.y; }
// 统一将方向与法线变成单位向量，便于用点积取方向余弦，并使射线参数等于传播距离。
Vec2 normalized(Vec2 v) {
    double length=std::hypot(v.x,v.y);
    if (!std::isfinite(length) || length<epsilon) throw std::invalid_argument("Invalid vector");
    return v*(1.0/length);
}
// 镜面反射公式：从传播方向中减去两倍法线投影，保留切向分量并反转法向分量。
Vec2 reflect(Vec2 direction,Vec2 normal) {
    direction=normalized(direction); normal=normalized(normal);
    return normalized(direction-normal*(2*dot(direction,normal)));
}
// 按斯涅尔定律计算透射方向。返回 false 表示当前入射角发生全反射。
bool refract(Vec2 direction,Vec2 normal,double fromIndex,double toIndex,Vec2& result) {
    if (!(fromIndex>0) || !(toIndex>0) || !std::isfinite(fromIndex+toIndex))
        throw std::invalid_argument("Invalid refractive index");
    direction=normalized(direction); normal=normalized(normal);
    // 让法线朝向入射侧，使 -dot(direction, normal) 对应非负的入射角余弦。
    if(dot(direction,normal)>0) normal=normal*(-1);
    double cosine=std::max(0.0,std::min(1.0,-dot(direction,normal)));
    // 折射率比 n1/n2 将入射方向的切向分量转换为透射方向的切向分量。
    // 设 η=n1/n2，cosine=cos θi。由斯涅尔定律，sin² θt=η²(1−cos² θi)，所以判别量是 cos² θt。
    double ratio=fromIndex/toIndex;
    double discriminant=1-ratio*ratio*(1-cosine*cosine);
    // 判别量相当于透射角余弦的平方。明显为负时没有实数透射方向。
    // 接近零的小负值由下方的 max 钳制，避免临界角处的浮点舍入触发无效开方。
    if(discriminant < -1e-12) return false;
    // 将入射方向乘 η 后，再沿法线补偿。补偿项先消掉原向量缩放后的法向分量，再加入指向透射侧的 −sqrt(k)。
    result=normalized(direction*ratio+normal*(ratio*cosine-std::sqrt(std::max(0.0,discriminant))));
    return true;
}
// 从空气中发射普通射线。每轮先记录一段，再由最近命中的材料决定是否继续。
TraceResult trace(const Scene& scene,Ray ray,int maxBounces,double maxDistance) {
    if(maxBounces<=0 || !(maxDistance>0) || !std::isfinite(maxDistance))
        throw std::invalid_argument("Invalid trace limits");
    ray.direction=normalized(ray.direction);
    TraceResult result;
    // 空气用介质编号 -1 和折射率 1.0 表示。玻璃的各条边共享同一物体编号。
    int mediumId=-1;
    double mediumIndex=1.0;
    double remaining=maxDistance;
    // 逐段搜索。剩余传播距离既是本轮最远候选距离，也是没有交点时线段的截断位置。
    for(int bounce=0;bounce<maxBounces;++bounce) {
        double nearest=remaining;
        int hit=-1;
        // 扫描所有表面并选取射线前方的最近交点。墙、镜和玻璃按实际距离依次生效。
        for(std::size_t i=0;i<scene.surfaces.size();++i) {
            const auto& surface=scene.surfaces[i];
            Vec2 edge=surface.b-surface.a;
            // 求解 origin + t * direction = a + u * edge。方向已单位化，t 可直接作为长度。
            double denominator=cross(ray.direction,edge);
            // 入射方向已单位化。按边长缩放平行判据，避免一条贴着镜面走的光反复自交。
            const double edgeLength=std::hypot(edge.x,edge.y);
            if(edgeLength<epsilon || std::abs(denominator)<=1e-12*edgeLength) continue;
            Vec2 offset=surface.a-ray.origin;
            // 对 tD−uE=A−P 两侧与 E 取叉积，E×E 消失，得到 t。再与 D 取叉积得到 u。
            // 例如近墙 t=5、远墙 t=10，哪条边先存入数组都不会改变最近命中。
            double distance=cross(offset,edge)/denominator;
            double fraction=cross(offset,ray.direction)/denominator;
            // 镜面和墙保留端点。把极小的位置容差换算成 u 的容差，不受边长影响。
            const double margin=contactTolerance/edgeLength;
            if(distance<=epsilon || distance>=nearest || fraction < -margin || fraction>1+margin)
                continue;
            if(surface.material==Material::Glass && (fraction<=margin || fraction>=1-margin)) {
                const Vec2 corner=fraction<=margin ? surface.a : surface.b;
                if(!crossesGlassCorner(scene,surface.objectId,corner,ray.direction)) continue;
            }
            nearest=distance; hit=static_cast<int>(i);
        }
        // 无命中时 hit 保留 -1，记录到距离上限后返回。命中墙面时终点恰好位于墙上。
        Vec2 end=ray.origin+ray.direction*nearest;
        // 路径先保存本段，再处理出射。即使这次撞墙，碰墙前的线段也要绘制，并参与接收器检测。
        result.segments.push_back({ray.origin,end,hit});
        remaining-=nearest;
        if(hit<0) return result;
        const auto& surface=scene.surfaces[hit];
        // 墙只吸收传播路径。传播预算耗尽时也停止，此时仍保留当前已经记录的段。
        if(surface.material==Material::Wall || remaining<=epsilon) return result;
        Vec2 edge=surface.b-surface.a;
        // 将边向量旋转 90 度得到候选法线，再调转法线使其朝向入射侧。
        Vec2 normal=normalized({-edge.y,edge.x});
        if(dot(normal,ray.direction)>0) normal=normal*(-1);
        Vec2 next;
        if(surface.material==Material::Mirror) next=reflect(ray.direction,normal);
        else {
            // 当前介质编号与玻璃边所属编号相等，表示光线正离开这块玻璃，目标介质为空气。
            bool leaving=mediumId==surface.objectId;
            double targetIndex=leaving?1.0:surface.index;
            // 只有成功透射才切换介质。全反射保留入射介质，继续沿镜面反射方向追踪。
            if(refract(ray.direction,normal,mediumIndex,targetIndex,next)) {
                mediumId=leaving?-1:surface.objectId;
                mediumIndex=targetIndex;
            } else next=reflect(ray.direction,normal);
        }
        // 沿出射方向略微移动起点，防止浮点误差让新射线再次撞到刚离开的边。
        // 这一偏移也从剩余距离中扣除，保持传播预算一致。
        ray.origin=end+next*(epsilon*10);
        ray.direction=next;
        remaining-=epsilon*10;
        if(remaining<=epsilon) return result;
    }
    // 只有循环耗完段数预算才标记达到上限，正常撞墙或耗完距离会提前返回。
    result.reachedLimit=true;
    return result;
}

// 用三个代表波长近似白光。每个波长具有独立的介质状态、能量和待追踪支路。
std::vector<SpectralSegment> traceSpectrum(const Scene& scene, Ray ray) {
    // 每条支路携带自己的起点、方向、当前介质编号与折射率、能量、剩余距离及深度。
    struct Branch { Ray ray; int medium; double index, energy, distance; int depth; };
    std::vector<SpectralSegment> output;
    for(double wavelength : {650.0, 550.0, 450.0}) {
        // 每个波长从空气、单位能量和同一束入射射线开始。能量是在各自波长内归一化的比例。
        std::vector<Branch> pending{{ray,-1,1.0,1.0,5000.0,0}};
        int processed=0;
        // 使用 vector 末尾作为栈顶。处理次数上限包含被阈值跳过的项，避免反复分光放大工作量。
        while(!pending.empty() && processed++<2048) {
            Branch current=pending.back();
            pending.pop_back();
            // 低能量、过深或耗完距离的支路停止。绘出的光谱支路和可点亮接收器的阈值由不同模块管理。
            if(current.energy<0.005 || current.depth>=32 || current.distance<=0) continue;
            current.ray.direction=normalized(current.ray.direction);
            // 只借用普通追踪的第一个线段做最近交点查询。光谱的折射率与能量由当前支路重新计算。
            // 这里的 1 限制普通追踪只返回第一段。该调用的普通介质状态不会被拿来决定光谱分支的后续方向。
            auto path=trace(scene,current.ray,1,current.distance);
            const auto segment=path.segments.front();
            output.push_back({segment,wavelength,current.energy});
            if(segment.surfaceId<0) continue;
            const auto& surface=scene.surfaces[segment.surfaceId];
            if(surface.material==Material::Wall) continue;
            Vec2 edge=surface.b-surface.a;
            Vec2 normal=normalized({-edge.y,edge.x});
            if(dot(normal,current.ray.direction)>0) normal=normal*(-1);
            double remaining=current.distance-std::hypot(segment.b.x-segment.a.x,segment.b.y-segment.a.y);
            // 创建子支路并扣除起点偏移。新段深度比父段更深一级。
            auto add=[&](Vec2 direction,int medium,double index,double energy) {
                pending.push_back({{segment.b+direction*1e-6,direction},medium,index,
                                   energy,remaining-1e-6,current.depth+1});
            };
            Vec2 reflection=reflect(current.ray.direction,normal);
            // 理想镜面只改变方向，当前介质与能量沿反射支路保留。
            if(surface.material==Material::Mirror) {
                add(reflection,current.medium,current.index,current.energy);
                continue;
            }
            bool leaving=current.medium==surface.objectId;
            // Cauchy model: index is the reference index at 550 nm.
            // 柯西修正以 0.55 微米为基准，550 纳米时修正量为零。短波长会得到较高折射率。
            // 纳米转微米后再代入 1/λ²。波长等于 0.55 μm 时，两项相减为零，使用关卡原折射率。
            double micrometers=wavelength/1000;
            double target=leaving?1.0:surface.index+
                0.012*(1/(micrometers*micrometers)-1/(0.55*0.55));
            Vec2 transmission;
            // 无透射解时保留整条支路能量，并沿反射方向继续。
            if(!refract(current.ray.direction,normal,current.index,target,transmission)) {
                add(reflection,current.medium,current.index,current.energy);
                continue;
            }
            // 用入射角和透射角的余弦计算 s、p 偏振的振幅反射系数。
            // 法线已朝向入射侧，入射与折射方向对该法线的点积取负得到余弦。rs、rp 是振幅系数，平方才是能量比例。
            double ci=-dot(current.ray.direction,normal);
            double ct=-dot(transmission,normal);
            double rs=(current.index*ci-target*ct)/(current.index*ci+target*ct);
            double rp=(target*ci-current.index*ct)/(target*ci+current.index*ct);
            // 平方后得到能量反射率，再取两种偏振的均值。反射与透射分配 E*R 和 E*(1-R)。
            double fraction=std::max(0.0,std::min(1.0,(rs*rs+rp*rp)*0.5));
            add(reflection,current.medium,current.index,current.energy*fraction);
            // 发生分光时，只有透射子支路进入目标介质，反射子支路仍带着父支路的介质编号。
            add(transmission,leaving?-1:surface.objectId,target,current.energy*(1-fraction));
        }
    }
    return output;
}
// 对每段求接收器圆心到有限线段的最近距离。任一段进入圆形区域即可返回 true。
bool illuminated(const TraceResult& path,const Receiver& receiver) {
    if(receiver.radius<0) throw std::invalid_argument("Invalid receiver radius");
    // 使用闭圆盘：相切算命中。仅补偿连续旋转、投影造成的浮点舍入，不使用屏幕线宽扩大目标。
    const double radius=receiver.radius+contactTolerance;
    for(const auto& segment:path.segments) {
        Vec2 edge=segment.b-segment.a;
        // 投影比例按长度平方归一化，并钳制在两个端点之间。零长段退化为端点检测。
        double squaredLength=dot(edge,edge);
        double fraction=squaredLength>0?dot(receiver.center-segment.a,edge)/squaredLength:0;
        fraction=std::max(0.0,std::min(1.0,fraction));
        // 用距离平方和半径平方比较，边界相切也算命中。
        Vec2 difference=receiver.center-(segment.a+edge*fraction);
        // 接收器可能与线段内部相交，也可能刚好碰到一个端点。这里用闭区间比较，两种情况都能判定。
        if(dot(difference,difference)<=radius*radius) return true;
    }
    return false;
}
}
