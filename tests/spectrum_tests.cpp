#include "optics.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
void require(bool condition,const char* message) {
    if(!condition) throw std::runtime_error(message);
    std::cout<<"PASS "<<message<<"\n";
}
int main() {
    optics::Scene scene{{{{100,-1000},{100,1000},optics::Material::Glass,1,1.52},
                         {{200,-1000},{200,1000},optics::Material::Glass,1,1.52}}};
    auto beams=optics::traceSpectrum(scene,{{0,0},{1,0.5}});
    require(beams.size()>9,"reflected and transmitted branches");
    double red=0,blue=0;
    for(const auto& beam:beams) {
        require(std::isfinite(beam.energy)&&beam.energy>0&&beam.energy<=1,"finite energy");
        if(beam.geometry.a.x>100 && beam.geometry.a.x<101 &&
           beam.geometry.b.x>199) {
            double slope=(beam.geometry.b.y-beam.geometry.a.y)/
                         (beam.geometry.b.x-beam.geometry.a.x);
            if(beam.wavelength==650) red=slope;
            if(beam.wavelength==450) blue=slope;
        }
    }
    require(red>blue&&blue>0,"blue bends more than red");
    auto normal=optics::traceSpectrum(scene,{{0,0},{1,0}});
    double reflected=0,transmitted=0;
    for(const auto& beam:normal) {
        if(beam.wavelength!=550) continue;
        if(beam.geometry.a.x>99 && beam.geometry.a.x<101) {
            if(beam.geometry.b.x<0) reflected=beam.energy;
            if(beam.geometry.b.x>199 && transmitted==0) transmitted=beam.energy;
        }
    }
    require(std::abs(reflected+transmitted-1)<1e-8,"first interface conserves energy");
    require(beams.size()<6144,"branch count bounded");
}


