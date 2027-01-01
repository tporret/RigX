#include "../source/dsp/halo/Optics.h"
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace rigx::halo::optics;
using Trace=std::array<double,6>;

static void check(bool valid,const char* message) {
    if(!valid) throw std::runtime_error(message);
}

static Trace step(Bank& bank,double drive) {
    auto r=bank.tick(drive);
    for(unsigned i=0;i<4;++i)
        check(r[i]>=spec[i].brightOhms && r[i]<=spec[i].darkOhms,"resistance bounds");
    return {bank.lamp.heat.state,bank.memory.state,r[0],r[1],r[2],r[3]};
}

static void transient(int sr,const char* path) {
    std::ifstream file(path);
    std::string line;
    std::getline(file,line);
    Bank bank;
    bank.prepare(sr);
    Trace last=step(bank,0), now=last;
    int sample=0;
    double stateError=0, resistanceError=0;
    for(int ms=0;ms<=1000;++ms) {
        check(bool(std::getline(file,line)),"truncated reference");
        std::replace(line.begin(),line.end(),',',' ');
        std::istringstream row(line);
        int time;
        check(bool(row>>time) && time==ms,"fixture time");
        while(sample*1000<ms*sr) {
            last=now;
            double t=(sample+.5)/sr;
            now=step(bank,t>=.05 && t<.35 ? 1. : t>=.7 && t<.825 ? .65 : 0.);
            ++sample;
        }
        for(unsigned j=0;j<6;++j) {
            double expected;
            check(bool(row>>expected) && std::isfinite(expected),"fixture value");
            const double actual=std::lerp(last[j],now[j],1.+ms*sr/1000.-sample);
            if(j<2) stateError=std::max(stateError,std::abs(actual-expected));
            else resistanceError=std::max(resistanceError,std::abs(actual/expected-1));
        }
    }
    std::printf("%d Hz max state error %.7g, max resistance error %.6f%%\n",
                sr,stateError,100*resistanceError);
    check(stateError<.001 && resistanceError<.005,"transient mismatch");
    bank.reset(1);
    auto bright=step(bank,1);
    for(unsigned j=0;j<4;++j)
        check(std::abs(bright[j+2]/spec[j].brightOhms-1)<1e-10,"bright endpoint");
    bank.reset();
    check(step(bank,.079)[0]==0 && step(bank,-1)[0]==0,"threshold");
    auto on=step(bank,2);
    check(on[0]>0 && step(bank,0)[1]>on[1],"memory after switch-off");
    for(int i=0;i<16*sr;++i) bank.tick(0);
    check(bank.memory.state==0 && bank.lamp.heat.state==0,"tail");
}

static void sweep(std::ofstream& out) {
    constexpr int sr=48000;
    for(double rate:{.1,.5,1.,2.,4.,8.,12.,15.}) for(double depth:{0.,.5,1.}) {
        Bank bank;
        bank.prepare(sr);
        bank.reset(.54);
        int period=int(std::round(sr/rate));
        int settle=std::max(1,(2*sr+period-1)/period)*period;
        for(int i=-settle;i<period;++i) {
            const double drive=.54+.46*depth*std::sin(2*std::numbers::pi*i/period);
            auto v=step(bank,drive);
            if(i>=0 && i%(period/80)==0) {
                out<<rate<<','<<depth<<','<<double(i)/period<<','<<drive;
                for(auto val:v) out<<','<<val;
                out<<'\n';
            }
        }
    }
}

int main(int argc,char** argv) try {
    check(argc==3,"expected transient reference and output path");
    for(int sr:{44100,48000,88200,96000,192000}) transient(sr,argv[1]);
    std::ofstream out;
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.open(argv[2]);
    out<<"hz,depth,phase,drive,lamp,memory,ohm1,ohm2,ohm3,ohm4\n"<<std::setprecision(12);
    sweep(out);
    out.close();
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what());
    return 1;
}
