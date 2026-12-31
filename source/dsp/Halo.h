#pragma once
#include <algorithm>
#include <cmath>
#include <span>

namespace rigx {
namespace halo {
constexpr double tau=6.283185307179586;
inline float clean(float x) noexcept {
    return std::isfinite(x) && std::abs(x)>1.e-25f ? x : 0.f;
}
struct ModLFO {
    double phase=0, elapsed=0, intervals[4]{}, tapped=2;
    int cursor=0, count=0;
    bool armed=false;
    void tap() noexcept {
        if(!armed || elapsed>2.001) count=cursor=0;
        else if(elapsed<.1) return;
        else {
            intervals[cursor]=elapsed;
            cursor=(cursor+1)%4;
            count=std::min(count+1,4);
            double sum=0;
            for(int i=0;i<count;++i) sum+=intervals[i];
            tapped=count/sum;
        }
        armed=true;
        elapsed=phase=0;
    }
    void lock(double ppq,double beats) noexcept {
        phase=ppq/beats-std::floor(ppq/beats);
    }
    void step(double inc,double dt) noexcept {
        phase+=inc;
        phase-=std::floor(phase);
        if(elapsed<3) elapsed+=dt;
    }
    float wave(int shape,double offset=0) const noexcept {
        double t=phase+offset;
        if(t>=1) t-=1;
        switch(shape) {
            case 1: return float(1-4*std::abs(t-.5));
            case 2: return float(2*t-1);
            case 3: return float(1-2*t);
            case 4: return float(std::tanh(3*std::sin(tau*t)));
            default:return float(std::sin(tau*t));
        }
    }
};
struct Lamp {
    float light=0, rise=0, fall=0, strike=0;
    void prepare(double sr,double attack,double release,float threshold) noexcept {
        rise=float(-std::expm1(-1/(sr*attack)));
        fall=float(-std::expm1(-1/(sr*release)));
        strike=threshold;
    }
    float tick(float v) noexcept {
        float target=std::max(0.f,(.5f+.5f*v-strike)/(1-strike));
        return light=clean(light+(target-light)*(target>light?rise:fall));
    }
};
// Trapezoid-integrated one-pole. The residual high band sums exactly with low.
struct Pole {
    float z=0;
    float low(float x,float g) noexcept {
        float d=(x-z)*g;
        float y=z+d;
        z=clean(y+d);
        return y;
    }
};
struct TremoloCore {
    Lamp neon;
    Pole split[2];
    float envelope=0, release=0;
    void prepare(double sr) noexcept {
        neon.prepare(sr,.002,.028,.38f);
        release=float(std::exp(-1/(.055*sr)));
    }
    void follow(float peak) noexcept { envelope=clean(std::max(peak,envelope*release)); }
    float bias(float x,float v,float depth) const noexcept {
        float drive=.5f+.5f*v;
        float gain=1-depth*drive*(.8f+.2f*drive)/(1+.12f*envelope);
        return x*gain/(1+depth*(.045f*envelope+.06f*x*x));
    }
};
struct UniVibeCore {
    Pole stage[2][4];
    Lamp bulb;
    float coeff[4]{};
    void prepare(double sr) noexcept { bulb.prepare(sr,.009,.047,.08f); }
    void tune(float v,float depth,double sr) noexcept {
        constexpr double cap[]={15e-9,220e-9,470e-9,4.7e-9};
        double resistance=24000*std::exp2((.5-bulb.tick(v))*depth*5);
        for(int i=0;i<4;++i)
            coeff[i]=float(1/(1+2*sr*resistance*cap[i]));
    }
    float tick(int c,float x) noexcept {
        for(int i=0;i<4;++i) {
            float low=stage[c][i].low(x,coeff[i]);
            // Unequal emitter and collector paths give a shallow shelf per stage.
            x=.99f*low-.945f*(x-low);
        }
        return clean(x);
    }
};
struct AutoPanCore {
    static void gains(float position,float power,float& l,float& r) noexcept {
        float angle=float(tau/8)*(1+position);
        l=std::cos(angle);
        r=std::sin(angle);
        float scale=std::lerp(2.f/(l+r),1.f,power);
        l*=scale;
        r*=scale;
    }
};
} // namespace halo

struct Halo {
    struct Params {
        float mode=0,vibe=0,cross=650,pan=0,rate=4,wave=0,clock=0,division=0,tap=0,
              depth=65,mix=100,target=0,expression=0,heel=0,toe=100;
    };
    double sr=48000,bpm=0,ppq=0;
    bool playing=false,first=true,lastTap=false;
    halo::ModLFO lfo;
    halo::TremoloCore trem;
    halo::UniVibeCore vibe;
    float smooth=0,slew=0,rate=0,depth=0,mix=0,blend=0,law=0,cross=0,
          weights[5]{},v=0,q=0;
    void prepare(double sampleRate,int) noexcept {
        *this=Halo{};
        sr=sampleRate;
        smooth=float(-std::expm1(-1/(sr*.016)));
        slew=float(-std::expm1(-1/(sr*.002)));
        trem.prepare(sr);
        vibe.prepare(sr);
    }
    void reset() noexcept { prepare(sr,0); }
    int getLatencySamples() const noexcept { return 0; }
    void transport(double tempo,double beat,bool running) noexcept {
        bpm=std::isfinite(tempo)&&tempo>0&&tempo<=1000?tempo:0;
        ppq=beat;
        playing=running && std::isfinite(beat);
    }
    void process(std::span<float> left,std::span<float> right,Params p) noexcept {
        using namespace halo;
        constexpr double divisions[]={1,.5,1./3,.75,.25,2,4,2./3,1.5};
        double beats=divisions[std::clamp(int(p.division+.5f),0,8)];
        bool host=p.clock>1.5f && bpm>0;
        if(!first && lastTap!=(p.tap>.5f) && p.clock==1) lfo.tap();
        lastTap=p.tap>.5f;
        if(host && playing) lfo.lock(ppq,beats);
        float pedal=std::lerp(p.heel,p.toe,p.expression*.01f)*.01f;
        float speed=p.target==1?.1f+14.9f*pedal:p.rate;
        float amount=p.target==2?pedal:p.depth*.01f;
        float wet=p.target==3?pedal:p.mix*.01f;
        float g=float(std::tan(tau*.5*p.cross/sr));
        g/=1+g;
        for(size_t i=0;i<left.size();++i) {
            auto approach=[&](float& x,float goal,float k) {
                x=first?goal:clean(x+k*(goal-x));
            };
            approach(rate,speed,smooth);
            approach(depth,amount,smooth);
            approach(mix,wet,smooth);
            approach(blend,p.vibe,smooth);
            approach(law,p.pan,smooth);
            approach(cross,g,smooth);
            for(int j=0;j<5;++j) approach(weights[j],float(j==int(p.mode+.5f)),smooth);
            approach(v,lfo.wave(int(p.wave+.5f)),slew);
            approach(q,lfo.wave(int(p.wave+.5f),.25),slew);
            double hz=host?bpm/(60*beats):p.clock==1?lfo.tapped/beats:rate;
            lfo.step(hz/sr,1/sr);
            first=false;
            float x[]={clean(left[i]),clean(right[i])};
            trem.follow(std::max(std::abs(x[0]),std::abs(x[1])));
            float optical=1-depth*trem.neon.tick(v);
            vibe.tune(v,depth,sr);
            float pan[2];
            AutoPanCore::gains(q*depth,law,pan[0],pan[1]);
            for(int c=0;c<2;++c) {
                float dry=x[c], low=trem.split[c].low(dry,cross);
                float harmonic=dry-depth*.5f*(dry+v*(2*low-dry));
                float shifted=vibe.tick(c,dry);
                float swirl=std::lerp(dry,shifted,.5f+.5f*blend);
                float y=weights[0]*dry*optical+weights[1]*trem.bias(dry,v,depth)
                       +weights[2]*harmonic+weights[3]*swirl+weights[4]*dry*pan[c];
                (c?right:left)[i]=clean(std::lerp(dry,y,mix));
            }
        }
    }
};
} // namespace rigx
