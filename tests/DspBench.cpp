#include "../source/dsp/PowerAmp.h"
#include "Performance.h"
#include "AllocationProbe.h"
#include <chrono>
#include <complex>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <vector>

namespace rigx {
struct PowerAmpProbe {
    static int firDelay(int rate) {
        PowerAmp amp;
        amp.prepare(rate,64);
        std::array<double,33> ir{};
        int factor=amp.factor;
        for(int i=0;i<=16*factor;++i)
            for(int j=0;j<=16*factor;++j)
                if((i+j)%factor==0) ir[(i+j)/factor]+=factor*amp.up6[i]*amp.down6[j];
        return int(std::max_element(ir.begin(),ir.end())-ir.begin());
    }
};
}

namespace {
using Audio = std::vector<float>;
using View = std::span<const float>;
constexpr double pi = std::numbers::pi;
void require(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}
double db(double x) { return 20*std::log10(std::max(x,1e-12)); }
double rms(View x) {
    double sum=0;
    for(double v:x) sum+=v*v;
    return std::sqrt(sum/x.size());
}
std::complex<double> bin(View x, int k) {
    std::complex<double> sum{};
    for(size_t i=0;i<x.size();++i)
        sum+=double(x[i])*std::polar(1.,-2*pi*k*i/x.size());
    return sum*(2./x.size());
}
double peak(View x) {
    double m=0;
    for(double v:x) m=std::max(m,std::abs(v));
    return m;
}
// Periodic steady-state segment only. Independent 8x windowed sinc reconstruction.
double reconstructed(View x) {
    double m=peak(x);
    for(int p=1;p<8;++p) {
        double h[48],sum=0;
        for(int k=0;k<48;++k) {
            double a=pi*(k-23-p/8.);
            sum+=h[k]=std::sin(a)/a*(.42+.5*std::cos(a/24)+.08*std::cos(a/12));
        }
        for(size_t i=0;i<x.size();++i) {
            double y=0;
            for(int k=0;k<48;++k) y+=h[k]*x[(i+x.size()+k-23)%x.size()];
            m=std::max(m,std::abs(y/sum));
        }
    }
    return m;
}
Audio tone(int n,int k,double level) {
    Audio x(n*6);
    for(int i=0;i<6*n;++i) x[i]=float(level*std::sin(2*pi*k*i/n));
    return x;
}
void selfTest() {
    auto x=tone(4800,101,.5);
    View v=View(x).last(4800);
    require(std::abs(rms(v)-std::sqrt(.125))<1e-7 && std::abs(bin(v,101)-std::complex<double>(0,-.5))<1e-7
            && std::abs(bin(v,202))<1e-7,"coherent analyzer calibration");
    for(int i=0;i<4800;++i) x[i]=i%4<2?.8f:-.8f;
    require(std::abs(reconstructed(View(x).first(4800))-.8*std::sqrt(2.))<.001,"peak calibration");
}
template<class Node>
Audio render(int rate, int block, Audio x, std::vector<double>* times=nullptr) {
    Node node;
    node.prepare(rate,block?block:511);
    Audio right=x;
    constexpr size_t sizes[]={1,37,511,13,64,127};
    size_t index=0;
    allocations=0;
    for(size_t pos=0;pos<x.size();) {
        auto count=std::min(x.size()-pos,block?size_t(block):sizes[index++%6]);
        auto a=std::span(x).subspan(pos,count), b=std::span(right).subspan(pos,count);
        using Clock=std::chrono::steady_clock;
        auto start=Clock::now();
        checking=true;
        node.process(a,b,{});
        checking=false;
        auto end=Clock::now();
        if(times && pos>=size_t(rate/10) && count==size_t(block))
            times->push_back(std::chrono::duration<double,std::micro>(end-start).count());
        pos+=count;
    }
    require(!allocations,"operator new during process");
    require(x==right && std::all_of(x.begin(),x.end(),[](float v){return std::isfinite(v);}),"stereo or finite check");
    return x;
}

template<class Node>
void measure(std::ostream& out,const char* name,int rate) {
    const int n=rate/10;
    auto emit=[&](int block,int hz,const char* metric,double value) {
        require(std::isfinite(value),"nonfinite measurement");
        out<<name<<','<<rate<<','<<block<<','<<hz<<','<<metric<<','<<value<<'\n';
    };
    std::cout<<name<<" "<<rate<<" Hz"<<std::endl;
    Audio impulse(n);
    impulse[0]=.01f;
    auto ir=render<Node>(rate,64,impulse);
    int delay=int(std::max_element(ir.begin(),ir.end(),[](float a,float b){return std::abs(a)<std::abs(b);})-ir.begin());
    emit(64,0,"impulse_peak_samples",delay);
    emit(64,0,"declared_samples",Node::getLatencySamples());
    int expectedPeak=Node::getLatencySamples();
    if constexpr(std::is_same_v<Node,rigx::PowerAmp>) {
        // Separate fixed resampling latency from the reactive load's phase response.
        auto fixed=rigx::PowerAmpProbe::firDelay(rate);
        emit(64,0,"fir_delay_samples",fixed);
        require(fixed==16 && fixed==Node::getLatencySamples(),"FORGE FIR latency");
        // Phase J's reactive response moves the largest wet lobe.
        expectedPeak=rate==192000?20:rate==96000?18:rate==88200?15:17;
    }
    require(peak(ir)>0 && delay==expectedPeak,"impulse latency mismatch");
    auto silence=render<Node>(rate,64,Audio(n));
    emit(64,0,"silence_rms_dbfs",db(rms(silence)));
    for(int k:{5,10,50,100,200,500,1000,1600,1800,2000}) {
        auto response=[&](int b){return bin(ir,b)*(.5*n/.01);};
        emit(64,k*10,"impulse_gain_db",db(std::abs(response(k))));
        emit(64,k*10,"phase_deg",std::arg(response(k))*180/pi);
        emit(64,k*10,"group_delay_samples",-std::arg(response(k+1)*std::conj(response(k-1)))*n/(4*pi));
    }
    auto input=tone(n,101,.25);
    auto ref=render<Node>(rate,64,input);
    View v=View(ref).last(n);
    double fundamental=std::abs(bin(v,101)), dc=bin(v,0).real()/2, harm=0;
    require(fundamental>1e-6,"missing fundamental");
    for(int h=2;h<=10;++h) harm+=std::norm(bin(v,h*101));
    emit(64,1010,"thd_h2_h10_dbc",db(std::sqrt(harm)/fundamental));
    const auto carrier=bin(v,101);
    double residual=0;
    for(int i=0;i<n;++i) {
        double e=v[i]-dc-std::real(carrier*std::polar(1.,2*pi*101*i/n));
        residual+=e*e;
    }
    emit(64,1010,"thdn_dbc",db(std::sqrt(2*residual/n)/fundamental));
    emit(64,1010,"dc_linear",dc);
    emit(64,1010,"sample_peak_dbfs",db(peak(v)));
    emit(64,1010,"estimated_peak_dbfs",db(reconstructed(v)));
    auto pair=tone(n,600,.125);
    auto second=tone(n,700,.125);
    for(size_t i=0;i<pair.size();++i) pair[i]+=second[i];
    auto mixed=render<Node>(rate,64,pair);
    v=View(mixed).last(n);
    emit(64,6000,"imd3_pair_dbc",db(std::sqrt((std::norm(bin(v,500))+std::norm(bin(v,800)))/
                                             (std::norm(bin(v,600))+std::norm(bin(v,700))))));
    int k=int(.29*n);
    auto high=render<Node>(rate,64,tone(n,k,.25));
    v=View(high).last(n);
    emit(64,k*10,"folded_h3_dbc",db(std::abs(bin(v,n-3*k))/std::abs(bin(v,k))));
    if constexpr(std::is_same_v<Node,spatial::Ceiling>) {
        Audio hot(rate);
        for(int i=0;i<rate;++i) hot[i]=i%4<2?.8f:-.8f;
        auto limited=render<Node>(rate,64,hot);
        double level=db(reconstructed(View(limited).last(4096)));
        emit(64,rate/4,"limited_estimated_peak_dbfs",level);
        require(level<=-.95 && level>-1.2,"limiter steady level");
    }
    for(int block:{16,32,64,128,256,512,1024,2048,0}) {
        std::vector<double> times;
        auto test=render<Node>(rate,block,input,&times);
        double error=0;
        for(size_t i=0;i<ref.size();++i) error=std::max(error,std::abs(double(test[i])-ref[i]));
        emit(block,1010,"block_max_error",error);
        require(error<=1e-6,"block partition mismatch");
        if(block) {
            std::sort(times.begin(),times.end());
            emit(block,1010,"callbacks",double(times.size()));
            emit(block,1010,"median_us",times[times.size()/2]);
            emit(block,1010,"p99_us",times[size_t(std::ceil(.99*times.size()))-1]);
            emit(block,1010,"max_us",times.back());
        }
    }
}
}
int main(int argc,char** argv) try {
    require(argc==2,"usage: RigXDspBench report.csv");
    selfTest();
    std::ofstream out(argv[1]);
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out<<std::setprecision(12)<<"processor,rate,block,hz,metric,value\n";
    for(int rate:{44100,48000,88200,96000,192000}) {
        measure<rigx::PowerAmp>(out,"PowerAmp",rate);
        measure<spatial::Ceiling>(out,"Ceiling",rate);
    }
    out.close();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
