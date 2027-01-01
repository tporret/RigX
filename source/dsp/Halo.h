#pragma once
#include <algorithm>
#include <cmath>
#include <span>
#include "halo/ModLFO.h"
#include "halo/AutoPan.h"
#include "halo/UniVibe.h"
#include "halo/BiasTremolo.h"
#include "halo/HarmonicTremolo.h"
#include "halo/OpticalTremolo.h"

namespace rigx {
namespace halo {
struct TremoloCore {
    OpticalTremolo neon;
    HarmonicTremolo split[2];
    BiasTremolo bias;
    void prepare(double sr) noexcept {
        neon.prepare(sr);
        bias.prepare(sr);
    }
};
} // namespace halo

struct Halo {
    struct Params {
        float mode=0,vibe=0,cross=650,pan=0,rate=4,wave=0,clock=0,division=0,tap=0,
              depth=65,mix=100,target=0,expression=0,heel=0,toe=100;
    };
    double sr=48000,bpm=0,ppq=0;
    bool playing=false,first=true;
    halo::ModLFO lfo;
    halo::TremoloCore trem;
    halo::UniVibeCore vibe;
    float smooth=0,rate=0,depth=0,mix=0,blend=0,law=0,cross=0,
          weights[5]{};
    void prepare(double sampleRate,int) noexcept {
        *this=Halo{};
        sr=sampleRate;
        smooth=float(-std::expm1(-1/(sr*.016)));
        lfo.prepare(sr);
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
        if(left.empty() || left.size()!=right.size()) return;
        lfo.begin(int(p.clock+.5f),int(p.division+.5f),int(p.wave+.5f),
                  p.tap>.5f,bpm,ppq,playing);
        // A transport stamp belongs to the start of this chunk only.
        playing=false;
        float pedal=std::lerp(p.heel,p.toe,std::clamp(p.expression*.01f,0.f,1.f))*.01f;
        float speed=p.target==1?.1f+14.9f*pedal:p.rate;
        float amount=p.target==2?pedal:p.depth*.01f;
        float wet=p.target==3?pedal:p.mix*.01f;
        float g=float(std::tan(tau*.5*p.cross/sr));
        for(size_t i=0;i<left.size();++i) {
            auto approach=[&](float& x,float goal,float k) {
                const float next=clean(x+k*(goal-x));
                // Settle exactly when the remaining step rounds away.
                x=first || next==x ? goal : next;
            };
            approach(rate,speed,smooth);
            approach(depth,amount,smooth);
            approach(mix,wet,smooth);
            approach(blend,p.vibe,smooth);
            approach(law,p.pan,smooth);
            approach(cross,g,smooth);
            const halo::HarmonicTremolo::Coefficients splitCoeffs(cross);
            for(int j=0;j<5;++j) approach(weights[j],float(j==int(p.mode+.5f)),smooth);
            lfo.tick(rate);
            const float v=lfo.v;
            first=false;
            float x[]={clean(left[i]),clean(right[i])};
            trem.bias.tick(-v,depth);
            float optical=trem.neon.tick(v,depth);
            const bool runVibe=weights[3]>1.e-8f;
            if(runVibe) vibe.tune(v,depth);
            else vibe.active=false;
            // Equal-power fade between Chorus and Vibrato. Compensate for
            // the wet signal common to both endpoints to avoid a level bump.
            const float angle=float(tau*.25)*blend;
            const float chorus=std::cos(angle), vibrato=std::sin(angle);
            const float dryShare=.5f*chorus/(chorus+vibrato);
            // Output-only wet trims preserve the level driving the nonlinear stages.
            const float vibeTrim=std::lerp(.55f,.375f,blend); // -5.19 / -8.52 dB
            const auto pan=weights[4]>0 ? AutoPanCore::process(x[0],x[1],lfo.q*depth,law,mix)
                                        : AutoPanCore::Stereo{x[0],x[1]};
            for(int c=0;c<2;++c) {
                float dry=x[c];
                float harmonic=trem.split[c].tick(dry,splitCoeffs).mix(dry,v,depth);
                float shifted=runVibe ? vibe.tick(c,dry) : 0.f;
                float swirl=vibeTrim*std::lerp(shifted,dry,dryShare);
                float y=weights[0]*dry*optical+weights[1]*trem.bias.audio(c,dry,depth)
                       +weights[2]*harmonic+weights[3]*swirl+weights[4]*dry;
                (c?right:left)[i]=clean(std::lerp(dry,y,mix)+weights[4]*((c?pan.r:pan.l)-dry));
            }
        }
    }
};
} // namespace rigx
