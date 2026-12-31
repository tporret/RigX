#include "PluginProcessor.h"
#include <array>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <cmath>
#include <algorithm>

void startJamAllocationCheck(int&);
void endJamAllocationCheck();
void trackRealtimeFrees(int*);
namespace rigx {
std::unique_ptr<SlotProcess> makeExperimentalDrive8x(BuiltInType,NativeSettings&);
}

namespace {
using namespace rigx;
using Type=BuiltInType;
constexpr int order=12, N=1<<order, frames=64;
using Wave=std::array<float,N>;
constexpr double tau=juce::MathConstants<double>::twoPi;
double db(double x) {return 20*std::log10(std::max(x,1.e-9));}
struct Spectrum { double carrier, harmonics, residual; };
Spectrum analyze(const Wave& x,int k,int rate) {
    std::array<float,2*N> bins{};
    std::copy(x.begin(),x.end(),bins.begin());
    juce::dsp::FFT fft(order);
    fft.performFrequencyOnlyForwardTransform(bins.data(),true);
    double harmonic=0,other=0;
    // Coherent odd bin, no window. Exclude DC and retain only the audible band.
    for(int i=1;i<=20000*N/rate;++i) {
        if(i==k || i*rate<20*N) continue;
        double power=double(bins[i])*bins[i];
        (i%k==0 ? harmonic : other)+=power;
    }
    double amp=bins[k];
    if(!(amp>1.e-6) || !std::isfinite(amp+harmonic+other))
        throw std::runtime_error("Invalid spectrum");
    return {db(2*amp/N),db(std::sqrt(harmonic)/amp),db(std::sqrt(other)/amp)};
}
bool calibrated() {
    Wave x{};
    for(int i=0;i<N;++i) {
        const double t=tau*i/N;
        x[i]=float(.5*std::sin(41*t)+.05*std::sin(123*t)+.005*std::sin(337*t));
    }
    auto s=analyze(x,41,48000);
    return std::abs(s.carrier+6.0206)<.001 && std::abs(s.harmonics+20)<.001
        && std::abs(s.residual+40)<.001;
}
struct Device { Type type; const char* name; };
Spectrum run(std::ostream& out,Device device,int rate,int factor,int k,float drive) {
    NativeSettings settings;
    auto type=device.type;
    if(type==Type::ember) {
        auto& s=settings.spatial;
        for(size_t i=emberStart;i<emberStart+29;++i) s.set(i,spatialControls[i].normal());
        s.set(emberStart+2,float(factor==4));
        s.set(emberStart+3,0.f);
        s.set(emberStart+4,1.f);
        for(int j:{5,13,21}) {
            s.set(emberStart+j,1.f);
            s.set(emberStart+j+1,drive);
        }
    } else if(type!=Type::powerAmp) {
        auto& d=settings.dirt(type);
        d.fourX=factor>2;
        d.drive=drive;
    }
    auto node=factor==8 ? makeExperimentalDrive8x(type,settings) : makeNativeEffect(type,settings);
    if(!node) throw std::runtime_error("Missing processor");
    const int initial=node->latencySamples();
    node->prepare(rate,frames);
    const int delay=node->latencySamples();
    if(initial!=delay || delay<=0) throw std::runtime_error("Latency changed during preparation");
    juce::AudioBuffer<float> audio(2,frames);
    Wave input{},output{};
    for(int i=0;i<N;++i) input[i]=float(.25*std::sin(tau*k*i/N));
    const int warm=(rate/3+N-1)/N;
    std::array<double,3*N/frames> timings{};
    int alloc=0,freed=0;
    using Clock=std::chrono::steady_clock;
    for(int cycle=0;cycle<warm+3;++cycle) for(int pos=0;pos<N;pos+=frames) {
        for(int ch=0;ch<2;++ch) audio.copyFrom(ch,0,input.data()+pos,frames);
        startJamAllocationCheck(alloc);
        trackRealtimeFrees(&freed);
        auto start=Clock::now();
        node->process(audio);
        auto stop=Clock::now();
        trackRealtimeFrees(nullptr);
        endJamAllocationCheck();
        if(alloc||freed) throw std::runtime_error("Heap activity in nonlinear path");
        if(cycle>=warm)
            timings[((cycle-warm)*N+pos)/frames]=std::chrono::duration<double,std::micro>(stop-start).count();
        for(int i=0;i<frames;++i) {
            float x=audio.getSample(0,i);
            if(!std::isfinite(x)||x!=audio.getSample(1,i)) throw std::runtime_error("Invalid stereo samples");
            output[pos+i]=x;
        }
    }
    std::sort(timings.begin(),timings.end());
    auto s=analyze(output,k,rate);
    out<<device.name<<','<<rate<<','<<factor<<','<<drive<<','<<k<<','<<double(k*rate)/N<<','
       <<initial<<','<<delay<<','<<s.carrier<<','<<s.harmonics<<','<<s.residual<<','
       <<timings[timings.size()/2]<<'\n';
    return s;
}
}
int aliasingTests(const char* report) try {
    if(!calibrated()) throw std::runtime_error("Spectrum calibration failed");
    std::ofstream out(report);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<std::setprecision(9)<<"processor,rate,factor,drive,bin,hz,initial_latency,latency,carrier_dbfs,harmonics_dbc,residual_dbc,median_us\n";
    constexpr Device devices[]={{Type::verdant,"Verdant"},{Type::yellowDrive,"YellowDrive"},
        {Type::velvet,"Velvet"},{Type::riot,"Riot"},{Type::chainsaw,"Chainsaw"},
        {Type::ember,"Ember"},{Type::powerAmp,"PowerAmp"}};
    for(auto device:devices) {
        std::cout<<device.name<<std::endl;
        int comparisons=0;
        for(int rate:{44100,48000,96000}) for(int hz:{480,2110,5170}) {
            int k=2*int(std::floor(double(hz)*N/(2*rate)))+1;
            if(device.type==Type::powerAmp) {
                run(out,device,rate,4,k,-1.f);
                continue;
            }
            for(float drive:{.45f,.85f}) {
                auto low=run(out,device,rate,2,k,drive);
                auto high=run(out,device,rate,4,k,drive);
                // Avoid scoring ratios near the FFT floor.
                if(low.residual>-60) {
                    ++comparisons;
                    if(high.residual>low.residual-3) {
                        std::cerr<<rate<<" Hz, bin "<<k<<", drive "<<drive<<std::endl;
                        throw std::runtime_error("Insufficient residual reduction at 4x");
                    }
                }
                if(device.type!=Type::ember) run(out,device,rate,8,k,drive);
            }
        }
        if(device.type!=Type::powerAmp && !comparisons)
            throw std::runtime_error("No qualifying drive probes");
    }
    out.close();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    return 1;
}
