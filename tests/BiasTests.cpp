#include "../source/dsp/halo/BiasTremolo.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <numbers>

int main(int argc,char** argv) {
    if(argc!=2) return 1;
    using rigx::halo::BiasTremolo;
    constexpr double gain=.0072/(1./2000+2./65000);
    for(int sr:{44100,48000,88200,96000,192000}) {
        BiasTremolo model;
        model.prepare(sr);
        if(model.process(.123f,0)!=.123f) return 2;
        model.tick(0,1); // Set full depth at the zero-signal operating point.
        std::ifstream in(argv[1]);
        std::string line;
        std::getline(in,line);
        double error=0, gridError=0;
        int sample=0;
        for(int ms=0;ms<=500;++ms) {
            if(!std::getline(in,line)) return 3;
            std::replace(line.begin(),line.end(),',',' ');
            std::istringstream row(line);
            double t,a,b,idle,volts;
            if(!(row>>t>>a>>b>>idle)||t!=ms||std::abs(a-b)>1e-7) return 4;
            const double target=ms*.001*sr;
            while(sample<std::lround(target)) {
                model.tick(float(std::sin(8*std::numbers::pi*(sample+.5)/sr)),1);
                ++sample;
            }
            gridError=std::max(gridError,std::abs(model.grid*model.U-26-a));
            if(std::abs(.035*std::pow(model.head,1.5)-idle)>5e-5) return 5;
            for(double drive:{.125,3.,9.}) {
                if(!(row>>volts)) return 6;
                float x=float(drive/6);
                float y=model.process(x,1);
                if(!std::isfinite(y)||y<0||y>x||model.process(-x,1)!=-y) return 7;
                error=std::max(error,std::abs(y/x*std::sqrt(2.)-volts/(drive*gain)));
            }
        }
        std::cout<<sr<<" grid V error "<<gridError<<" gain error "<<error<<'\n';
        if(gridError>.005 || error>.001) return 8;
        for(int i=0;i<sr;++i) {
            float d=float(i%997)/996;
            model.tick(i<sr/2?-1.f:1.f,d);
            for(float x:{0.f,1e-8f,.3f,1.f,8.f}) {
                float y=model.process(x,d);
                if(!std::isfinite(y)||y<0||y>x) return 9;
            }
        }
    }
}
