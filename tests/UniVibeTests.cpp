#include "../source/dsp/Halo.h"
#include <array>
#include <chrono>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

using V=rigx::halo::UniVibeCore;
using Z=std::complex<double>;
using Row=std::array<double,4>;
constexpr double tau=2*V::pi;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}} while(false)

// Recover the z transfer from two actual impulse samples and the one-pole recurrence.
Z stageResponse(int i,double ohms,double fs,double hz) {
    auto stage=V::stages[i];
    double g=stage.coefficient(ohms,fs);
    V::Bridge b;
    const double first=b.tick(1,g,stage), second=b.tick(0,g,stage);
    const Z delay=std::polar(1.,-tau*hz/fs);
    CHECK(std::abs(1-2*g)<1);
    return first+second*delay/(1.-(1-2*g)*delay);
}
void reference(const char* path,int sr) {
    const Row r[]={{12700,6860,7690,6220},{405000,233000,290000,240000},
                   {2790000,2590000,3320000,4160000},{48000,92000,135000,67000}};
    std::string names[]={"bright","mean","dark","hold"};
    std::ifstream csv(path);
    std::string line;
    std::getline(csv,line);
    double gain=0, phase=0;
    int points=0;
    while(std::getline(csv,line)) {
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream fields(line);
        std::string node;
        double f,re,im;
        CHECK(fields>>f>>node>>re>>im);
        if(f<40 || f>16000) continue;
        for(int k=0;k<4;++k) {
            Z h=1;
            for(int i=0;i<4;++i) {
                h*=stageResponse(i,r[k][i],sr*V::steps(sr),f);
                if(node!=names[k]+std::to_string(i+1)) continue;
                const Z ratio=h/Z(re,im);
                gain=std::max(gain,std::abs(20*std::log10(std::abs(ratio))));
                phase=std::max(phase,std::abs(std::arg(ratio)*360/tau));
                ++points;
            }
        }
    }
    std::printf("%d Hz, %d bridge points, max %.5f dB %.4f degrees\n",sr,points,gain,phase);
    CHECK(points==1664 && gain<.5 && phase<5);
}

void motion(int sr) {
    rigx::Halo h;
    h.prepare(sr,64);
    rigx::Halo::Params p;
    p.mode=3; p.depth=100; p.rate=15;
    std::array<float,64> l{},r{};
    float last=0, maxStep=0;
    for(int block=0;block<sr/64;++block) {
        p.vibe=float((block/19)%2);
        p.wave=float((block/97)%5);
        for(int j=0;j<64;++j) l[j]=float(.2*std::sin(tau*220*(block*64+j)/sr));
        h.process(l,r,p);
        for(int j=0;j<64;++j) {
            CHECK(std::isfinite(l[j]) && r[j]==0);
            maxStep=std::max(maxStep,std::abs(l[j]-last));
            last=l[j];
        }
    }
    CHECK(maxStep<.035f);
    h.reset(); p.depth=0; p.vibe=1;
    for(int block=0;block<sr*2/64;++block) {
        l.fill(.5f);
        h.process(l,r,p);
    }
    CHECK(std::abs(l.back())<3.2e-5f);
    h.reset(); p.mix=0;
    l.fill(-.37f);
    h.process(l,r,p);
    CHECK(l.back()==-.37f && h.getLatencySamples()==0);
}

// Exercise a high note whose second and third harmonics both fold at 48 kHz.
void folded() {
    constexpr int sr=48000, hz=13000;
    V core;
    core.prepare(sr);
    core.tune(0,0);
    auto resistance=core.opticsBank.tick(.54);
    V::Bridge one[4]{};
    Z base[2]{}, high[2]{};
    for(int n=0;n<2*sr;++n) {
        const float x=float(.7*std::sin(tau*hz*n/sr));
        double plain=x;
        for(int j=0;j<4;++j)
            plain=one[j].tick(V::saturate(plain),V::stages[j].coefficient(resistance[j],sr),V::stages[j]);
        const float y=core.tick(0,x);
        if(n>=sr) for(int j=0;j<2;++j) {
            Z w=std::polar(2./sr,-tau*(j+2)*hz*n/sr);
            base[j]+=plain*w;
            high[j]+=double(y)*w;
        }
    }
    for(int j=0;j<2;++j)
        std::printf("fold %d native %.2f dBFS, four-step %.2f dBFS\n",j+2,
                     20*std::log10(std::abs(base[j])),20*std::log10(std::abs(high[j])));
    CHECK(std::norm(high[0])+std::norm(high[1])<std::norm(base[0])+std::norm(base[1]));
}
int main(int argc,char** argv) {
    CHECK(argc==2);
    for(int sr:{44100,48000,88200,96000,192000}) {
        reference(argv[1],sr);
        motion(sr);
    }
    folded();
}
