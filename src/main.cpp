#include "optics.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
using namespace optics;
int main() {
    Scene scene;
    scene.surfaces={{{20,20},{980,20},Material::Wall,0},
        {{980,20},{980,580},Material::Wall,0},
        {{980,580},{20,580},Material::Wall,0},
        {{20,580},{20,20},Material::Wall,0},
        {{400,200},{600,400},Material::Mirror,1}};
    auto path=trace(scene,{{100,300},{1,0}});
    Receiver receiver{{500,500},15};
    std::ofstream image("reflection_demo.svg");
    image<<"<svg xmlns='http://www.w3.org/2000/svg' width='1000' height='600'><rect width='1000' height='600' fill='#101b2b'/>";
    for(const auto& s:scene.surfaces)
        image<<"<line x1='"<<s.a.x<<"' y1='"<<s.a.y<<"' x2='"<<s.b.x<<"' y2='"<<s.b.y<<"' stroke='"<<(s.material==Material::Mirror?"#80dfff":"#718096")<<"' stroke-width='6'/>";
    for(const auto& s:path.segments)
        image<<"<line x1='"<<s.a.x<<"' y1='"<<s.a.y<<"' x2='"<<s.b.x<<"' y2='"<<s.b.y<<"' stroke='#ffe36a' stroke-width='3'/>";
    image<<"<circle cx='500' cy='500' r='15' fill='"<<(illuminated(path,receiver)?"#55ee99":"#ee5555")<<"'/></svg>";
    std::cout<<"segments="<<path.segments.size()<<" receiver="<<illuminated(path,receiver)<<" output=reflection_demo.svg\n";
}
