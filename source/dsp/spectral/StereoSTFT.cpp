#include "StereoSTFT.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace rigx::spectral {
namespace {
int checkedHop(int size,int overlap) {
    if ((size!=512 && size!=1024 && size!=2048 && size!=4096)
        || (overlap!=2 && overlap!=4 && overlap!=8))
        throw std::invalid_argument("Unsupported STFT size or overlap");
    return size/overlap;
}
constexpr double tau=2*std::numbers::pi;
}

StereoSTFT::StereoSTFT(int size,int overlap,Window w)
    : n(size),hop(checkedHop(size,overlap)),window(w) {
    if (w!=Window::Hann && w!=Window::BlackmanHarris)
        throw std::invalid_argument("Unsupported STFT window");
}

void StereoSTFT::prepare(double sampleRate,int maxBlockSize) {
    if (!std::isfinite(sampleRate) || sampleRate<=0 || maxBlockSize<=0)
        throw std::invalid_argument("Invalid STFT stream configuration");
    rate=0;
    for (auto& c:channels) {
        c.input=std::make_unique<float[]>(n);
        c.output=std::make_unique<double[]>(n);
        c.bins=std::make_unique<Bin[]>(n);
    }
    roots=std::make_unique<Bin[]>(n/2);
    reverse=std::make_unique<std::uint16_t[]>(n);
    analysis=std::make_unique<double[]>(n);
    synthesis=std::make_unique<double[]>(n);
    for (int i=0;i<n/2;++i) roots[i]=std::polar(1.,-tau*i/n);
    for (int i=0;i<n;++i) {
        int j=0;
        for (int bit=1;bit<n;bit*=2) j=2*j+((i&bit)!=0);
        reverse[i]=static_cast<std::uint16_t>(j);
        double a=tau*i/n;
        analysis[i]=window==Window::Hann ? .5-.5*std::cos(a)
            : .35875-.48829*std::cos(a)+.14128*std::cos(2*a)-.01168*std::cos(3*a);
    }
    // Dual synthesis window makes the sum of shifted products one, even
    // for Blackman-Harris at 2x where identical windows would ripple.
    for (int i=0;i<hop;++i) {
        double power=0;
        for (int j=i;j<n;j+=hop) power+=analysis[j]*analysis[j];
        for (int j=i;j<n;j+=hop) synthesis[j]=analysis[j]/power;
    }
    rate=sampleRate;
    fadeLength=int(std::clamp(std::round(.003*rate),1.,double(n)));
    reset();
}

void StereoSTFT::reset() noexcept {
    if (!rate) return;
    for (auto& c:channels) {
        std::fill_n(c.input.get(),n,0.f);
        std::fill_n(c.output.get(),n,0.);
        std::fill_n(c.bins.get(),n,Bin{});
    }
    head=valid=0;
    untilFrame=hop;
    sleeping=false;
    wet=fadeLength;
}

void StereoSTFT::transform(Bin* x,bool inverse) const noexcept {
    for (int i=0;i<n;++i)
        if (i<reverse[i]) std::swap(x[i],x[reverse[i]]);
    for (int width=2;width<=n;width*=2) {
        int half=width/2, stride=n/width;
        for (int base=0;base<n;base+=width)
            for (int j=0;j<half;++j) {
                auto w=roots[j*stride];
                auto a=x[base+j], b=x[base+j+half]*(inverse?std::conj(w):w);
                x[base+j]=a+b;
                x[base+j+half]=a-b;
            }
    }
}

void StereoSTFT::render(void* context,Edit edit) noexcept {
    for (auto& c:channels) {
        // Left-pad startup frames and exclude pre-wake dry history.
        int start=n-valid;
        std::fill_n(c.bins.get(),start,Bin{});
        for (int i=start;i<n;++i) c.bins[i]=analysis[i]*c.input[(head+i)&(n-1)];
        transform(c.bins.get(),false);
    }
    if (edit) {
        auto count=std::size_t(n/2+1);
        Frame frame{{channels[0].bins.get(),count},{channels[1].bins.get(),count},rate,n,hop};
        edit(context,frame);
    }
    for (auto& c:channels) {
        auto* bins=c.bins.get();
        bins[0]=bins[0].real();
        bins[n/2]=bins[n/2].real();
        for (int k=1;k<n/2;++k) bins[n-k]=std::conj(bins[k]);
        transform(bins,true);
        for (int i=0;i<n;++i)
            c.output[(head+i)&(n-1)]+=bins[i].real()*synthesis[i]/n;
    }
}

void StereoSTFT::run(std::span<float> left,std::span<float> right,bool bypass,
                     void* context,Edit edit) noexcept {
    if (!rate || left.size()!=right.size() || left.empty()) return;
    if (bypass && !valid) { wet=0; sleeping=true; }
    if (!bypass && sleeping) {
        sleeping=false;
        valid=0;
        untilFrame=hop;
    }
    for (std::size_t i=0;i<left.size();++i) {
        if (bypass && wet>0) --wet;
        if (!bypass && valid==n && wet<fadeLength) ++wet;
        if (bypass && wet==0 && !sleeping) {
            sleeping=true;
            valid=0;
            for (auto& c:channels) std::fill_n(c.output.get(),n,0.);
        }
        double blend=double(wet)/fadeLength;
        for (int ch=0;ch<2;++ch) {
            auto& c=channels[ch];
            float& x=ch?right[i]:left[i];
            float dry=c.input[head];
            c.input[head]=x;
            x=float(std::lerp(double(dry),c.output[head],blend));
            c.output[head]=0;
        }
        head=(head+1)&(n-1);
        if (!sleeping) {
            valid=std::min(n,valid+1);
            if (--untilFrame==0) {
                render(context,edit);
                untilFrame=hop;
            }
        }
    }
}
}
