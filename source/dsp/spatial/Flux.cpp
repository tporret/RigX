#include "Performance.h"
namespace spatial {
void Flux::reset() noexcept {
    channel[0]=channel[1]={}; env={}; phase=0; fresh=true;
}
void Flux::process(std::span<float> l,std::span<float> r,Params p,bool bypass) noexcept {
    if(!sr || bypass) return;
    auto coeff=[&](float ms){ return 1-std::exp(-1000.f/(sr*std::max(.5f,ms))); };
    float attack=coeff(p.attack), release=coeff(p.release);
    float boost=std::pow(10.f,std::clamp(p.drive,0.f,30.f)/20);
    for(std::size_t n=0;n<std::min(l.size(),r.size());++n) {
        float s=fresh?1.f:slew;
        auto smooth=[s](float& x,float v){ x+=s*(v-x); };
        smooth(cut,std::clamp(p.cutoff,30.f,16000.f));
        smooth(q,std::clamp(p.resonance,.5f,12.f));
        smooth(mix,std::clamp(p.mix*.01f,0.f,1.f));
        smooth(drive,boost);
        smooth(amount,p.envelope); smooth(expression,p.expression); smooth(depth,p.depth);
        fresh=false;
        float peak=std::max(std::abs(l[n]),std::abs(r[n]));
        float follower=env.tick(peak,peak>env.z?attack:release);
        float octaves=expression+amount*std::min(1.f,2*follower)+depth*std::sin(6.2831853f*phase);
        phase+=std::clamp(p.rate,.05f,20.f)/sr;
        phase-=std::floor(phase);
        float hz=std::clamp(cut*std::exp2(octaves),20.f,sr*.45f);
        // Topology-preserving state variable filter. One linked modulation
        // signal drives two independent integrators per stereo channel.
        float g=std::tan(3.14159265f*hz/sr), k=1/q, inv=1/(1+g*(g+k));
        for(int i=0;i<2;++i) {
            auto& x=i?r[n]:l[n];
            auto& st=channel[i];
            float v=x*drive;
            if(p.driveType<.5f) v=std::tanh(v);
            else if(p.driveType<1.5f) v=v/std::sqrt(1+v*v);
            else v=std::tanh(v+.25f)-.24491866f;
            v=std::lerp(x,v,std::min(1.f,drive-1));
            float bp=(st.a+g*(v-st.b))*inv;
            float lp=st.b+g*bp;
            st.a=2*bp-st.a; st.b=2*lp-st.b;
            if(std::abs(st.a)<1.e-24f) st.a=0;
            if(std::abs(st.b)<1.e-24f) st.b=0;
            float notch=v-k*bp;
            float wet=p.mode<.5f?lp:p.mode<1.5f?notch-lp:p.mode<2.5f?bp*k:notch;
            x=std::lerp(x,wet,mix);
        }
    }
}
}
