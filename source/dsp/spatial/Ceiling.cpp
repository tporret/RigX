#include "Performance.h"
namespace spatial {
void Ceiling::prepare(double rate,int) {
    setup(rate);
    // Three fractional phases plus the original samples give 4x detection.
    for(int p=0;p<3;++p) {
        double sum=0;
        for(int k=0;k<taps;++k) {
            double x=3.141592653589793*(k-7-.25*(p+1));
            fir[p][k]=float(std::sin(x)/x*(.42+.5*std::cos(x/8)+.08*std::cos(x/4)));
            sum+=fir[p][k];
        }
        for(auto& w:fir[p]) w/=float(sum);
    }
    reset();
}
void Ceiling::reset() noexcept {
    for(auto& c:pipeline) std::fill_n(c,256,0.f);
    std::fill_n(history,ramp,1.f);
    first=end=time=cursor=0; gainSum=ramp; gain=input=1; reduction=0; fresh=true;
}
void Ceiling::process(std::span<float> l,std::span<float> r,Params p,bool bypass) noexcept {
    if(!sr || bypass) return;
    float limit=std::pow(10.f,std::clamp(p.ceiling,-24.f,0.f)/20);
    float boost=std::pow(10.f,std::clamp(p.input,-12.f,24.f)/20);
    float release=1-std::exp(-1000.f/(sr*std::clamp(p.release,10.f,1500.f)));
    for(std::size_t n=0;n<std::min(l.size(),r.size());++n,++time) {
        input+=(fresh?1.f:slew)*(boost-input); fresh=false;
        float peak=0;
        for(int c=0;c<2;++c) {
            auto& data=pipeline[c];
            data[time&255]=input*(c?r[n]:l[n]);
            peak=std::max(peak,std::abs(data[(time-8)&255]));
            for(auto& phase:fir) {
                float y=0;
                for(int k=0;k<taps;++k) y+=phase[k]*data[(time-k)&255];
                peak=std::max(peak,std::abs(y));
            }
        }
        // Sliding maximum covers the entire detector support until the
        // delayed peak has passed. The gain ramp completes before it arrives.
        while(first!=end && time-queue[first&255].stamp>latency) ++first;
        while(first!=end && queue[(end-1)&255].value<=peak) --end;
        queue[end++&255]={peak,time};
        float target=std::min(1.f,limit*.997f/std::max(queue[first&255].value,1.e-9f));
        gain=std::min(target,gain+release*(target-gain));
        gainSum+=double(gain)-history[cursor];
        history[cursor]=gain;
        cursor=(cursor+1)%ramp;
        float g=float(gainSum/ramp);
        l[n]=std::clamp(g*pipeline[0][(time-latency)&255],-limit,limit);
        r[n]=std::clamp(g*pipeline[1][(time-latency)&255],-limit,limit);
    }
    reduction=-20*std::log10(std::max(1.e-9f,float(gainSum/ramp)));
}
}
