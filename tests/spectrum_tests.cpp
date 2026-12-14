// 光谱追踪的数值回归测试，覆盖分光支路、各波长的方向、能量分配和工作量上限。
#include "optics.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
    std::cout<<"PASS "<<message<<"\n";
}
int main() {
    // 两条平行边使用相同物体编号，表示同一块玻璃的入射面与出射面。
    optics::Scene scene{{{{100,-1000},{100,1000},optics::Material::Glass,1,1.52},
                         {{200,-1000},{200,1000},optics::Material::Glass,1,1.52}}};
    // 斜入射便于比较各波长在玻璃中的传播斜率，且同时产生反射和透射支路。
    auto beams=optics::traceSpectrum(scene,{{0,0},{1,0.5}});
    require(beams.size()>9,"reflected and transmitted branches");
    double red=0,blue=0;
    for(const auto& beam:beams) {
        require(std::isfinite(beam.energy)&&beam.energy>0&&beam.energy<=1,"finite energy");
        // 用起止横坐标筛出刚进入玻璃后、到达另一界面的线段。
        if(beam.geometry.a.x>100 && beam.geometry.a.x<101 &&
           beam.geometry.b.x>199) {
            double slope=(beam.geometry.b.y-beam.geometry.a.y)/
                         (beam.geometry.b.x-beam.geometry.a.x);
            if(beam.wavelength==650) red=slope;
            if(beam.wavelength==450) blue=slope;
        }
    }
    // 以玻璃内斜率比较蓝光和红光，蓝光在此构型中更靠近界面法线。
    require(red>blue&&blue>0,"blue bends more than red");
    // 改用法向入射，挑出 550 nm 在首界面的反射与透射支路检查能量和。
    auto normal=optics::traceSpectrum(scene,{{0,0},{1,0}});
    double reflected=0,transmitted=0;
    for(const auto& beam:normal) {
        if(beam.wavelength!=550) continue;
        if(beam.geometry.a.x>99 && beam.geometry.a.x<101) {
            // 首界面反射支路向左返回，首界面透射支路向右到达后界面。用端点方向筛出它们以检验能量和。
            if(beam.geometry.b.x<0) reflected=beam.energy;
            if(beam.geometry.b.x>199 && transmitted==0) transmitted=beam.energy;
        }
    }
    require(std::abs(reflected+transmitted-1)<1e-8,"first interface conserves energy");
    // 结合三个波长各自的处理上限，检验分支膨胀受控。
    require(beams.size()<6144,"branch count bounded");
}


