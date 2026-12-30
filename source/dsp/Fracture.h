#pragma once
#include "FractureDisplay.h"
#include "spatial/Spatial.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <span>
#include <cstdint>

namespace rigx {
class Fracture {
public:
    Undertow duck;
    using Params=std::array<float,20>;
    FractureDisplay* display=nullptr;
    float hostBpm=0;
    int getLatencySamples() const noexcept { return 0; }
private:
    using Frame=std::array<float,2>;
    struct Grain {
        double cursor=0;
        float speed=1,pan=0;
        int age=0,length=0;
    };
    struct State {
        Grain grains[16]{};
        int head=0,valid=0,step=0,mode=-1,bin=-1,heard=0;
        int length=0,play=0,command=0,transport=0;
        float peak=0,phase=0,mix=0,level=0,filter=0,bloom=0;
        double countdown=0;
        bool fresh=true;
        Frame low{},feedback{};
        uint32_t seed=71823;
    } s;
    std::unique_ptr<Frame[]> history,phrase;
    spatial::AmbientFdnVerb verb;
    int capacity=0,limit=0;
    float sr=48000,slew=0;
    static constexpr float tau=6.283185307f;
    float random() {
        s.seed=1664525u*s.seed+1013904223u;
        return float(s.seed>>8)/16777216.f;
    }
    void write(Frame input,float feedback) {
        if(!s.heard && std::max(std::abs(input[0]),std::abs(input[1]))>1.e-5f) s.heard=1;
        if(s.heard && s.heard<capacity) ++s.heard;
        for(int c=0;c<2;++c)
            history[s.head][c]=input[c]+feedback*std::tanh(s.feedback[c]);
        if(display) {
            int bin=int(int64_t(s.head)*96/capacity);
            if(bin!=s.bin) { if(s.bin>=0) display->peaks[s.bin]=s.peak; s.peak=0; s.bin=bin; }
            s.peak=std::max({s.peak,std::abs(input[0]),std::abs(input[1])});
        }
        if(++s.head==capacity) s.head=0;
        if(s.valid<capacity) ++s.valid;
    }
    void spawn(const Params& p,int mode,float interval,bool held) {
        Grain* v=nullptr;
        for(auto& g:s.grains) if(g.age>=g.length) { v=&g; break; }
        if(!v || s.valid<8) return;
        float length=p[1]*.001f*sr;
        float spread=p[4]*.01f;
        float back=p[3]*.001f*sr;
        float pitch=p[5], pan=2*random()-1;
        bool reverse=p[13]>=.5f;
        constexpr int arp[]={0,4,7,12,7,4};
        float jitter=2*random()-1;
        switch(mode) {
            case 0: back+=interval*((s.step*3)%7); length=std::min(length,interval*1.5f); break;
            case 1: pitch+=jitter*spread*.6f; length*=1.35f; break;
            case 2: pitch+=5*(s.step%4); back+=interval*(s.step%4); break;
            case 3: length=std::min(length,interval*.55f); pitch+=(s.step%2?12:-12); break;
            case 4: pan=std::sin(s.step*tau/12); back+=sr*(.5f+.45f*pan); break;
            case 5: length*=2; pitch+=s.step%3==0?12:0; break;
            case 6: reverse^=random()<.5f; length*=.15f+.85f*random(); pitch+=std::round(12*jitter); break;
            case 7: pitch+=float(arp[s.step%6]); length=std::min(length,interval*1.25f); break;
            case 8: reverse=!reverse; break;
            case 9: pitch+=jitter*.7f; length*=.6f; break;
            case 10: pitch+=jitter*.07f; break;
        }
        back+=spread*sr*jitter;
        float speed=std::exp2(std::clamp(pitch,-36.f,36.f)/12);
        if(reverse) speed=-speed;
        // Leave room for fast readers to avoid overtaking the write head.
        length=std::clamp(length,.008f*sr,2.4f*sr);
        float margin=std::max(0.f,speed-(held?0.f:1.f))*length;
        float oldest=float(s.valid)-2-std::max(0.f,(held?0.f:1.f)-speed)*length;
        float delay=std::clamp(back,2+margin,std::max(2+margin,oldest));
        delay=std::min(delay,float(s.valid-2));
        double at=s.head-double(delay);
        if(at<0) at+=capacity;
        *v={at,speed,pan*p[6]*.01f,0,int(length)};
        s.step=(s.step+1)%2520;
    }
    Frame grains(float wobble,bool held) {
        Frame sum{};
        float weight=0;
        for(auto& g:s.grains) {
            if(g.age>=g.length) continue;
            double lag=s.head-g.cursor;
            if(lag<0) lag+=capacity;
            if(lag<1 || lag>s.valid || (s.valid<capacity && g.cursor>=s.valid-1)) {
                g.age=g.length; continue;
            }
            int a=int(g.cursor), b=a+1==capacity?0:a+1;
            float frac=float(g.cursor-a);
            float env=.5f-.5f*std::cos(tau*g.age/g.length);
            float nearHead=float(lag-1);
            float nearEnd=float(s.valid-lag);
            if(g.speed>(held?0.f:1.f)) env*=std::min(1.f,nearHead/128);
            else env*=std::min(1.f,nearEnd/128);
            for(int c=0;c<2;++c)
                sum[c]+=env*std::min(1.f,1+(c?g.pan:-g.pan))*
                    std::lerp(history[a][c],history[b][c],frac);
            weight+=env;
            ++g.age;
            g.cursor+=g.speed*wobble;
            if(g.cursor<0) g.cursor+=capacity;
            if(g.cursor>=capacity) g.cursor-=capacity;
        }
        float scale=1/std::max(1.f,weight);
        for(float& y:sum) y*=scale;
        return sum;
    }
    void transport(int cmd) {
        if(cmd==s.command) return;
        s.command=cmd;
        if(!((cmd==2 || cmd==3) && s.transport>=2)) s.play=0;
        if(cmd==1 || cmd==4) s.length=0;
        s.transport=cmd==1?1:(cmd==2 || cmd==3) && s.length?cmd:0;
    }
    Frame loop(Frame live) {
        if(s.transport==1) {
            phrase[s.length++]=live;
            if(s.length==limit) s.transport=2;
        } else if(s.transport>=2) {
            auto& track=phrase[s.play];
            float edge=std::min(1.f,std::min(s.play,s.length-1-s.play)/(.002f*sr));
            for(int c=0;c<2;++c) {
                float old=track[c];
                if(s.transport==3) track[c]=std::tanh(.96f*old+live[c]);
                live[c]+=s.level*edge*old;
            }
            if(++s.play==s.length) s.play=0;
        }
        return live;
    }
public:
    void prepare(double rate,int block) {
        sr=float(rate); slew=1-std::exp(-180/sr);
        capacity=int(32*sr); limit=int(60*sr);
        history=std::make_unique_for_overwrite<Frame[]>(capacity);
        phrase=std::make_unique_for_overwrite<Frame[]>(limit);
        verb.prepare(rate,block);
        reset();
    }
    void reset() noexcept {
        s=State{};
        verb.reset();
        if(display) {
            for(auto& x:display->peaks) x=0;
            for(auto& x:display->voices) x=-1;
            display->seconds=0; display->transport=0; display->head=0;
        }
    }
    void process(std::span<float> l,std::span<float> r,Params p) noexcept {
        if(!capacity) return;
        int mode=int(p[0]+.5f);
        if(s.mode!=mode) { s.mode=mode; s.step=0; s.countdown=0; }
        transport(int(p[18]+.5f));
        float bpm=p[15]>1.5f && hostBpm>0?hostBpm:p[16];
        constexpr float divisions[]={1,2,4,8,3};
        float interval=p[15]>.5f?sr*60/(std::clamp(bpm,40.f,240.f)*divisions[int(p[17]+.5f)])
                                  :sr/std::clamp(p[2],1.f,32.f);
        s.countdown=std::min(s.countdown,double(interval));
        bool freeze=mode==10 || p[12]>.5f;
        float bloom=mode==5 || p[14]>.5f?1.f:0.f;
        float filter=1-std::exp(-tau*p[9]*(mode==9?.32f:1.f)/sr);
        if(s.fresh) { s.mix=p[11]*.01f; s.level=p[19]*.01f; s.filter=filter; s.fresh=false; }
        spatial::AmbientFdnVerb::Params room;
        room.mix=std::min(90.f,p[10]+s.bloom*38);
        room.decay=3+12*s.bloom;
        constexpr int chunk=128;
        std::array<float,chunk> a{},b{};
        for(size_t start=0;start<l.size();start+=chunk) {
            size_t n=std::min<size_t>(chunk,l.size()-start);
            for(size_t i=0;i<n;++i) {
                bool held=freeze && s.heard>=int(.5f*sr);
                if(!held) write({l[start+i],r[start+i]},p[8]*.01f);
                if(--s.countdown<=0 && s.valid>=int(.025f*sr)) {
                    spawn(p,mode,interval,held);
                    s.countdown=interval*(mode==6?.35f+random():1.f);
                }
                s.phase+=.73f/sr;
                if(s.phase>=1) --s.phase;
                auto wet=grains(1+.00015f*p[7]*std::sin(tau*s.phase),held);
                s.filter+=slew*(filter-s.filter);
                s.bloom+=(bloom-s.bloom)*4/sr;
                for(int c=0;c<2;++c) {
                    s.low[c]+=s.filter*(wet[c]-s.low[c]);
                    s.feedback[c]=s.low[c];
                }
                a[i]=s.low[0]; b[i]=s.low[1];
            }
            verb.process({a.data(),n},{b.data(),n},room);
            for(size_t i=0;i<n;++i) {
                s.mix+=slew*(p[11]*.01f-s.mix);
                s.level+=slew*(p[19]*.01f-s.level);
                const float gain=duck.tick(l[start+i],r[start+i]);
                auto out=loop({std::lerp(l[start+i],gain*a[i],s.mix),std::lerp(r[start+i],gain*b[i],s.mix)});
                l[start+i]=out[0]; r[start+i]=out[1];
            }
        }
        if(display) {
            if(s.bin>=0) { display->peaks[s.bin]=s.peak; display->head=s.bin; }
            for(int i=0;i<16;++i) {
                auto& g=s.grains[i];
                display->voices[i]=g.age<g.length?float(g.cursor/capacity):-1.f;
            }
            display->transport=s.transport;
            display->seconds=float(s.transport==1?s.length:s.play)/sr;
        }
    }
};
}
