#include "../source/dsp/PowerAmp.h"
#include "AllocationProbe.h"
#include <complex>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace rigx {
struct PowerAmpProbe {
    static float load(PowerAmp& amp,float x) {return amp.applyLoad(amp.channels[0],x);}
    static float internalPeak(const PowerAmp& amp) {
        float v=0;
        for(float x:amp.channels[0].out) v=std::max(v,std::abs(x));
        for(float x:amp.channels[0].valveOut) v=std::max(v,std::abs(x));
        return v;
    }
    static double alternating(const PowerAmp& amp) {
        double sum=0;
        const auto& s=amp.channels[0];
        const auto* samples=s.loadedOnly?s.valveOut:s.out;
        int n=s.loadedOnly?256:128;
        for(int i=0;i<n;++i) sum+=(i%2?-1.:1.)*samples[i];
        return std::abs(sum)/n;
    }
    static float plate(const PowerAmp& amp) {
        const auto& s=amp.channels[0];
        return s.loadedOnly?s.valve.drop/382.56f:s.plate;
    }
    static float screen(const PowerAmp& amp) {
        const auto& s=amp.channels[0];
        return s.loadedOnly?s.valve.screenDrop/381.12f:s.screen;
    }
};
}
namespace {
using Amp=rigx::PowerAmp;
using Probe=rigx::PowerAmpProbe;
using P=Amp::Params;
using Audio=std::vector<float>;
using View=std::span<const float>;
using C=std::complex<double>;
constexpr double tau=2*std::numbers::pi;
void require(bool ok,const char* msg) {if(!ok) throw std::runtime_error(msg);}
double db(double x) {return 20*std::log10(std::max(1e-9,x));}
double peak(View x) {
    double value=0;
    for(double v:x) value=std::max(value,std::abs(v));
    return value;
}
C project(View x,int rate,int hz) {
    C sum{};
    for(size_t i=0;i<x.size();++i) sum+=double(x[i])*std::polar(1.,-tau*hz*i/rate);
    return sum;
}
double amplitude(View x,int rate,int hz) {return 2*std::abs(project(x,rate,hz))/x.size();}
struct Test {
    std::ostream& out;
    int rate;
    Amp amp;
    P p;
    void emit(const char* kind,int hz,int ms,const char* metric,double value) {
        require(std::isfinite(value),"Nonfinite metric");
        out<<kind<<','<<rate<<','<<p.tube<<','<<p.wiring<<','<<p.split<<','<<p.load<<','<<p.drive
           <<','<<p.bias<<','<<p.sag<<','<<p.nfb<<','<<p.presence<<','<<p.depth<<','<<hz<<','
           <<ms<<','<<metric<<','<<value<<'\n';
    }
    void render(Audio& x) {
        Audio r(x.size());
        checking=true;
        for(size_t i=0;i<x.size();i+=64) {
            size_t n=std::min(x.size()-i,size_t(64));
            amp.process(std::span(x).subspan(i,n),std::span(r).subspan(i,n),p);
        }
        checking=false;
        require(!allocations,"Audio allocation");
        for(size_t i=0;i<x.size();++i)
            require(std::isfinite(x[i]) && std::abs(x[i])<10 && r[i]==0,"Unstable or coupled channels");
    }
    void loadSweep() {
        // Drive only the actual 4x load section. No tube, feedback, or rate-conversion filters.
        amp.prepare(rate,64);
        Audio ir(4*rate/10);
        for(size_t i=0;i<ir.size();++i) ir[i]=Probe::load(amp,i==0?1.f:0.f);
        double maxDb=0,maxPhase=0;
        for(int hz:{40,60,82,92,110,150,250,500,1000,2000,3200,4200,6000,8000,12000,16000,20000}) {
            C s(0,tau*hz);
            double R=8*.25/.6,L=2/(tau*92),cap=1/(2*tau*92),Rc=8*.22,Lc=Rc/(tau*4200);
            C z=8.+1./(1./R+1./(s*L)+s*cap)+1./(1./Rc+1./(s*Lc));
            C actual=8.*project(ir,4*rate,hz);
            double mag=db(std::abs(actual/z)),phase=std::arg(actual/z)*360/tau;
            emit("load",hz,0,"reference_ohms",std::abs(z));
            emit("load",hz,0,"dsp_ohms",std::abs(actual));
            emit("load",hz,0,"error_db",mag);
            emit("load",hz,0,"error_deg",phase);
            maxDb=std::max(maxDb,std::abs(mag));maxPhase=std::max(maxPhase,std::abs(phase));
        }
        std::cout<<rate<<" load maxima "<<maxDb<<" dB "<<maxPhase<<" deg"<<std::endl;
        require(maxDb<.01 && maxPhase<.12,"Load deviates from passive reference");
    }
    double steady(int hz,double input,const char* group) {
        amp.reset();
        Audio x(rate*3/10);
        for(size_t i=0;i<x.size();++i) x[i]=float(input*std::sin(tau*hz*i/rate));
        render(x);
        auto v=View(x).last(rate/10);
        double a=amplitude(v,rate,hz);
        require(a>1.e-7,"Missing steady response");
        emit(group,hz,0,"fundamental_dbfs",db(a));
        emit(group,hz,0,"gain_db",db(a/input));
        if(hz==1000) {
            double h2=amplitude(v,rate,2*hz),h3=amplitude(v,rate,3*hz);
            emit(group,hz,0,"h2_dbc",db(h2/a));
            emit(group,hz,0,"h3_dbc",db(h3/a));
            double sum=0;
            for(int h=2;h<=10;++h) sum+=std::norm(project(v,rate,hz*h));
            emit(group,hz,0,"thd_db",db(2*std::sqrt(sum)/v.size()/a));
        }
        return db(a/input);
    }
    void burst() {
        amp.reset();
        const int w=rate/100;
        Audio x(90*w);
        for(int i=0;i<int(x.size());++i)
            x[i]=float((i<20*w||i>=40*w?.025:.65)*std::sin(tau*1000*i/rate));
        render(x);
        auto level=[&](int i){return db(amplitude(View(x).subspan(i*w+16,w),rate,1000));};
        double ref=level(18);
        for(int i:{20,21,24,29,39,40,41,42,45,50,60,70,80,88})
            emit("burst",1000,(i-40)*10,i<40?"loud_dbfs":"recovery_db",i<40?level(i):level(i)-ref);
        require(std::abs(level(88)-ref)<.3,"Probe level did not recover");
    }
    void attack() {
        amp.reset();
        Audio idle(rate/5);
        render(idle);
        emit("idle",0,200,"plate_state",Probe::plate(amp));
        emit("idle",0,200,"screen_state",Probe::screen(amp));
        Audio x(rate*7/10);
        for(int n=0;n<rate/10;++n) {
            double t=double(n)/rate,w=tau*100*t;
            x[n]=float(.55*std::exp(-24*t)*(std::sin(w)+.25*std::sin(3*w)));
        }
        render(x);
        for(int i:{0,10,30,60,90,100,150,300,600})
            emit("pluck",100,i,"peak_dbfs",db(peak(View(x).subspan(i*rate/1000+16,rate/100))));
        require(peak(View(x).last(rate/20))<.0001,"Tail did not decay");
    }
    void overload() {
        // Drive hard at both polarities, then release into complete silence.
        amp.reset();
        Audio x(rate*3/2);
        for(int i=0;i<rate/10;++i) x[i]=(i/37)%2 ? 2.f : -2.f;
        render(x);
        emit("overload",0,1400,"internal_peak_dbfs",db(Probe::internalPeak(amp)));
        emit("overload",0,1400,"alternating_dbfs",db(Probe::alternating(amp)));
        for(int ms:{100,350,450,700,1350}) {
            double tail=peak(View(x).subspan((ms+100)*rate/1000,rate/20));
            emit("overload",0,ms,"tail_peak_dbfs",db(tail));
        }
        // A period-two oscillation can disappear through the decimator. Check
        // the actual internal state as well as all output after 350 ms.
        require(peak(View(x).subspan(45*rate/100))<1.e-4,"Output failed overload recovery");
        require(Probe::internalPeak(amp)<1.e-4,"Internal oscillation after overload");
    }
    void run() {
        loadSweep();
        for(int t=0;t<4;++t) {
            p={};p.tube=float(t);
            for(float drive:{-12.f,0.f,6.f,12.f,18.f,24.f,30.f}) {
                p.drive=drive;
                steady(1000,.125,"drive");
            }
            p.drive=6;
            for(float sag:{0.f,35.f,100.f}) {p.sag=sag;burst();attack();}
            if(rate!=48000) {
                if(t==0 || t==2) {
                    p={}; p.tube=float(t); p.wiring=1; p.drive=30; p.nfb=100;
                    p.bias=100; p.depth=p.presence=0;
                    for(float sag:{0.f,100.f}) {p.sag=sag;overload();}
                }
                continue;
            }
            for(int mode=0;mode<8;++mode) {
                p={}; p.tube=float(t);p.wiring=float(mode&1);p.split=float(mode>>1&1);p.load=float(mode>>2);
                for(float bias:{0.f,50.f,100.f}) {
                    p.bias=bias;
                    steady(1000,.05,"bias");
                    steady(1000,.001,"small_signal");
                }
                p.drive=30; p.sag=p.nfb=100; p.depth=p.presence=0;
                for(float bias:{0.f,100.f}) for(float sag:{0.f,100.f}) {
                    p.bias=bias; p.sag=sag; overload();
                }
            }
        }
        for(int hz:{90,1000,6000}) for(int load:{0,1}) for(int nfb:{0,45,100}) {
            double initial=0;
            for(int variant:{0,1,2}) {
                p={};p.load=float(load);p.nfb=float(nfb);
                p.depth=variant==1?100.f:0.f;
                p.presence=variant==2?100.f:0.f;
                double gain=steady(hz,.025,"feedback");
                if(!variant) initial=gain;
                if(!nfb) require(gain==initial,"NFB controls leaked at zero feedback");
            }
        }
    }
};
}
int main(int argc,char** argv) try {
    require(argc==2,"Usage: RigXForgeBench report.csv");
    std::ofstream out(argv[1]);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<std::setprecision(10)<<"probe,rate,tube,wiring,split,load,drive,bias,sag,nfb,presence,depth,hz,ms,metric,value\n";
    for(int rate:{44100,48000,88200,96000,192000}) Test{out,rate}.run();
    out.close();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    return 1;
}
