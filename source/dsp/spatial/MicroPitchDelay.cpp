#include "Spatial.h"
namespace spatial {
void MicroPitchDelay::prepare(double rate,int) {
    setup(rate);
    for(auto& v:voices) v.line.prepare(sr*1.06f);
    reset();
}
void MicroPitchDelay::reset() noexcept {
    for(auto& v:voices) {
        v.line.reset(); v.tone={}; v.phase=0; v.fade=1;
    }
    fresh=true;
}
void MicroPitchDelay::process(std::span<float> l,std::span<float> r,Params p,bool bypass) noexcept {
    if(bypass || !sr) return;
    const float window=.05f*sr, lp=pole(std::clamp(p.lpf,1000.f,18000.f));
    auto ratio=[&](float pitch) {
        return std::exp2(p.wide>=.5f?std::clamp(pitch,-12.f,12.f)/12:std::clamp(pitch,-50.f,50.f)/1200);
    };
    float speed[]{ratio(p.pitchA),ratio(p.pitchB)};
    float delays[]{std::clamp(p.delayA,1.f,1000.f)*sr*.001f,std::clamp(p.delayB,1.f,1000.f)*sr*.001f};
    for(std::size_t n=0;n<std::min(l.size(),r.size());++n) {
        float s=fresh?1.f:slew, wet[2];
        mix+=s*(std::clamp(p.mix,0.f,100.f)*.01f-mix);
        cross+=s*(std::clamp(p.cross,0.f,100.f)*.01f-cross);
        width+=s*(std::clamp(p.width,0.f,100.f)*.01f-width);
        feedback+=s*(std::clamp(p.feedback,0.f,95.f)*.01f-feedback);
        for(int c=0;c<2;++c) {
            auto& v=voices[c];
            v.ratio+=s*(speed[c]-v.ratio);
            if(fresh) v.delay=v.next=delays[c];
            // Morph between stationary base taps to avoid sweeping delay pitch.
            if(v.fade>=1 && delays[c]!=v.delay) { v.next=delays[c]; v.fade=0; }
            float a=float(v.phase), b=a<.5f?a+.5f:a-.5f;
            float w=.5f-.5f*std::cos(6.2831853f*a);
            auto tap=[&](float d) {
                float shifted=std::lerp(v.line.read(d+b*window),v.line.read(d+a*window),w);
                return std::lerp(v.line.read(d),shifted,std::min(1.f,std::abs(1-v.ratio)*3000));
            };
            float y=tap(v.delay);
            if(v.fade<1) {
                y=std::lerp(y,tap(v.next),v.fade);
                v.fade+=50/sr;
                if(v.fade>=1) v.delay=v.next;
            }
            wet[c]=v.tone.tick(y,lp);
            v.phase+=(1-v.ratio)/window;
            v.phase-=std::floor(v.phase);
        }
        voices[0].line.push(l[n]+feedback*std::lerp(wet[0],wet[1],cross));
        voices[1].line.push(r[n]+feedback*std::lerp(wet[1],wet[0],cross));
        float mid=.5f*(wet[0]+wet[1]);
        l[n]=std::lerp(l[n],std::lerp(mid,wet[0],width),mix);
        r[n]=std::lerp(r[n],std::lerp(mid,wet[1],width),mix);
        fresh=false;
    }
}
}
