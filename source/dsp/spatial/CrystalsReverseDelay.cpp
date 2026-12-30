#include "Spatial.h"
namespace spatial {
void CrystalsReverseDelay::prepare(double rate,int) {
    setup(rate);
    for(auto& c:channels) { c.line.prepare(5*sr); c.smear.prepare(.019f*sr); }
    reset();
}
void CrystalsReverseDelay::reset() noexcept {
    for(auto& c:channels) { c.line.reset(); c.smear.reset(); c.tone={}; }
    phase=0; fresh=true;
}
void CrystalsReverseDelay::process(std::span<float> l,std::span<float> r,Params p,bool bypass) noexcept {
    if(bypass || !sr) return;
    double duration=std::clamp(p.grain,80.f,1000.f)*.001*sr;
    double step[]{1+std::exp2(std::clamp(p.pitchA,-12.f,24.f)/12.0),
                  1+std::exp2(std::clamp(p.pitchB,-12.f,24.f)/12.0)};
    float lp=pole(std::clamp(p.lpf,1000.f,18000.f));
    for(std::size_t n=0;n<std::min(l.size(),r.size());++n) {
        float s=fresh?1.f:slew, wet[2], dry[]{l[n],r[n]};
        mix+=s*(std::clamp(p.mix,0.f,100.f)*.01f-mix);
        spread+=s*(std::clamp(p.spread,0.f,100.f)*.01f-spread);
        diffusion+=s*(std::clamp(p.diffusion,0.f,100.f)*.01f-diffusion);
        feedback+=s*(std::clamp(p.feedback,0.f,90.f)*.01f-feedback);
        float w=float(.5-.5*std::cos(6.283185307*phase));
        double next=phase+1/duration;
        for(int i=0;i<2;++i) {
            auto& c=channels[i];
            auto& a=c.grains[0]; auto& b=c.grains[1];
            if(fresh) { a={1,step[i]}; b={1+.5*duration*step[i],step[i]}; }
            // Integrate the input crossed during one output sample. At +12
            // and +24 this covers every other/fourth sample gap exactly.
            auto read=[&](const Grain& g) {
                double speed=g.step-1;
                int count=int(std::ceil(speed));
                float sum=0;
                for(int j=0;j<count;++j)
                    sum+=c.line.read(float(g.age+j*speed/count));
                return sum/count;
            };
            float y=std::lerp(read(b),read(a),w);
            // Age grows one sample faster than reverse speed as the writer advances.
            a.age+=a.step; b.age+=b.step;
            if(next>=1) a={1,step[i]};
            if(phase<.5 && next>=.5) b={1,step[i]};
            float z=c.smear.read(float(int(sr*(i?.0187f:.0131f))))-.6f*y;
            c.smear.push(y+.6f*z);
            wet[i]=c.tone.tick(std::lerp(y,z,diffusion),lp);
            c.line.push(dry[i]+feedback*std::tanh(wet[i]));
        }
        float mid=.5f*(wet[0]+wet[1]);
        const float duckGain=duck.tick(l[n],r[n]);
        l[n]=std::lerp(l[n],duckGain*std::lerp(mid,wet[0],spread),mix);
        r[n]=std::lerp(r[n],duckGain*std::lerp(mid,wet[1],spread),mix);
        phase=next>=1?next-1:next;
        fresh=false;
    }
}
}
