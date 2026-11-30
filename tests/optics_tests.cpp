#include "optics.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace optics;
void check(bool value,const char* message) {
    if(!value) throw std::runtime_error(message);
    std::cout<<"PASS "<<message<<"\n";
}
bool near(double a,double b) {return std::abs(a-b)<1e-5;}
int main() {
    auto reflection=reflect({1,0},{-1,1});
    check(near(reflection.x,0)&&near(reflection.y,1),"45 degree mirror");
    Vec2 transmitted;
    check(refract({1,0},{-1,0},1,1.5,transmitted)&&near(transmitted.x,1),"normal refraction");
    check(refract({std::sqrt(0.75),0.5},{-1,0},1,1.5,transmitted)&&near(transmitted.y,1.0/3),"Snell law");
    check(!refract({0.5,std::sqrt(0.75)},{-1,0},1.5,1,transmitted),"total internal reflection");
    Scene wall{{{{10,-10},{10,10},Material::Wall,0},{{5,-10},{5,10},Material::Wall,1}}};
    auto path=trace(wall,{{0,0},{1,0}});
    check(near(path.segments[0].b.x,5),"nearest wall");
    check(!illuminated(path,{{8,0},1}),"receiver behind wall stays dark");
    check(illuminated(path,{{3,0},0.2}),"receiver on path");
    Scene glass{{{{2,-10},{2,10},Material::Glass,4,1.5},{{4,-10},{4,10},Material::Glass,4,1.5}}};
    auto through=trace(glass,{{0,0},{1,0.2}});
    auto last=through.segments.back();
    check(through.segments.size()==3 && near((last.b.y-last.a.y)/(last.b.x-last.a.x),0.2),"glass entry and exit");
    Scene mirrors{{{{0,-100},{0,100},Material::Mirror,1},{{10,-100},{10,100},Material::Mirror,2}}};
    check(trace(mirrors,{{5,0},{1,0}},8).reachedLimit,"reflection loop bounded");
    bool rejected=false;
    try { trace(wall,{{0,0},{0,0}}); } catch(const std::invalid_argument&) {rejected=true;}
    check(rejected,"zero direction rejected");
}
