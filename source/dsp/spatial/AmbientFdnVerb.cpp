#include "Spatial.h"
namespace spatial {
namespace {
constexpr float lengths[]{.0311f,.0377f,.0439f,.0523f,.0617f,.0731f,.0839f,.0971f};
constexpr float scatter[]{.0047f,.0083f,.0127f};
}
void AmbientFdnVerb::prepare(double rate,int) {
    setup(rate);
    for(int i=0;i<8;++i) line[i].prepare(sr*(2*lengths[i]+.003f));
    for(int c=0;c<2;++c) {
        pre[c].prepare(.25f*sr);
        for(int j=0;j<3;++j) diffuser[c][j].prepare(scatter[j]*sr);
    }
    reset();
}
void AmbientFdnVerb::reset() noexcept {
    for(int i=0;i<8;++i) {
        line[i].reset(); low[i]={}; bass[i]={};
    }
    for(auto& d:pre) d.reset();
    for(auto& bank:diffuser) for(auto& d:bank) d.reset();
    phase=0; fresh=true;
}
void AmbientFdnVerb::process(std::span<float> l,std::span<float> r,Params p,bool bypass) noexcept {
    if(bypass || !sr) return;
    const bool hold=p.freeze>=.5f;
    const float gravity=std::clamp(p.size,.2f,2.f);
    const float lp=pole(std::clamp(p.lpf,1000.f,18000.f)), hp=pole(std::clamp(p.hpf,20.f,1000.f));
    const float k=.72f*std::clamp(p.diffusion*.01f,0.f,1.f);
    float target[8];
    for(int i=0;i<8;++i)
        target[i]=std::min(.9999f,std::exp(-6.907755f*lengths[i]*gravity/std::clamp(p.decay,.5f,60.f)));
    for(std::size_t n=0;n<std::min(l.size(),r.size());++n) {
        float s=fresh?1.f:slew;
        mix+=s*(std::clamp(p.mix*.01f,0.f,1.f)-mix);
        if(!hold || fresh) size+=s*(gravity-size);
        if(!hold || fresh) depth+=s*(std::clamp(p.depth,0.f,100.f)*.00002f*sr-depth);
        predelay+=s*(std::clamp(p.preDelay,0.f,250.f)*.001f*sr-predelay);
        float x[]{l[n],r[n]};
        for(int c=0;c<2;++c) {
            pre[c].push(hold?0:x[c]);
            x[c]=pre[c].read(1+predelay);
            for(int j=0;j<3;++j) {
                auto& d=diffuser[c][j];
                float y=d.read(float(int(sr*scatter[j])))-k*x[c];
                d.push(x[c]+k*y);
                x[c]=y;
            }
        }
        float v[8], sum=0, wet[2]{};
        for(int i=0;i<8;++i) {
            float age=sr*lengths[i]*size+depth*float(std::sin(phase+i*2.4));
            // Fixed integer taps make the frozen network lossless.
            v[i]=line[i].read(hold?std::round(age):age);
            wet[i%2]+=(i&2?-.5f:.5f)*v[i];
            sum+=v[i];
        }
        for(int i=0;i<8;++i) {
            gain[i]+=s*(target[i]-gain[i]);
            // Orthogonal Householder reflection followed by cyclic permutation.
            float y=v[(i+1)%8]-.25f*sum;
            float filtered=low[i].tick(y-bass[i].tick(y,hp),lp);
            line[i].push(hold?y:gain[i]*filtered+(i&4?-.42f:.42f)*x[i%2]);
        }
        const float duckGain=duck.tick(l[n],r[n]);
        l[n]=std::lerp(l[n],duckGain*std::tanh(wet[0]),mix);
        r[n]=std::lerp(r[n],duckGain*std::tanh(wet[1]),mix);
        if(!hold) phase+=6.283185307*std::clamp(p.rate,.05f,5.f)/sr;
        if(phase>=6.283185307) phase-=6.283185307;
        fresh=false;
    }
}
}
