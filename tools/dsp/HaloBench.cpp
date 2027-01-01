#include "../../source/dsp/Halo.h"
#include <array>
#include <complex>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
using Complex=std::complex<double>;
constexpr double tau=rigx::halo::tau;
constexpr double amplitude=.25;
struct Result {
    Complex carrier{};
    double energy=0, peak=0, dc=0, sumError=0, powerError=0;
};
struct Case { const char* name; int mode; int vibe=0, pan=0; };
constexpr Case cases[]={{"optical",0},{"bias",1},{"harmonic",2},{"chorus",3},
    {"vibrato",3,1},{"mono_safe",4},{"power",4,0,1}};

Result measure(int sr,int block,Case spec,int hz,float depth) {
    rigx::Halo effect;
    effect.prepare(sr,block);
    rigx::Halo::Params p;
    p.mode=float(spec.mode); p.vibe=float(spec.vibe); p.pan=float(spec.pan);
    p.depth=depth; p.cross=650; p.mix=100; p.rate=4;
    std::array<float,2048> l{},r{},input{};
    Result m;
    // Two complete LFO periods for settling and four for coherent demodulation.
    const int settle=sr/2, end=settle+sr;
    for(int start=0;start<end;start+=block) {
        int n=std::min(block,end-start);
        for(int j=0;j<n;++j)
            l[j]=r[j]=input[j]=float(amplitude*std::cos(tau*hz*(start+j)/sr));
        effect.process({l.data(),size_t(n)},{r.data(),size_t(n)},p);
        for(int j=0;j<n;++j) {
            const double x=input[j], a=l[j], b=r[j];
            if(!std::isfinite(a)||!std::isfinite(b)) throw std::runtime_error("nonfinite output");
            if(start+j<settle) continue;
            m.carrier+=std::polar(1.,-tau*hz*(start+j)/sr)*a;
            m.energy+=a*a;
            m.peak=std::max(m.peak,std::abs(a));
            m.dc+=a;
            m.sumError=std::max(m.sumError,std::abs((a+b)*.5-x));
            m.powerError=std::max(m.powerError,std::abs(a*a+b*b-x*x));
        }
    }
    m.carrier*=2/(amplitude*sr);
    m.energy=std::sqrt(m.energy/sr);
    m.dc/=sr;
    return m;
}
double db(double x) { return 20*std::log10(std::max(1.e-12,x)); }
}
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    std::ofstream out;
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.open(argv[1]);
    out<<"sample_rate,block,voice,depth_pct,input_hz,left_carrier_db,left_phase_deg,left_rms_dbfs,left_peak_dbfs,left_dc,mono_max_error,power_max_error\n"
       <<std::setprecision(10);
    for(int sr:{44100,48000,88200,96000,192000}) {
        auto run=[&](Case spec,int hz,float depth,int block) {
            auto m=measure(sr,block,spec,hz,depth);
            out<<sr<<','<<block<<','<<spec.name<<','<<depth<<','<<hz<<','
               <<db(std::abs(m.carrier))<<','<<std::arg(m.carrier)*360/tau<<','
               <<db(m.energy)<<','<<db(m.peak)<<','<<m.dc<<',';
            if(spec.mode==4 && !spec.pan) {
                out<<m.sumError;
                if(m.sumError>1.e-6) throw std::runtime_error("mono gain");
            }
            out<<',';
            if(spec.mode==4 && spec.pan) {
                out<<m.powerError;
                if(m.powerError>1.e-6) throw std::runtime_error("power law");
            }
            out<<'\n';
            return m;
        };
        for(auto spec:cases) {
            auto ref=run(spec,1000,65,256);
            for(int block:{16,64,127,512,1024,2048}) {
                auto m=run(spec,1000,65,block);
                if(std::abs(m.carrier-ref.carrier)>1.e-6 || std::abs(m.energy-ref.energy)>1.e-6)
                    throw std::runtime_error("buffer-dependent carrier or RMS");
            }
        }
        for(int hz:{40,80,160,320,650,1000,2000,4000,8000,12000,16000})
            for(int i:{3,4}) run(cases[i],hz,0,256);
    }
    out.close();
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
