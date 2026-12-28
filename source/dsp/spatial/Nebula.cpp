#include "Performance.h"
namespace spatial {
void Nebula::prepare(double rate,int) {
    setup(rate);
    for(auto& c:capture) c.prepare(6*sr);
    reset();
}
void Nebula::reset() noexcept {
    for(auto& c:capture) c.reset();
    for(auto& v:voices) v={};
    seed=42; previous[0]=previous[1]=wait=0; fresh=true; frozen=false;
}
void Nebula::process(std::span<float> l,std::span<float> r,Params p,bool bypass) noexcept {
    if(!sr || bypass) return;
    float length=sr*.001f*std::clamp(p.grain,20.f,1000.f);
    float density=std::clamp(p.density,1.f,16.f);
    for(std::size_t n=0;n<std::min(l.size(),r.size());++n) {
        float s=fresh?1.f:slew; fresh=false;
        mix+=s*(std::clamp(p.mix,0.f,100.f)*.01f-mix);
        feedback+=s*(std::clamp(p.feedback,0.f,85.f)*.01f-feedback);
        if(frozen!=(p.freeze>=.5f)) { frozen=!frozen; wait=0; }
        if(!frozen) {
            capture[0].push(l[n]+feedback*std::tanh(previous[0]));
            capture[1].push(r[n]+feedback*std::tanh(previous[1]));
        }
        if(--wait<=0) {
            for(auto& v:voices) if(v.pos>=v.length) {
                float pitch=std::clamp(p.pitch+random()*p.jitter,-24.f,24.f);
                v.speed=std::exp2(pitch/12);
                if(p.direction>=.5f && (p.direction<1.5f || random()<0)) v.speed=-v.speed;
                float delta=(frozen?0.f:1.f)-v.speed;
                float offset=std::max(0.f,p.position+p.spray*random())*.001f*sr;
                // Leave room for the entire trajectory, even at +24 st.
                v.age=1+.004f*sr+std::max(0.f,-delta*length)
                    +std::min(offset,5.992f*sr-std::abs(delta)*length-2);
                v.pan=random()*std::clamp(p.pan*.01f,0.f,1.f);
                v.length=int(length); v.pos=0; v.window=int(p.window+.5f);
                break;
            }
            wait=std::max(1.f,length/density);
        }
        float wet[2]{},weight=0;
        for(auto& v:voices) if(v.pos<v.length) {
            float t=float(v.pos++)/(v.length-1);
            float u=v.window==1?std::min(1.f,4*std::min(t,1-t)):
                    v.window==2?std::min(t/.08f,(1-t)/.92f):2*t;
            float w=.5f-.5f*std::cos(3.14159265f*u);
            // A freeze change can redirect a live reader toward a boundary.
            float edge=std::min(v.age-1,6*sr-v.age);
            if(edge<0) { v.pos=v.length; continue; }
            w*=std::min(1.f,edge/(.004f*sr));
            wet[0]+=w*std::sqrt(1-v.pan)*capture[0].read(v.age);
            wet[1]+=w*std::sqrt(1+v.pan)*capture[1].read(v.age);
            weight+=w;
            v.age+=(frozen?0.f:1.f)-v.speed;
        }
        float scale=1/std::max(1.f,weight);
        l[n]=std::lerp(l[n],previous[0]=wet[0]*scale,mix);
        r[n]=std::lerp(r[n],previous[1]=wet[1]*scale,mix);
    }
}
}
