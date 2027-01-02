#include "../source/dsp/PowerAmp.h"
#include "AllocationProbe.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <vector>
#include <stdexcept>

namespace rigx {
struct PowerAmpProbe {
    static auto state(const PowerAmp& amp) { return amp.channels[0].valve; }
    // Artificial initial flux exercises the knee without assuming that a DI
    // or the input clamp can drive this model into deep saturation.
    static float magnetic(PowerAmp& amp,float flux) {
        amp.reset();
        auto& v=amp.channels[0].valve;
        v.flux=flux;
        PowerAmp::Params p{};
        p.load=0;
        v.tick(0,p,amp.rate6,*amp.model);
        return v.lastI;
    }
    static auto idle(const PowerAmp& amp) {return amp.model->read(-37,0,0);}
};
}

using Amp=rigx::PowerAmp;
using Probe=rigx::PowerAmpProbe;
using P=Amp::Params;
using Audio=std::vector<float>;
constexpr double tau=2*std::numbers::pi;
void require(bool ok,const char* msg) {
    if(!ok) throw std::runtime_error(msg);
}

void process(Amp& amp,Audio& l,P p,size_t block=113) {
    Audio r(l.size());
    checking=true;
    for(size_t i=0;i<l.size();i+=block) {
        auto n=std::min(block,l.size()-i);
        amp.process(std::span(l).subspan(i,n),std::span(r).subspan(i,n),p);
    }
    checking=false;
    require(!allocations,"audio allocation");
    for(size_t i=0;i<l.size();i++)
        require(std::isfinite(l[i]) && std::abs(l[i])<8 && r[i]==0,"bounds or stereo leak");
}

double tone(Amp& amp,P p,int fs,int hz,double level=.01) {
    amp.reset();
    Audio x(fs/2);
    for(int i=0;i<fs/2;i++) x[i]=float(level*std::sin(tau*hz*i/fs));
    process(amp,x,p);
    double s=0,c=0;
    for(int i=fs/4;i<fs/2;++i) {
        s+=x[i]*std::sin(tau*hz*i/fs);
        c+=x[i]*std::cos(tau*hz*i/fs);
    }
    return std::hypot(s,c)*8/fs/level;
}

// Offline comparison of a mono float32 preamp capture at 48 kHz.
int render(const char* src,const char* dst) {
    std::ifstream file(src,std::ios::binary|std::ios::ate);
    if(!file || file.tellg()<=0 || file.tellg()>500000000) return 2;
    const auto n=size_t(file.tellg())/4;
    Audio l(n+16);
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(l.data()),n*4)) return 3;
    Amp amp;
    amp.prepare(48000,256);
    const auto start=std::chrono::steady_clock::now();
    process(amp,l,P{},256);
    std::printf("Render %.3fs for %.2fs of audio\n",
        std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(),n/48000.);
    std::ofstream out(dst,std::ios::binary);
    return out.write(reinterpret_cast<char*>(l.data()+16),n*4)?0:4;
}

int main(int argc,char** argv) try {
    if(argc==3) return render(argv[1],argv[2]);
    for(int fs:{44100,48000,88200,96000,192000}) {
        Amp amp;
        amp.prepare(fs,256);
        auto light=Probe::magnetic(amp,1);
        auto knee=Probe::magnetic(amp,5);
        require(light<0 && std::abs(knee/light-10)<.001f &&
                Probe::magnetic(amp,-5)==-knee,"magnetizing current knee or sign");
        amp.reset();
        auto idle=Probe::idle(amp);
        std::printf("%d idle %.6f %.6f\n",fs,idle.plate,idle.screen);
        require(idle.volts==0 && std::abs(idle.plate-.0923)<.003 &&
                std::abs(idle.screen-.00472)<.0003,"F1 idle point");
        P p;
        Audio x(fs/2);
        process(amp,x,p);
        for(auto y:x) require(y==0,"nonzero idle");
        for(int i=0;i<fs/2;++i) x[i]=float(.38*std::sin(tau*200*i/fs));
        auto y=x;
        amp.reset();
        process(amp,x,p,256);
        auto v=Probe::state(amp);
        require(v.drop>0 && v.screenDrop>0 && v.driver>0,"missing supply sag");
        amp.reset();
        process(amp,y,p,31);
        require(x==y,"block dependence");
        auto nominal=tone(amp,p,fs,1000,.125);
        std::printf("nominal %.3f dB, rail drops %.3f %.3f %.3f\n",
            20*std::log10(nominal),v.drop,v.screenDrop,v.driver);
        require(std::abs(20*std::log10(nominal)-3.365)<.5,"level drift");
        p.drive=p.output=p.presence=p.depth=0;
        for(int hz:{96,1000,4000}) {
            p.nfb=p.presence=p.depth=0;
            auto open=tone(amp,p,fs,hz);
            p.nfb=100;
            auto flat=tone(amp,p,fs,hz);
            p.depth=hz==96?100.f:0.f;
            p.presence=hz==4000?100.f:0.f;
            auto voice=tone(amp,p,fs,hz);
            std::printf("%d Hz: open %.3f flat %.3f shaped %.3f V/V\n",
                        hz,open*20/1.89,flat*20/1.89,voice*20/1.89);
            const double target=hz==96?7.964:hz==1000?6.572:11.711;
            const double shaped=hz==96?17.298:hz==1000?6.572:19.639;
            require(std::abs(flat*20/1.89/target-1)<.08 &&
                    std::abs(voice*20/1.89/shaped-1)<.08,"G1 loaded gain");
            require(open>flat && (hz==1000 || voice>flat*1.2),"feedback polarity or controls");
        }
        p=P{};
        p.drive=p.output=p.nfb=0;
        p.sag=100;
        auto loaded=tone(amp,p,fs,200,2.2/1.89);
        auto rails=Probe::state(amp);
        p.sag=0;
        auto fixed=tone(amp,p,fs,200,2.2/1.89);
        std::printf("200 Hz F1 drop %g %g %g compression %g dB\n",
                    rails.drop,rails.screenDrop,rails.driver,20*std::log10(loaded/fixed));
        require(std::abs(rails.drop-17.70)<2 && std::abs(rails.screenDrop-20)<2 &&
                std::abs(rails.driver-19.67)<2 && std::abs(20*std::log10(loaded/fixed)+.59)<.2,
                "F1 rail or compression regression");
        // Sustain the highest loop gain with abrupt control changes. Check
        // post-burst silence on both sides of the decimator.
        for(float shape:{0.f,7.5f,50.f,100.f}) {
            amp.reset();
            p.drive=30; p.bias=p.depth=p.sag=p.nfb=100;
            p.presence=shape;
            for(int i=0;i<fs/2;i++)
                x[i]=i<fs/10?float(2*std::sin(tau*96*i/fs)):0;
            process(amp,x,p);
            for(int i=fs*45/100;i<fs/2;i++)
                require(std::abs(x[i])<1.e-4f,"closed loop failed to settle");
            require(std::abs(Probe::state(amp).secondary)<.002f,"internal tail");
        }
        if(fs==48000) {
            amp.reset();
            p=P{};
            for(int i=0;i<fs/2;i++) x[i]=float(.2*std::sin(tau*9000*i/fs));
            process(amp,x,p);
            auto bin=[&](int hz) {
                double sinSum=0,cosSum=0;
                for(int i=fs/4;i<fs/2;i++) {
                    sinSum+=x[i]*std::sin(tau*hz*i/fs);
                    cosSum+=x[i]*std::cos(tau*hz*i/fs);
                }
                return std::hypot(sinSum,cosSum);
            };
            double fold=20*std::log10(bin(3000)/bin(9000));
            std::printf("9 kHz probe, 3 kHz fold %.2f dBc\n",fold);
            require(fold < -50,"9 kHz fold");
        }
    }
    return 0;
} catch(const std::exception& e) {std::fprintf(stderr,"%s\n",e.what()); return 1;}
