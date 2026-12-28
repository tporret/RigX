#include "Transpose.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace rigx::spectral {
void Transpose::SmoothedValue::set(double value,int length) noexcept {
    if(length==0) { current=target=value; remaining=0; }
    else if(target!=value) {
        target=value;
        remaining=length;
        step=(target-current)/length;
    }
}
double Transpose::SmoothedValue::advance(int samples) noexcept {
    if(remaining<=samples) { remaining=0; current=target; }
    else { remaining-=samples; current+=step*samples; }
    return current;
}

void Transpose::prepare(double rate,int maxBlock) {
    block=0;
    stft.prepare(rate,maxBlock);
    int n=getLatencySamples(),count=n/2+1;
    for(auto& c:channels) {
        c.previous.resize(count); c.output.resize(count);
        c.delay.resize(n); c.dry.resize(maxBlock);
    }
    power.resize(count); prefix.resize(count+1);
    rotation.resize(count); peaks.resize(count);
    ramp=std::max(1,int(rate*.025));
    block=maxBlock;
    reset();
}
void Transpose::reset() noexcept {
    stft.reset();
    for(auto& c:channels) {
        std::fill(c.previous.begin(),c.previous.end(),Frame::Bin{});
        std::fill(c.delay.begin(),c.delay.end(),0.f);
    }
    std::fill(rotation.begin(),rotation.end(),0.);
    cursor=0; fresh=true;
}

void Transpose::shift(Frame& f) noexcept {
    constexpr double pi=std::numbers::pi;
    const double ratio=std::exp2(pitch.advance(f.hopSize)/12);
    const double strength=preserve.advance(f.hopSize);
    const int last=f.fftSize/2;
    if(ratio==1) {
        std::copy(f.left.begin(),f.left.end(),channels[0].previous.begin());
        std::copy(f.right.begin(),f.right.end(),channels[1].previous.begin());
        std::fill(rotation.begin(),rotation.end(),0.);
        return;
    }
    auto& l=channels[0]; auto& r=channels[1];
    // Shared stereo power partitions the spectrum into peak neighbourhoods.
    prefix[0]=0;
    for(int k=0;k<=last;++k) {
        power[k]=std::norm(f.left[k])+std::norm(f.right[k]);
        prefix[k+1]=prefix[k]+power[k];
        l.output[k]=r.output[k]={};
    }
    int count=0;
    for(int k=0;k<=last;++k)
        if(power[k]>1.e-20 && (!k || power[k]>power[k-1]) && (k==last || power[k]>=power[k+1]))
            peaks[count++]=k;

    // Local spectral RMS approximates the broad formant envelope. Bound
    // compensation in spectral valleys and use the same gain for both ears.
    const int radius=std::max(3,int(std::round(350*f.fftSize/f.sampleRate)));
    auto envelope=[&](int k) {
        int a=std::max(0,k-radius), b=std::min(last+1,k+radius+1);
        return (prefix[b]-prefix[a])/(b-a)+1.e-16;
    };
    const double step=2*pi*f.hopSize/f.fftSize;
    int start=0;
    for(int p=0;p<count;++p) {
        int k=peaks[p],stop=p+1<count?(k+peaks[p+1])/2+1:last+1;
        // Instantaneous frequency from stereo phase advance minus expected
        // bin rotation. Both channels share a single phase correction.
        auto cross=f.left[k]*std::conj(l.previous[k])+f.right[k]*std::conj(r.previous[k]);
        double freq=k;
        if(std::norm(cross)>1.e-36)
            freq+=std::remainder(std::arg(cross)-k*step,2*pi)/step;
        freq=std::clamp(freq,0.,double(last));
        double displacement=(ratio-1)*freq;
        int offset=int(std::round(displacement));
        double angle=std::norm(cross)>1.e-36?std::remainder(rotation[k]+step*displacement,2*pi):0.;
        // Translate whole lobes. The phase at the Hann window centre stays
        // continuous when the integer translation changes by one bin.
        auto phasor=std::polar(1.,angle+(offset%2)*pi);
        int dest=k+offset;
        if(strength>0 && dest>=0 && dest<=last) {
            double scale=std::clamp(std::sqrt(envelope(dest)/envelope(k)),.25,4.);
            phasor*=std::lerp(1.,scale,strength);
        }
        for(int j=start;j<stop;++j) {
            rotation[j]=angle;
            int out=j+offset;
            if(out<0 || out>last || freq*ratio>last) continue;
            l.output[out]+=f.left[j]*phasor;
            r.output[out]+=f.right[j]*phasor;
        }
        start=stop;
    }
    for(int j=0;j<=last;++j) {
        l.previous[j]=f.left[j]; r.previous[j]=f.right[j];
        f.left[j]=l.output[j]; f.right[j]=r.output[j];
    }
}

void Transpose::process(std::span<float> left,std::span<float> right,Params p) noexcept {
    if(!block || left.empty() || left.size()!=right.size()) return;
    int length=fresh?0:ramp;
    pitch.set(std::round(std::clamp(p.semitones,-24.f,24.f))+std::clamp(p.cents,-100.f,100.f)*.01,length);
    blend.set(std::clamp(p.mix,0.f,100.f)*.01,length);
    preserve.set(p.formants>=.5f?1.:0.,length);
    fresh=false;
    while(!left.empty()) {
        auto count=std::min(left.size(),std::size_t(block));
        for(std::size_t j=0;j<count;++j) {
            for(int ch=0;ch<2;++ch) {
                auto& c=channels[ch];
                c.dry[j]=c.delay[cursor];
                c.delay[cursor]=ch?right[j]:left[j];
            }
            cursor=(cursor+1)%getLatencySamples();
        }
        stft.process(left.first(count),right.first(count),[this](Frame& f) noexcept { shift(f); });
        for(std::size_t j=0;j<count;++j) {
            float mix=float(blend.advance(1));
            left[j]=std::lerp(channels[0].dry[j],left[j],mix);
            right[j]=std::lerp(channels[1].dry[j],right[j],mix);
        }
        left=left.subspan(count); right=right.subspan(count);
    }
}
}
