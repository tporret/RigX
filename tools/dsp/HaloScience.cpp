#include "../../source/dsp/Halo.h"
#include <complex>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <vector>

namespace {
using C=std::complex<double>;
using rigx::halo::tau;
using rigx::Halo;
constexpr int sr=48000;
constexpr int sizeFFT=65536;
const char* names[]={"optical","bias","harmonic","chorus","vibrato","mono_safe","power"};
double db(double x) { return 20*std::log10(std::max(1e-12,x)); }
Halo::Params params(int voice) {
    Halo::Params p;
    p.mode=float(voice<4?voice:voice==4?3:4);
    p.vibe=float(voice==4); p.pan=float(voice==6);
    p.rate=4; p.depth=85;
    return p;
}
void render(Halo& h,std::vector<float>& data,Halo::Params p) {
    auto right=data;
    h.process(data,right,p);
    for(float x:data) if(!std::isfinite(x)) throw std::runtime_error("nonfinite output");
}
void fft(std::vector<C>& a) {
    for(int i=1,j=0;i<sizeFFT;++i) {
        int bit=sizeFFT/2;
        for(;j&bit;bit>>=1) j^=bit;
        j^=bit;
        if(i<j) std::swap(a[i],a[j]);
    }
    for(int n=2;n<=sizeFFT;n*=2) {
        C step=std::polar(1.,-tau/n);
        for(int i=0;i<sizeFFT;i+=n) {
            C w=1.;
            for(int k=0;k<n/2;++k,w*=step) {
                C odd=w*a[i+k+n/2],even=a[i+k];
                a[i+k]=even+odd;
                a[i+k+n/2]=even-odd;
            }
        }
    }
}
void frozen(std::ostream& out,int voice,double phase) {
    Halo h;
    h.prepare(sr,sizeFFT);
    auto p=params(voice);
    // Test-only stationary oscillator. Wait for optical and RC states.
    p.rate=0; h.lfo.phase=phase;
    std::vector<float> data(sizeFFT);
    render(h,data,p);
    data[0]=.001f;
    render(h,data,p);
    std::vector<C> bins(data.begin(),data.end());
    fft(bins);
    int previous=0, points=0;
    for(int i=0;i<=240;++i) {
        int k=int(std::lround(20*std::pow(1000.,i/240.)*sizeFFT/sr));
        if(k==previous) continue;
        previous=k;
        ++points;
        double delay=-std::arg(bins[k+1]*std::conj(bins[k-1]))*sizeFFT/(2*tau);
        out<<names[voice]<<','<<phase<<','<<k*double(sr)/sizeFFT<<','<<db(std::abs(bins[k])*1000)
           <<','<<std::arg(bins[k])*360/tau<<','<<delay<<'\n';
    }
    if(points<230) throw std::runtime_error("Insufficient sweep resolution");
}
// Last second only. Integer-Hz stimulus and 4 Hz LFO give coherent bins.
double bin(const std::vector<float>& data,int hz) {
    C sum=0,w=1,step=std::polar(1.,-tau*hz/sr);
    for(int i=2*sr;i<3*sr;++i,w*=step) sum+=double(data[i])*w;
    return std::abs(sum)*(hz?2.:1.)/sr;
}
void spectrum(std::ostream& out,std::ostream& side,std::ostream& partials,int v,double level) {
    auto p=params(v);
    std::vector<float> data(3*sr);
    auto drive=[&](int a,int b=0) {
        Halo h;
        h.prepare(sr,int(data.size()));
        for(int i=0;i<3*sr;++i)
            data[i]=float(level*(std::sin(tau*a*i/sr)+std::sin(tau*b*i/sr))/(b?2:1));
        render(h,data,p);
    };
    drive(997);
    double carrier=bin(data,997),dc=bin(data,0),harm=0;
    for(int k=2;k<=10;++k) {
        double component=bin(data,k*997);
        harm+=component*component;
        partials<<names[v]<<','<<level<<','<<k<<','<<db(component/carrier)<<'\n';
    }
    for(int k=-10;k<=10;++k)
        side<<names[v]<<','<<level<<','<<k*4<<','<<db(bin(data,997+4*k)/carrier)<<'\n';
    drive(997,1224);
    double im=std::hypot(bin(data,770),bin(data,1451))/std::hypot(bin(data,997),bin(data,1224));
    drive(9001);
    double fold=bin(data,sr-3*9001)/bin(data,9001);
    // Same physical stimulus and analysis bin at twice the rate. The
    // third harmonic now lies below Nyquist and cannot fold to 20997 Hz.
    Halo high;
    high.prepare(2*sr,6*sr);
    data.resize(6*sr);
    for(int i=0;i<6*sr;++i) data[i]=float(level*std::sin(tau*9001*i/(2*sr)));
    render(high,data,p);
    auto highBin=[&](int hz) {
        C z=1,sum=0,step=std::polar(1.,-tau*hz/(2*sr));
        for(int i=4*sr;i<6*sr;++i,z*=step) sum+=double(data[i])*z;
        return std::abs(sum);
    };
    const double control=highBin(20997)/highBin(9001);
    out<<names[v]<<','<<level<<','<<db(carrier/level)<<','<<db(std::sqrt(harm)/carrier)
       <<','<<db(im)<<','<<db(fold)<<','<<db(control)<<','<<db(dc)<<'\n';
}
}
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    std::filesystem::path dir(argv[1]);
    std::filesystem::create_directories(dir);
    std::ofstream response(dir/"response.csv"),spectrumFile(dir/"spectrum.csv"),side(dir/"sidebands.csv"),wave(dir/"waves.csv");
    std::ofstream partials(dir/"partials.csv");
    for(auto* f:{&partials,&response,&spectrumFile,&side,&wave}) {
        f->exceptions(std::ios::failbit|std::ios::badbit);
        *f<<std::setprecision(10);
    }
    partials<<"voice,peak,harmonic,dbc\n";
    response<<"voice,phase,hz,gain_db,phase_deg,group_samples\n";
    spectrumFile<<"voice,peak,carrier_db,thd_dbc,imd3_dbc,fold3_dbc,control96_dbc,dc_dbfs\n";
    side<<"voice,peak,offset_hz,dbc\n";
    wave<<"phase,sine,triangle,up,down,square\n";
    for(int k=0;k<=256;++k) {
        rigx::halo::ModLFO lfo;
        lfo.phase=k%256/256.;
        wave<<k/256.;
        for(int j=0;j<5;++j) wave<<','<<lfo.wave(j);
        wave<<'\n';
    }
    for(int v=0;v<7;++v) {
        for(double phase:{0.,.25,.5,.75}) frozen(response,v,phase);
        for(double level:{.03,.25,.9}) spectrum(spectrumFile,side,partials,v,level);
    }
}
