#include "../source/dsp/Halo.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

using Model=rigx::halo::OpticalTremolo;
#define CHECK(x) do {if(!(x)){std::fprintf(stderr,"line %d: %s\n",__LINE__,#x);std::exit(1);}} while(false)

static void compare(const char* path,int sr) {
    Model m;
    m.prepare(sr);
    std::ifstream file(path);
    std::string line;
    std::getline(file,line);
    constexpr double depths[]={.25,.5,.65,1};
    double worstR=0,worstGain=0,worstState=0;
    int sample=0;
    double r=Model::dark, lastR=r, lastState=0;
    for(int ms=0;ms<=400;++ms) {
        CHECK(std::getline(file,line));
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream row(line);
        int time;
        double light,state,expected;
        CHECK(row>>time>>light>>state>>expected);
        CHECK(time==ms && expected>0);
        while(1000*sample<ms*sr) {
            const double t=(sample+.5)/sr;
            lastR=r;
            lastState=m.cell.state;
            r=m.resistance(t<.05 ? 0 : t<.1 ? .32 : t<.2 ? 1. : t<.25 ? .32 : 0.);
            ++sample;
        }
        const double f=1.+ms*sr/1000.-sample;
        const double ohms=std::lerp(lastR,r,f);
        worstR=std::max(worstR,std::abs(ohms/expected-1));
        worstState=std::max(worstState,std::abs(std::lerp(lastState,m.cell.state,f)-state));
        if(ms==80) CHECK(!m.lit && light<1.e-6);
        if(ms==220) CHECK(m.lit && light>.26);
        if(ms==300) CHECK(!m.lit && light<1.e-6);
        for(double depth:depths) {
            double gain;
            CHECK(row>>gain);
            worstGain=std::max(worstGain,std::abs(Model::gain(depth,ohms)-gain));
        }
    }
    std::printf("%d Hz max errors: exposure %.7g relative R %.7g gain %.7g\n",sr,worstState,worstR,worstGain);
    CHECK(worstState<.001 && worstR<.005 && worstGain<.001);
}

static void exercise(int sr) {
    for(double r:{Model::dark,100000.,15000.,Model::bright}) {
        double previous=1;
        for(int i=0;i<=1000;++i) {
            const double g=Model::gain(i*.001,r);
            CHECK(g>0 && g<=previous+1.e-12);
            previous=g;
        }
    }
    for(int wave=0;wave<5;++wave) for(float rate:{.1f,15.f}) {
        rigx::Halo h;
        h.prepare(sr,127);
        rigx::Halo::Params p;
        p.wave=float(wave); p.rate=rate; p.depth=100;
        std::array<float,127> l,r;
        float prior=.5f;
        for(int b=0;b<sr/127;++b) {
            l.fill(.5f);r.fill(-.25f);
            if(b>sr/254) { p.target=2; p.expression=b%2 ? 100.f : 0.f; }
            h.process(l,r,p);
            for(size_t i=0;i<l.size();++i) {
                CHECK(l[i]>0 && l[i]<=.5f && l[i]==-2*r[i]);
                CHECK(std::abs(prior-l[i])<.025f);
                prior=l[i];
            }
        }
        h.reset();p.target=0;p.depth=0;
        l.fill(.5f);r.fill(0);
        h.process(l,r,p);
        for(auto x:l) CHECK(x==.5f);
    }
}
int main(int argc,char** argv) {
    CHECK(argc==2);
    for(int sr:{44100,48000,88200,96000,192000}) {
        compare(argv[1],sr);
        exercise(sr);
    }
}
