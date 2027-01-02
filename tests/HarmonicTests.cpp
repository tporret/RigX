#include "../source/dsp/halo/HarmonicTremolo.h"
#include <algorithm>
#include <complex>
#include <fstream>
#include <iostream>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

using Model=rigx::halo::HarmonicTremolo;
using Complex=std::complex<double>;
constexpr double pi=std::numbers::pi;

int main(int argc,char** argv) {
    if(argc!=2) return 1;
    for(int sr:{44100,48000,88200,96000,192000}) {
        double worst=0;
        for(double cross:{150.,650.,1500.}) {
            double warp=std::tan(pi*cross/sr);
            Model::Coefficients coeff(warp);
            Model model;
            std::vector<Model::Bands> impulse;
            const int count=int(std::ceil(20*Model::slow*sr*Model::matchHz/cross));
            for(int i=0;i<count;++i) {
                float x=i==0?1.f:0.f;
                auto bands=model.tick(x,coeff);
                if(bands.mix(x,1,0)!=x) return 2;
                impulse.push_back(bands);
            }
            std::ifstream in(argv[1]);
            std::string line;
            std::getline(in,line);
            for(int i=0;i<161;++i) {
                if(!std::getline(in,line)) return 3;
                std::replace(line.begin(),line.end(),',',' ');
                std::istringstream row(line);
                double hz,br,bi,tr,ti,srReal,si,dr,di;
                if(!(row>>hz>>br>>bi>>tr>>ti>>srReal>>si>>dr>>di)) return 4;
                // Compare at the exact bilinear image of each analog probe.
                Complex z=std::polar(1.,-2*std::atan(warp*hz/Model::matchHz));
                Complex power=1.,lo=0.,hi=0.;
                for(auto b:impulse) {
                    lo+=power*double(b.bass);
                    hi+=power*double(b.high);
                    power*=z;
                }
                for(auto err:{lo-Complex(br,bi),hi-Complex(tr,ti),
                              lo+hi-Complex(srReal,si),lo-hi-Complex(dr,di)}) {
                    if(!std::isfinite(std::abs(err))) return 5;
                    worst=std::max(worst,std::abs(err));
                }
            }
            // Exercise actual output at both extremes and the balanced point.
            for(double ratio:{.16,1.,6.}) {
                Complex low=0.,mid=0.,high=0.,power=1.;
                Complex z=std::polar(1.,-2*std::atan(warp*ratio));
                for(int j=0;j<count;++j) {
                    const auto& b=impulse[j];
                    const float x=j==0?1.f:0.f;
                    low+=power*double(b.mix(x,-1,1));
                    mid+=power*double(b.mix(x,0,1));
                    high+=power*double(b.mix(x,1,1));
                    power*=z;
                }
                if(std::abs(mid)<.38 || std::abs(mid)>.51) return 6;
                if(ratio==1 && std::abs(std::abs(low)-std::abs(high))>.0001) return 7;
                if(ratio<1 && std::abs(low)<4*std::abs(high)) return 8;
                if(ratio>1 && std::abs(high)<4*std::abs(low)) return 9;
            }
        }
        std::cout<<sr<<" worst complex error "<<worst<<'\n';
        if(worst>1e-5) return 10;
    }
}
