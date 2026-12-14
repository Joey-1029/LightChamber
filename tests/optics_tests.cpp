// 光学核心的数值回归测试。覆盖向量反射、折射、全反射、遮挡、介质切换与上限。
#include "optics.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace optics;
// 断言失败时抛出异常，使测试进程返回失败状态并保留断言名称。
void check(bool value,const char* message) {
    if(!value) throw std::runtime_error(message);
    std::cout<<"PASS "<<message<<"\n";
}
// 方向与交点使用浮点运算，测试以绝对误差比较。
bool near(double a,double b) {return std::abs(a-b)<1e-5;}
int main() {
    // 四十五度镜面把水平入射折向正 y；随后验证垂直入射、斯涅尔关系和全反射。
    auto reflection=reflect({1,0},{-1,1});
    check(near(reflection.x,0)&&near(reflection.y,1),"45 degree mirror");
    Vec2 transmitted;
    check(refract({1,0},{-1,0},1,1.5,transmitted)&&near(transmitted.x,1),"normal refraction");
    check(refract({std::sqrt(0.75),0.5},{-1,0},1,1.5,transmitted)&&near(transmitted.y,1.0/3),"Snell law");
    check(!refract({0.5,std::sqrt(0.75)},{-1,0},1.5,1,transmitted),"total internal reflection");
    const double critical=std::asin(1.0/1.52);
    check(refract({std::cos(critical),std::sin(critical)},{-1,0},1.52,1,transmitted) &&
          near(transmitted.x,0) && near(transmitted.y,1),"critical ray is tangent to interface");
    check(!refract({std::cos(critical+1e-8),std::sin(critical+1e-8)},{-1,0},1.52,1,transmitted),
          "just above critical angle reflects");
    // 故意把远墙排在近墙前面，检验求交按物理距离选最近表面。
    Scene wall{{{{10,-10},{10,10},Material::Wall,0},{{5,-10},{5,10},Material::Wall,1}}};
    auto path=trace(wall,{{0,0},{1,0}});
    check(near(path.segments[0].b.x,5),"nearest wall");
    check(!illuminated(path,{{8,0},1}),"receiver behind wall stays dark");
    check(illuminated(path,{{3,0},0.2}),"receiver on path");
    check(illuminated(path,{{3,1},1}),"tangent at interior of segment");
    check(illuminated(path,{{5,1},1}),"tangent at wall endpoint");
    check(!illuminated(path,{{3,1.000001},1}),"near miss stays dark");
    check(!illuminated(path,{{6,1},1}),"tangent on extension behind wall stays dark");
    Scene grazingMirror{{{{1,0},{4,0},Material::Mirror,1},{{5,-1},{5,1},Material::Wall,0}}};
    auto skim=trace(grazingMirror,{{0,0},{1,0}});
    check(skim.segments.size()==1 && skim.segments.front().surfaceId==1,
          "collinear mirror does not trap a grazing ray");
    // 光线擦过左上角或沿上边掠过时都没有进入玻璃，只有真正穿过边界才折射。
    Scene box{{{{2,0},{4,0},Material::Glass,8,1.52},{{4,0},{4,2},Material::Glass,8,1.52},
               {{4,2},{2,2},Material::Glass,8,1.52},{{2,2},{2,0},Material::Glass,8,1.52}}};
    for (Ray grazing : {Ray{{0,2},{1,-1}},Ray{{0,0},{1,0}}}) {
        const auto tangent=trace(box,grazing);
        check(tangent.segments.size()==1 && tangent.segments.front().surfaceId==-1 &&
              !tangent.reachedLimit,"grazing glass does not switch medium");
        check(traceSpectrum(box,grazing).size()==3,"no spectral split at a glass tangent");
    }
    check(trace(box,{{0,-2},{1,1}}).segments.front().surfaceId>=0,
          "a ray entering through a glass corner still crosses");
    check(trace(box,{{0,0.000001},{1,0}}).segments.size()==3,
          "a ray just inside glass still refracts twice");
    // 两条平行玻璃边共享编号，验证进出介质后出射方向与入射方向平行。
    Scene glass{{{{2,-10},{2,10},Material::Glass,4,1.5},{{4,-10},{4,10},Material::Glass,4,1.5}}};
    auto through=trace(glass,{{0,0},{1,0.2}});
    auto last=through.segments.back();
    check(through.segments.size()==3 && near((last.b.y-last.a.y)/(last.b.x-last.a.x),0.2),"glass entry and exit");
    // 两面平行镜形成往返路径，检验段数上限能结束追踪。
    Scene mirrors{{{{0,-100},{0,100},Material::Mirror,1},{{10,-100},{10,100},Material::Mirror,2}}};
    check(trace(mirrors,{{5,0},{1,0}},8).reachedLimit,"reflection loop bounded");
    // 零方向无法归一化，应通过输入检查拒绝。
    bool rejected=false;
    try { trace(wall,{{0,0},{0,0}}); } catch(const std::invalid_argument&) {rejected=true;}
    check(rejected,"zero direction rejected");
}
