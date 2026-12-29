#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace rigx {
class Patina {
public:
    // Same order as the PATINA automation bank in SpatialControls.h.
    using Params = std::array<float,25>;
    float hostBpm = 0;
    int getLatencySamples() const noexcept { return 0; }

private:
    using Frame = std::array<float,2>;
    struct Line {
        std::vector<Frame> data;
        int head=0, valid=0;
        void init(int n) { data.resize(n); }
        void clear() { head=valid=0; }
        void push(Frame x) {
            data[head]=x;
            if(++head==int(data.size())) head=0;
            if(valid<int(data.size())) ++valid;
        }
        float read(int ch,float delay) const {
            delay=std::max(1.f,delay);
            int d=int(delay);
            if(d>valid) return 0;
            int a=head-d;
            if(a<0) a+=int(data.size());
            int b=a?a-1:int(data.size())-1;
            return std::lerp(data[a][ch],d<valid?data[b][ch]:0.f,delay-d);
        }
    } motion,echo,tape,history,comb[4];

    struct State {
        Frame colour{},tone{},band{},filtered{},held{},damping{},phaser[4]{};
        float env=0,swell=0,lfo=0,wow=0,fast=0,grain=0,shift=0,pitch=0;
        float wander=0,target=0,skip=0,gate=1,click=0;
        int randomClock=0,crushClock=0,skipClock=0;
        int loop=0,pos=0,tapSamples=0,gestureClock=0,length=0,cursor=0;
        float tapped=0,manual=0;
        bool first=true,tap=false;
        int gesture=0,order=-1;
        std::array<int,4> path{};
        uint32_t seed=1234567;
        Params smooth{};
    } s;
    float sr=48000, slew=0;
    std::vector<Params> gestures;
    static constexpr float tau=6.283185307f;
    static float wave(float phase) { return std::sin(tau*phase); }
    static void advance(float& phase,float increment) {
        phase+=increment;
        phase-=std::floor(phase);
    }
    float random() {
        s.seed=1664525u*s.seed+1013904223u;
        return float(s.seed>>8)/16777216.f;
    }
    static float grainPair(const Line& line,int ch,float phase,float size,float base) {
        float other=phase<.5f?phase+.5f:phase-.5f;
        float weight=.5f-.5f*std::cos(tau*phase);
        return std::lerp(line.read(ch,base+other*size),line.read(ch,base+phase*size),weight);
    }
    void character(Frame& x,int mode,const Params& p) {
        float gain=p[1],tone=p[2];
        float peak=std::max(std::abs(x[0]),std::abs(x[1]));
        s.env+=(peak-s.env)*std::min(1.f,(peak>s.env?600.f:16.f)/sr);
        float target=s.env>.008f?1.f:0.f;
        s.swell+=(target-s.swell)*(target?3.f/(.03f+gain):55.f)/sr;
        for(int c=0;c<2;++c) {
            float y=x[c];
            if(mode==1) y=.6f*std::tanh(y*(1.6f+14*gain));
            if(mode==2) y=std::tanh(y*(1+3*gain)/(1+gain*2*s.env));
            if(mode==3) y=.48f*std::clamp(y*(4+100*gain),-1.f,1.f);
            if(mode==4) {
                float f=std::min(.65f,(700+17000*tone)/sr);
                s.filtered[c]+=f*s.band[c];
                s.band[c]+=f*(y-s.filtered[c]-.26f*s.band[c]);
                y=.55f*std::tanh((y+s.band[c])*(1+9*gain));
            }
            if(mode==5) y*=s.swell;
            s.tone[c]+=std::min(1.f,(1800+46000*tone*tone)/sr)*(y-s.tone[c]);
            x[c]=std::lerp(x[c],s.tone[c],p[3]);
        }
    }
    void modulate(Frame& x,int mode,const Params& p,float rate) {
        advance(s.lfo,rate/sr);
        motion.push(x);
        advance(s.pitch,(1-std::exp2((p[5]-.5f)*2))/(.065f*sr));
        for(int c=0;c<2;++c) {
            float phase=s.lfo+c*.25f*p[7], v=wave(phase), depth=p[6];
            float y=x[c];
            if(mode==1) y=motion.read(c,1+sr*.003f*depth*(1+v));
            if(mode==2) y=std::lerp(y,motion.read(c,sr*(.013f+.005f*v)),.55f*depth);
            if(mode==3) {
                float a=.72f+.22f*v;
                for(auto& stage:s.phaser) {
                    float z=stage[c]-a*y;
                    stage[c]=y+a*z;
                    y=z;
                }
                y=std::lerp(x[c],y,.5f*depth);
            }
            if(mode==4) y*=1-depth*.5f*(1+v);
            if(mode==5) {
                phase=s.pitch+c*.25f*p[7];
                phase-=std::floor(phase);
                y=std::lerp(y,grainPair(motion,c,phase,.065f*sr,1),depth);
            }
            x[c]=y;
        }
    }
    void space(Frame& x,int mode,const Params& p,float seconds) {
        Frame wet{},feedback{};
        float time=sr*seconds, decay=.12f+.75f*p[10];
        if(mode<=2) {
            advance(s.grain,1/time);
            for(int c=0;c<2;++c)
                wet[c]=mode==1?echo.read(c,time):grainPair(echo,c,s.grain,2*time,1);
        } else {
            // Four damped delay lines with orthogonal feedback mixing.
            constexpr float times[]={.0297f,.0371f,.0411f,.0437f};
            Frame taps[4]{};
            for(int i=0;i<4;++i)
                for(int c=0;c<2;++c) {
                    taps[i][c]=comb[i].read(c,(times[i]+c*.0013f)*sr*(.45f+seconds));
                    wet[c]+=.25f*taps[i][c];
                }
            advance(s.shift,-1/(.065f*sr));
            for(int i=0;i<4;++i) {
                Frame feed{};
                for(int c=0;c<2;++c) {
                    float shimmer=mode==4?.3f*grainPair(echo,c,s.shift,.065f*sr,1):0;
                    float diffuse=taps[i][c]-2*wet[c];
                    feed[c]=std::tanh(x[c]+shimmer+decay*diffuse);
                    if(mode==5) feed[c]=std::tanh(x[c]-.64f*decay*taps[i][c]);
                }
                comb[i].push(feed);
            }
        }
        for(int c=0;c<2;++c) {
            s.damping[c]+=.55f*(wet[c]-s.damping[c]);
            feedback[c]=mode<=2?std::tanh(x[c]+decay*s.damping[c]):s.damping[c];
            x[c]=std::lerp(x[c],wet[c],p[11]);
        }
        echo.push(feedback);
    }
    void texture(Frame& x,int mode,const Params& p) {
        float wear=.7f*p[13]+.3f*p[18], flutter=p[14];
        advance(s.wow,(.56f+.25f*s.wander)/sr);
        advance(s.fast,6.8f/sr);
        tape.push(x);
        if(--s.skipClock<=0) {
            s.skipClock=int(sr*(.045f+.18f*random()));
            s.skip=random()<wear?.03f+random()*.26f:0;
        }
        s.gate+=slew*((s.skip>0?.06f:1.f)-s.gate);
        if(--s.crushClock<=0) {
            s.crushClock=1+int(24*flutter);
            float steps=std::exp2(13-10*wear);
            for(int c=0;c<2;++c) s.held[c]=std::round(x[c]*steps)/steps;
        }
        s.click*=.82f;
        if(mode==2 && random()<wear*32/sr) s.click=(random()-.5f)*.14f;
        float wobble=flutter*(wave(s.wow)+.14f*wave(s.fast)+.25f*s.wander);
        for(int c=0;c<2;++c) {
            float delay=.003f+.0018f*wobble;
            if(mode==5) delay*=3;
            float y=tape.read(c,delay*sr);
            if(mode==3) y=s.held[c];
            if(mode==4) y=std::lerp(tape.read(c,std::max(1.f,s.skip*sr*(1+.3f*flutter))),x[c],s.gate);
            if(mode==5) y*=s.gate;
            if(mode==2) y+=s.click;
            if(mode!=3 && mode!=4) {
                y=std::tanh(y*(1+2*wear))/(1+wear);
                s.colour[c]+=std::min(1.f,(48000-44500*wear)/sr)*(y-s.colour[c]);
                y=s.colour[c];
            }
            x[c]=std::lerp(x[c],y,p[15]);
        }
    }
public:
    void prepare(double rate,int) {
        sr=float(rate);
        slew=1-std::exp(-200/sr);
        motion.init(int(sr*.1f)+4);
        echo.init(int(sr*3)+4);
        for(auto& line:comb) line.init(int(.1f*sr)+4);
        tape.init(int(.5f*sr)+4);
        history.init(int(4*sr)+4);
        gestures.resize(1600);
        reset();
    }
    void reset() noexcept {
        s=State{};
        motion.clear(); echo.clear(); tape.clear(); history.clear();
        for(auto& line:comb) line.clear();
    }
    void process(std::span<float> left,std::span<float> right,Params p) noexcept {
        for(int j:{1,2,3,5,6,7,9,10,11,13,14,15,17,18,19}) p[j]*=.01f;
        int order=int(p[16]+.5f);
        if(order!=s.order) {
            s.path={0,1,2,3};
            for(int i=0;i<order;++i) std::next_permutation(s.path.begin(),s.path.end());
            s.order=order;
        }
        if(s.manual!=p[20]) { s.manual=p[20]; s.tapped=0; }
        if(s.tap!=(p[22]>.5f)) {
            if(s.tapSamples>=sr*.25f && s.tapSamples<=sr*1.5f)
                s.tapped=60*sr/s.tapSamples;
            s.tapSamples=1;
            s.tap=!s.tap;
        }
        float bpm=p[21]>1.5f && hostBpm>0?hostBpm:s.tapped?s.tapped:p[20];
        float beat=60/std::clamp(bpm,40.f,240.f);
        bool sync=p[21]>.5f;
        int gesture=int(p[23]+.5f);
        if(gesture!=s.gesture) {
            s.gesture=gesture; s.cursor=0; s.gestureClock=gesture==2?int(sr*.01f):0;
            if(gesture==1) s.length=0;
        }
        for(size_t i=0;i<left.size();++i) {
            if(s.tapSamples && s.tapSamples<int(2*sr)) ++s.tapSamples;
            if(--s.gestureClock<=0) {
                s.gestureClock=int(sr*.01f);
                if(gesture==1 && s.length<int(gestures.size())) gestures[s.length++]=p;
                if(gesture==2 && s.length) s.cursor=(s.cursor+1)%s.length;
            }
            const auto& target=gesture==2 && s.length?gestures[s.cursor]:p;
            auto& q=s.smooth;
            if(s.first) { q=target; s.first=false; }
            for(int j:{1,2,3,5,6,7,9,10,11,13,14,15,17,18,19})
                q[j]+=slew*(target[j]-q[j]);
            if(--s.randomClock<=0) { s.randomClock=int(.35f*sr); s.target=2*random()-1; }
            s.wander+=(s.target-s.wander)*9/sr;
            float drift=1+.16f*q[17]*s.wander;
            float hz=sync?std::exp2(std::round(5*q[5])-2)/beat:(.1f+8*q[5]*q[5])*drift;
            float seconds=sync?beat*std::exp2(std::round(3*q[9])-3):(.055f+.85f*q[9])*drift;
            Frame dry{left[i],right[i]}, x=dry;
            if(p[24]>.5f && (s.loop || history.valid>=int(sr*.05f))) {
                if(!s.loop) s.loop=std::min(history.valid,int(sr*std::min(4.f,4*beat)));
                // Short fades keep an arbitrary loop boundary from clicking.
                int edge=std::min(s.pos,s.loop-1-s.pos);
                float fade=std::min(1.f,edge/(.003f*sr));
                for(int c=0;c<2;++c) x[c]=fade*history.read(c,float(s.loop-s.pos));
                if(++s.pos==s.loop) s.pos=0;
            } else {
                s.loop=s.pos=0;
                history.push(x);
            }
            for(int j:s.path) {
                int mode=int(p[j*4]+.5f);
                if(!mode) continue;
                switch(j) {
                    case 0: character(x,mode,q); break;
                    case 1: modulate(x,mode,q,hz); break;
                    case 2: space(x,mode,q,seconds); break;
                    case 3: texture(x,mode,q); break;
                }
            }
            left[i]=std::lerp(dry[0],x[0],q[19]);
            right[i]=std::lerp(dry[1],x[1],q[19]);
        }
    }
};
}
