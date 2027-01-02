#include "../source/dsp/PowerAmp.h"
#include "AllocationProbe.h"
#include <chrono>
#include <complex>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace rigx {
struct PowerAmpProbe {
    static const auto& state(const PowerAmp& a) { return a.channels[0].valve; }
};
}
namespace {
using Amp=rigx::PowerAmp;
using P=Amp::Params;
using Audio=std::vector<float>;
using Clock=std::chrono::steady_clock;
constexpr double tau=2*std::numbers::pi;
void check(bool ok,const char* msg) { if(!ok) throw std::runtime_error(msg); }
double db(double x) { return 20*std::log10(std::max(1.e-9,std::abs(x))); }
double peak(const Audio& a) {
    double y=0;
    for(double v:a) y=std::max(y,std::abs(v));
    return y;
}
double rms(const Audio& a) {
    double y=0;
    for(double v:a) y+=v*v;
    return std::sqrt(y/a.size());
}

struct Bench {
    int fs;
    std::ostream& data;
    std::ostream& timing;
    Amp amp;
    Bench(int rate,std::ostream& d,std::ostream& t):fs(rate),data(d),timing(t) {
        amp.prepare(fs,2048);
    }
    void emit(std::string_view test,int hz,double setting,std::string_view metric,double value) {
        check(std::isfinite(value),"nonfinite metric");
        data<<fs<<','<<test<<','<<hz<<','<<setting<<','<<metric<<','<<value<<'\n';
    }
    // Collect the final n samples, compensating only the fixed FIR delay.
    template<class Signal>
    Audio run(P p,int warm,int n,Signal signal,bool finiteClip=false) {
        amp.reset();
        Audio l(warm+n+16),r(l.size());
        // Continue stationary stimuli through the latency drain to avoid
        // contaminating the final DFT samples with a falling edge.
        for(int i=0;i<warm+n+(finiteClip?0:16);++i) l[i]=float(signal(double(i)/fs));
        for(size_t i=0;i<l.size();i+=113) {
            auto count=std::min<size_t>(113,l.size()-i);
            checking=true;
            amp.process(std::span(l).subspan(i,count),std::span(r).subspan(i,count),p);
            checking=false;
        }
        check(!allocations,"audio allocation");
        for(size_t i=0;i<l.size();++i)
            check(std::isfinite(l[i]) && r[i]==0,"invalid output or channel leak");
        return Audio(l.end()-n,l.end());
    }
    std::complex<double> bin(const Audio& x,int hz,int start=0) const {
        std::complex<double> z{};
        for(size_t i=0;i<x.size();++i) {
            double phase=tau*hz*(i+start)/fs;
            z+=double(x[i])*std::complex<double>(std::sin(phase),std::cos(phase));
        }
        return z*(2./x.size());
    }
    void circuit() {
        for(std::string_view mode:{"open","flat","presence","depth","both","edge"}) {
            P p;
            p.drive=p.output=0;
            p.sag=100;
            p.nfb=mode=="open"?0:100;
            p.presence=mode=="edge"?7.5f:(mode=="presence"||mode=="both"?100.f:0.f);
            p.depth=mode=="depth"||mode=="both"||mode=="edge"?100.f:0.f;
            auto x=run(p,fs/5,fs/4,[](double t){
                return (.01/1.89)*(std::sin(tau*96*t)+std::sin(tau*1000*t)+std::sin(tau*4000*t));
            });
            for(int f:{96,1000,4000}) {
                // G1 measures the opposite secondary polarity.
                auto z=-2000.*bin(x,f,fs/5);
                emit(mode,f,0,"real",z.real());
                emit(mode,f,0,"imag",z.imag());
            }
        }
    }
    void stationary() {
        for(int load:{0,1}) {
            P p;
            p.load=float(load);
            for(int f:{40,60,80,90,100,120,200,400,800,1000,2000,4000,6000,8000,10000,12000,14000,16000}) {
                auto x=run(p,fs/5,fs/10,[=](double t){return .01*std::sin(tau*f*t);});
                auto z=bin(x,f);
                check(std::abs(z)>1.e-5,"missing tone");
                emit("sweep",f,load,"gain_db",db(std::abs(z)/.01));
                emit("sweep",f,load,"phase_deg",std::arg(z)*360/tau);
            }
            for(double a:{.01,.05,.125,.25,.5,1.,2.,4.}) {
                auto x=run(p,fs/5,fs/10,[=](double t){return a*std::sin(tau*1010*t);});
                auto test=load?"flat_drive":"reactive_drive";
                double fundamental=std::abs(bin(x,1010)),even=0,odd=0;
                check(fundamental>1.e-5,"missing drive fundamental");
                emit(test,1010,a,"gain_db",db(fundamental/a));
                emit(test,1010,a,"peak_dbfs",db(peak(x)));
                emit(test,1010,a,"dc_dbfs",db(bin(x,0).imag()/2));
                for(int h=2;h<=10;++h) {
                    double ratio=std::abs(bin(x,h*1010))/fundamental;
                    (h%2?odd:even)+=ratio*ratio;
                    emit(test,h*1010,a,"harmonic_dbc",db(ratio));
                }
                emit(test,1010,a,"even_dbc",db(std::sqrt(even)));
                emit(test,1010,a,"odd_dbc",db(std::sqrt(odd)));
                emit(test,1010,a,"thd_dbc",db(std::sqrt(even+odd)));
            }
            for(double a:{.05,.4}) {
                auto x=run(p,fs/5,fs/10,[=](double t){
                    return a*(std::sin(tau*700*t)+std::sin(tau*1130*t));
                });
                double ref=std::abs(bin(x,700));
                for(int f:{270,430,1560,1830})
                    emit(load?"flat_imd":"reactive_imd",f,a,"imd_dbc",db(std::abs(bin(x,f))/ref));
            }
        }
    }
    void folds() {
        for(int f:{3170,5230,7310,9110,11930,15110,17330,19310}) {
            for(double a:{.125,.75}) {
                auto x=run({},fs/5,fs/10,[=](double t){return a*std::sin(tau*f*t);});
                double ref=std::abs(bin(x,f));
                check(ref>1.e-5,"missing HF fundamental");
                // Compare the same physical bins at 384 kHz without resampling.
                for(int rate:{44100,48000,88200,96000,192000}) {
                    if(rate!=fs && fs!=384000) continue;
                    double power=0;
                    int count=0;
                    for(int h=2;h<=32;++h) {
                        int fold=std::abs(h*f-((h*f+rate/2)/rate)*rate);
                        if(fold<40 || fold>20000 || fold%f==0) continue;
                        power+=std::norm(bin(x,fold));
                        ++count;
                    }
                    if(count) emit("fold_"+std::to_string(rate),f,a,"rss_dbc",db(std::sqrt(power)/ref));
                }
            }
        }
    }
    void dynamic() {
        P p;
        p.drive=p.output=p.nfb=0;
        p.sag=100;
        for(int f:{40,96,200}) {
            amp.reset();
            std::array<float,1> l{},r{};
            double maxFlux=0,positiveCap=0,capPeak=0;
            for(int i=0;i<fs*3/5;++i) {
                l[0]=i<fs/5?float((f==96?12.:2.2)/1.89*std::sin(tau*f*i/fs)):0;
                checking=true;
                amp.process(l,r,p);
                checking=false;
                const auto& s=rigx::PowerAmpProbe::state(amp);
                check(!allocations && std::isfinite(l[0]) && !r[0],"burst error");
                maxFlux=std::max(maxFlux,std::abs(double(s.flux)));
                positiveCap=std::max(positiveCap,double(std::max(s.ca,s.cb)));
                capPeak=std::max(capPeak,double(std::max(std::abs(s.ca),std::abs(s.cb))));
                if((i+1)%(fs/100)==0) {
                    int ms=(i+1)/(fs/100)*10;
                    emit("burst",f,ms,"plate_V",s.drop);
                    emit("burst",f,ms,"screen_V",s.screenDrop);
                    emit("burst",f,ms,"blocking_V",std::max(std::abs(s.ca),std::abs(s.cb)));
                    emit("burst",f,ms,"flux",s.flux);
                }
            }
            emit("burst",f,0,"peak_flux",maxFlux);
            emit("burst",f,0,"max_cap_V",positiveCap);
            emit("burst",f,0,"abs_cap_V",capPeak);
            check(std::abs(l[0])<1.e-4,"burst failed to settle");
        }
        for(int load:{0,1}) for(int bias:{0,100}) for(int nfb:{0,100}) {
            amp.reset();
            p.drive=30; p.load=float(load); p.bias=float(bias); p.nfb=float(nfb);
            p.depth=100;
            Audio l(37),r(37);
            double tail=0,high=0,step=0,last=0;
            for(int i=0;i<fs*3/5;i+=37) {
                if(i<fs/10) {
                    p.presence=(i/37)%2?100.f:0.f;
                    p.sag=p.presence;
                    p.split=(i/37)%4==0?1.f:0.f;
                } else {p.split=0;p.sag=100;p.presence=7.5f;}
                for(int j=0;j<37;++j) {
                    l[j]=i<fs/10?float(4*std::sin(tau*96*(i+j)/fs)):0;
                    r[j]=i==0 && !j?-8.f:0.f;
                }
                checking=true;
                amp.process(l,r,p);
                checking=false;
                for(int j=0;j<37;++j) {
                    check(!allocations && std::isfinite(l[j]+r[j]),"automation failure");
                    double v=std::max(std::abs(l[j]),std::abs(r[j]));
                    high=std::max(high,v);
                    step=std::max(step,std::abs(l[j]-last));
                    last=l[j];
                    if(i>fs/2) tail=std::max(tail,v);
                }
            }
            int key=load*4+bias/50+nfb/100;
            emit("stress",96,key,"peak",high);
            emit("stress",96,key,"step",step);
            emit("stress",96,key,"tail",tail);
            check(high<2 && tail<1.e-4,"unstable stress response");
        }
    }
    void callbacks() {
        Audio ref;
        for(int block:{256,16,32,64,113,128,512,1024,2048}) {
            amp.reset();
            Audio l(fs/4);
            for(size_t i=0;i<l.size();++i) l[i]=float(.5*std::sin(tau*1010*i/fs));
            Audio r=l;
            std::vector<double> times;
            for(size_t i=0;i<l.size();i+=block) {
                auto count=std::min<size_t>(block,l.size()-i);
                auto start=Clock::now();
                checking=true;
                amp.process(std::span(l).subspan(i,count),std::span(r).subspan(i,count),{});
                checking=false;
                auto us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
                if(i && count==size_t(block)) times.push_back(us);
            }
            check(!allocations && l==r,"stereo mismatch");
            if(ref.empty()) ref=l;
            check(ref==l,"partition drift");
            double sum=0;
            for(double us:times) sum+=us;
            std::sort(times.begin(),times.end());
            timing<<fs<<','<<block<<','<<times.size()<<','<<sum/times.size()<<','
                  <<times[size_t(std::ceil(.99*times.size()))-1]<<','<<times.back()<<','
                  <<1.e6*block/fs<<'\n';
        }
    }
};
}
int main(int argc,char** argv) try {
    if(argc!=3 && argc!=4) return 2;
    std::ofstream data,timing;
    for(auto* stream:{&data,&timing}) stream->exceptions(std::ios::failbit|std::ios::badbit);
    data.open(argv[1]); timing.open(argv[2]);
    data<<std::setprecision(12)<<"rate,test,hz,setting,metric,value\n";
    timing<<"rate,block,count,mean_us,p99_us,max_us,budget_us\n";
    for(int rate:{44100,48000,88200,96000,192000,384000}) {
        std::cout<<rate<<std::endl;
        Bench b(rate,data,timing);
        if(argc==4) {
            if(rate!=48000) continue;
            std::ifstream file(argv[3],std::ios::binary|std::ios::ate);
            check(file && file.tellg()>0 && file.tellg()<500000000 && file.tellg()%4==0,"bad mono f32");
            Audio in(size_t(file.tellg())/4);
            file.seekg(0);
            check(bool(file.read(reinterpret_cast<char*>(in.data()),in.size()*4)),"short DI");
            for(double scale:{1.,4.}) {
                auto out=b.run({},0,int(in.size()),[&](double t){return scale*in.at(size_t(std::llround(t*rate)));},true);
                b.emit("di",0,scale,"peak_dbfs",db(peak(out)));
                b.emit("di",0,scale,"rms_dbfs",db(rms(out)));
            }
            continue;
        }
        if(rate!=384000) {
            b.callbacks();
            b.dynamic();
            b.circuit();
            b.stationary();
        }
        b.folds();
    }
    data.close(); timing.close();
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
