#pragma once
#include "PowerAmpTables.h"
#include "Forge6L6.h"
#include <span>
#include <numbers>

namespace rigx {
class PowerAmp {
public:
    struct Params {
        float tube=1,wiring=0,split=0,drive=6,bias=50,sag=35,nfb=45,
              presence=40,depth=35,load=0,output=-3;
    };
    static constexpr int getLatencySamples() noexcept { return 16; }
    void prepare(double rate,int) {
        static const forge::Tables shared;
        tables=&shared;
        static const forge::SixL6Table loaded;
        model=&loaded;
        // Maintain at least 352.8 kHz internally at supported host rates.
        factor=rate<88200?8:4;
        rate6.prepare(factor*rate);
        constexpr double pi=std::numbers::pi;
        auto pole=[&](double hz){return float(1-std::exp(-2*pi*hz/(4*rate)));};
        low=pole(135); high=pole(3200);
        // Prewarp the shunted voice-coil corner at the internal sample rate.
        const double coilG=std::tan(pi*4200/(4*rate));
        rise=float(coilG/(1+coilG));
        dc=pole(12); magnetic=pole(52); attack=pole(16); release=pole(2);
        smooth=float(1-std::exp(-1/(rate*.004)));
        g=float(std::tan(pi*92/(4*rate)));
        norm=1/(1+g*(g+.6f));
        double sum=0;
        for(int i=0;i<=64;i++) {
            double n=i-32;
            double w=.42+.5*std::cos(pi*n/32)+.08*std::cos(pi*n/16);
            fir[i]=float(w*(n==0?.231:std::sin(.231*pi*n)/(pi*n)));
            sum+=fir[i];
        }
        for(auto& h:fir) h/=float(sum);
        // Symmetric FIRs (16 * factor + 1 taps) keep the 16-frame round trip. The windowed
        // polynomial rolls off the coil rise in physical Hz. At lower rates
        // both sections precede the nonlinearity to limit folded products.
        // At higher rates split them to stay within eight host samples per side.
        double shape=.304-.001*std::clamp(96000/rate-1.,0.,1.);
        const bool cascade=rate<=96000;
        const double spacing=std::min(rate/192000.,1.);
        double section[65]{},combined[129]{};
        for(int i=0;i<=64;++i) {
            double t=(i-32)*pi/32;
            section[i]=.5*(1+std::cos(t))*(1-shape*t*t);
        }
        if(cascade)
            for(int i=0;i<=64;++i)
                for(int j=0;j<=64;++j) combined[i+j]+=section[i]*section[j];
        auto lp=[&](double x) {
            if(std::abs(x)>32) return 0.;
            double w=.54+.46*std::cos(pi*x/32);
            return w*(x==0?.231:std::sin(.231*pi*x)/(pi*x));
        };
        const int radius=cascade?64:32;
        const auto* kernel=cascade?combined:section;
        for(int i=0;i<=16*factor;++i) {
            double n=i*4./factor-32,value=0;
            for(int j=-radius;j<=radius;++j)
                value+=kernel[j+radius]*lp(n-j*spacing);
            up6[i]=float(value);
            down6[i]=float(cascade?lp(n):value);
        }
        for(auto* h:{up6,down6}) {
            double total=0;
            for(int i=0;i<=16*factor;++i) total+=h[i];
            for(int i=0;i<=16*factor;++i) h[i]/=float(total);
        }
        reset();
    }
    void reset() noexcept { channels={}; first=true; }
    void process(std::span<float> left,std::span<float> right,Params p) noexcept {
        auto limit=[](float x,float a,float b){return std::isfinite(x)?std::clamp(x,a,b):a;};
        auto pct=[&](float x){return limit(x,0,100)*.01f;};
        auto select=[&](float x){return float(limit(x,0,1)>=.5f);};
        Params target{0,select(p.wiring),select(p.split),std::pow(10.f,limit(p.drive,-12,30)/20),
            pct(p.bias),pct(p.sag),pct(p.nfb),pct(p.presence),pct(p.depth),select(p.load),
            std::pow(10.f,limit(p.output,-24,12)/20)};
        int tube=int(limit(p.tube,0,3)+.5f);
        for(size_t i=0;i<std::min(left.size(),right.size());++i) {
            auto ramp=[&](float& x,float v){
                x=first || std::abs(v-x)<1.e-5f?v:x+smooth*(v-x);
            };
            for(int t=0;t<4;t++) ramp(weights[t],float(t==tube));
            constexpr float Params::* fields[]={&Params::wiring,&Params::split,&Params::drive,
                &Params::bias,&Params::sag,&Params::nfb,&Params::presence,&Params::depth,
                &Params::load,&Params::output};
            for(auto f:fields) ramp(a.*f,target.*f);
            first=false;
            const float mix=weights[1]*(1-a.wiring)*(1-a.split);
            left[i]=sample(channels[0],left[i],mix);
            right[i]=sample(channels[1],right[i],mix);
        }
    }
private:
    friend struct PowerAmpProbe; // Offline access to isolated load and supply states.
    struct LegacyState {
        float plate=0,screen=0,feedback=0,previous=0,bass=0,treble=0,flux=0,remanence=0,
              offset=0,bp=0,lp=0,coil=0;
    };
    struct State : LegacyState {
        forge::SixL6State valve;
        float input[32]{},out[128]{},valveOut[256]{};
        int wr=0,pos=0,valvePos=0;
        bool loadedOnly=false,legacyOnly=false;
    };
    std::array<State,2> channels{};
    const forge::Tables* tables=nullptr;
    const forge::SixL6Table* model=nullptr;
    forge::SixL6Rate rate6{};
    Params a;
    bool first=true;
    int factor=4;
    float weights[4]{},fir[65]{},up6[129]{},down6[129]{},low{},high{},rise{},dc{},magnetic{},attack{},release{},smooth{},g{},norm{};
    static float sat(float x) noexcept {return x/std::sqrt(1+x*x);}
    float legacy(State& s,float x) const noexcept {
        // The triode screen/plate coupling can sustain a period-two limit cycle.
        // Average consecutive 4x returns in triode mode to reject that component.
        // Use the same voltage for both legs and the feedback shelves.
        const float returned=s.feedback+.5f*a.wiring*(s.previous-s.feedback);
        s.previous=s.feedback;
        s.bass+=low*(returned-s.bass);
        s.treble+=high*(returned-s.treble);
        float fb=returned-.8f*(a.depth*s.bass+a.presence*(returned-s.treble));
        float v=x*a.drive-.23f*a.nfb*fb;
        float b=.025f+.265f*a.bias;
        float rail=1-.43f*a.sag*s.plate;
        auto branch=[&](float signal,float polarity){
            float plate=std::clamp(rail-.42f*polarity*returned,.04f,1.95f);
            float screen=1-.52f*a.sag*s.screen;
            screen+=a.wiring*(.96f*plate-screen);
            float grid=b+signal+.36f*(screen-1);
            forge::Current cur{};
            for(int t=0;t<4;t++) if(weights[t]>0) {
                auto c=tables->read(t,grid,plate);
                cur.plate+=weights[t]*c.plate;
                cur.screen+=weights[t]*c.screen;
            }
            return cur;
        };
        auto plus=branch(sat(v*(1-.17f*a.split)),1);
        auto minus=branch(sat(-v*(.97f-.29f*a.split)),-1);
        auto envelope=[&](float& state,float draw){
            draw=std::clamp(draw,0.f,1.f);
            state+=(draw-state)*(draw>state?attack:release);
        };
        envelope(s.plate,plus.plate+minus.plate+a.wiring*(plus.screen+minus.screen));
        envelope(s.screen,(1-a.wiring)*5*(plus.screen+minus.screen));
        float current=plus.plate-minus.plate+a.wiring*(plus.screen-minus.screen);
        // DC blocking and leaky flux with a play operator for magnetic memory.
        s.flux+=magnetic*(current-s.flux);
        s.remanence=std::clamp(s.remanence,s.flux-.045f,s.flux+.045f);
        float core=sat(1.22f*current-.32f*s.flux-.13f*s.remanence);
        s.offset+=dc*(core-s.offset);
        core-=s.offset;
        return applyLoad(s,core);
    }
    float applyLoad(State& s,float core) const noexcept {
        // Bilinear resonant bandpass and bounded inductive shelf.
        float band=(s.bp+g*(core-s.lp))*norm;
        float lp=s.lp+g*band;
        s.bp=2*band-s.bp;
        s.lp=2*lp-s.lp;
        const float step=rise*(core-s.coil);
        const float coilLow=s.coil+step;
        s.coil=coilLow+step;
        s.feedback=core+(1-a.load)*(.25f*band+.22f*(core-coilLow));
        return s.feedback;
    }
    // Keep independent decimation histories so switching tube families
    // never reinterprets samples at a different internal rate.
    template<int F,bool valve>
    float render(State& s) const noexcept {
        auto* upFilter=valve?up6:fir;
        auto* downFilter=valve?down6:fir;
        auto* history=valve?s.valveOut:s.out;
        auto& pos=valve?s.valvePos:s.pos;
        constexpr int mask=valve?255:127;
        float y=0;
        for(int phase=0;phase<F;++phase) {
            float up=0;
            for(int k=phase;k<=16*F;k+=F) up+=upFilter[k]*s.input[(s.wr+32-k/F)&31];
            if constexpr(valve) history[pos]=s.valve.tick(F*up,a,rate6,*model);
            else history[pos]=legacy(s,4*up);
            if(phase==0)
                for(int k=0;k<=16*F;++k) y+=downFilter[k]*history[(pos+mask+1-k)&mask];
            pos=(pos+1)&mask;
        }
        return y;
    }
    float sample(State& s,float x,float mix) const noexcept {
        s.input[s.wr]=std::isfinite(x)?std::clamp(x,-32.f,32.f):0.f;
        float y=0;
        if(mix>0) {
            y=mix*(factor==8?render<8,true>(s):render<4,true>(s));
            s.legacyOnly=false;
        } else if(!s.legacyOnly) {
            s.valve={};
            std::fill_n(s.valveOut,256,0.f);
            s.legacyOnly=true;
        }
        if(mix<1) {
            y+=(1-mix)*render<4,false>(s);
            s.loadedOnly=false;
        } else if(!s.loadedOnly) {
            static_cast<LegacyState&>(s)={};
            std::fill_n(s.out,128,0.f);
            s.loadedOnly=true;
        }
        s.wr=(s.wr+1)&31;
        return y*a.output;
    }
};
}
