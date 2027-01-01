#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace rigx::forge {

// C3 in amperes and volts. Only used to construct the immutable H tables.
struct PairPoint {
    float volts, plate, screen;
    static PairPoint mix(PairPoint a,PairPoint b,float f) noexcept {
        return {a.volts+f*(b.volts-a.volts),a.plate+f*(b.plate-a.plate),
                a.screen+f*(b.screen-a.screen)};
    }
};

struct SixL6Table {
    // Full-primary port. 10 ohms limits the coil rise outside the guitar band.
    static constexpr float turns=28.722813f, copper=.30f+160.5f/825,
                           series=17.44f+copper, resistance=825*series;
    static constexpr int M=24,D=112,E=80;
    PairPoint points[M+1][D+1][E+1];

    static PairPoint valve(double grid,double p,double s) noexcept {
        double d=std::clamp(1+400*grid/(69*s),0.,1.);
        double shape=(1+(.08+.30*d*(1-d))*std::log((p+30)/(s+30)))*(1-.26*(d-.46)*(1-d))
                    +.26*(1-d)*(1-d)*(p-s)/s;
        double a=.362*std::pow(s/400,1.43)*std::pow(d,2.4)*shape;
        double c=.31*std::pow(p/75,1.35);
        double n=2+6*std::pow(s/400,8);
        double ip=a*c/std::pow(std::pow(a,n)+std::pow(c,n)+1.e-40,1/n);
        double w=(d-.57)/.17;
        double ig=.028*std::pow(s/400,1.5)*d*d*d*(1+1.6*std::exp(-p/(.18*s))
             +.11*(1-d)+.65*std::exp(-p/60)+2.6*(1-s/400)*std::exp(-p/55))
             *(1+(1-s/400)*std::exp(-w*w)*(1.03/(1+std::exp(12*(p/s-1.15)))-.07));
        return {0,float(ip),float(ig)};
    }

    SixL6Table() {
        // Intermediate grid/plate surface with the 470 ohm screen stopper.
        // Static storage avoids a large prepare-thread stack frame.
        static PairPoint leg[145][193];
        for(int i=0;i<=144;++i) for(int j=0;j<=192;++j) {
            double lo=200,hi=381.12;
            for(int k=0;k<15;++k) {
                double s=(lo+hi)*.5;
                auto v=valve(-.5*i,4*j,s);
                if(s+470*v.screen>381.12) hi=s; else lo=s;
                leg[i][j]=v;
            }
        }
        for(int m=0;m<=M;++m) for(int d=0;d<=D;++d) {
            int bias=124-3*m, diff=d-56;
            auto read=[](int g,float p) {
                auto* row=leg[std::clamp(g,0,144)];
                float x=p*.25f;
                int k=int(x);
                return PairPoint::mix(row[k],row[k+1],x-k);
            };
            for(int e=0;e<=E;++e) {
                float emf=(e-40)*25.f,lo=-765,hi=765;
                PairPoint v{};
                for(int k=0;k<19;++k) {
                    float u=(lo+hi)*.5f;
                    auto a=read(bias-2*diff,382.56f-.5f*u);
                    auto b=read(bias+2*diff,382.56f+.5f*u);
                    v={u,a.plate+b.plate,a.screen+b.screen};
                    if(u>emf+.5f*resistance*(a.plate-b.plate)) hi=u; else lo=u;
                }
                if(!diff && e==40) v.volts=0;
                points[m][d][e]=v;
            }
        }
    }

    PairPoint read(float bias,float diff,float emf) const noexcept {
        float x=std::clamp((bias+62)*(2.f/3),0.f,float(M));
        float y=std::clamp(diff+56,0.f,float(D));
        float z=std::clamp(emf*.04f+40,0.f,float(E));
        int i=std::min(int(x),M-1),j=std::min(int(y),D-1),k=std::min(int(z),E-1);
        auto plane=[&](int m) {
            auto row=[&](int d) {
                auto p=points[m][d];
                return PairPoint::mix(p[k],p[k+1],z-k);
            };
            return PairPoint::mix(row(j),row(j+1),y-j);
        };
        return PairPoint::mix(plane(i),plane(i+1),x-i);
    }
};

struct SixL6Rate {
    float dt, input, coupling, charge, filter, depth, coil, leak, supply, dc, omega, winding, coilGain;
    void prepare(double fs) noexcept {
        dt=float(1/fs);
        auto pole=[&](double seconds){return float(-std::expm1(-dt/seconds));};
        input=pole(.001045);
        coupling=pole(.022);
        charge=pole(.00065);
        filter=pole(.000056);
        depth=pole(.00065);
        coil=pole(.0007/10);
        // Reduced leakage and lead correction fitted to G1, not component values.
        leak=pole(.0000013);
        coilGain=1-.066f*(dt*176400-.23f);
        winding=dt/(.0007f/85+dt*.5f);
        supply=pole(.010);
        dc=pole(.018);
        omega=2*std::numbers::pi_v<float>*94*dt;
    }
};

struct SixL6State {
    float inCap{},ca{},cb{},sense{},bass{},presence{},coil{},lastI{},mot{},velocity{},
          flux{},offset{},drop{},screenDrop{},choke{},driver{},secondary{},windingCurrent{},sensePrev{},cachedBias{},idlePlate{},idleScreen{};
    static float clean(float v) noexcept { return std::abs(v)<1.e-18f?0.f:v; }
    static float soften(float x) noexcept {
        // Rational shoulder with unity incremental gain at zero.
        float u=std::abs(x);
        return x*(1+u)/(1+u+u*u);
    }

    template<class Params>
    float tick(float x,const Params& p,const SixL6Rate& r,const SixL6Table& lut) noexcept {
        using T=SixL6Table;
        auto follow=[](float& state,float value,float coeff) {
            state=clean(state+coeff*(value-state));
        };
        // G1 return in secondary volts. Depth bypasses the bass component
        // of the return. Presence shunts its high frequencies.
        // Two-tap return damps alternating samples in the delayed loop.
        float sensed=.75f*secondary+.25f*sensePrev;
        sensePrev=secondary;
        follow(sense,sensed,r.filter);
        follow(bass,sense,r.depth);
        float ret=sense-.705f*p.depth*bass;
        follow(presence,ret,r.dt/(r.dt+.0000606f*p.presence));
        float input=std::clamp(x*p.drive*1.89f,-14.f,14.f)-p.nfb*(100.f/920)*presence;
        follow(inCap,input,r.input);
        float drive=soften((input-inCap)*.2f)*5*(1-driver/372.46f);
        float bias=-37+16*(p.bias-.5f);
        auto leg=[&](float v,float& cap) {
            float grid=bias+v-cap;
            cap=clean(cap+r.coupling*(v-cap)+r.charge*std::max(0.f,grid));
            return std::clamp(grid,-110.f,0.f);
        };
        float a=leg(23.44f*drive,ca),b=leg(-25.45f*drive,cb);
        // Refer the motional back EMF and the shunted coil to the primary.
        // For Flat, compensate the series-port excess with prior current.
        float emf=(1-p.load)*(mot-10*coil)-p.load*9.44f*lastI;
        float scale=1-drop/382.56f;
        float gridScale=1+screenDrop/381.12f;
        float e=std::clamp(emf*T::turns/scale,-1000.f,1000.f);
        auto pair=lut.read((a+b)*.5f*gridScale,(a-b)*.5f*gridScale,e);
        float current=(pair.volts-e)*(scale/(T::turns*T::series));
        // E1 leaky flux linkage and rising magnetizing current.
        float f=flux*.2f, f2=f*f, f4=f2*f2;
        float magnet=flux*(T::turns/1220)*(1+f4*f4);
        current=std::clamp(current-magnet,-6.f,6.f);
        float v=(pair.volts*scale/T::turns)-T::series*magnet-T::copper*current;
        flux=clean(std::clamp(flux+r.dt*(v*T::turns-12*flux),-6.f,6.f));
        // Cancel most of the one-step Flat compensation lag. Keep the
        // original table load for the large-signal operating point.
        v+=p.load*9.05f*(lastI-current);
        lastI=clean(current);
        // Tustin 0.7 mH / 85 ohm shelf minus the 10 ohm branch already
        // represented in the table. Limit the added voltage under overload.
        float delta=(current-windingCurrent)*r.winding;
        float extra=85*(current-windingCurrent-.5f*delta)-10*(current-coil);
        windingCurrent=clean(windingCurrent+delta);
        follow(coil,current,r.coil);
        // Parallel motional RLC, Qms 6.15, Re/Qes = 6.305 ohms.
        velocity=clean(velocity+r.omega*mot);
        mot=clean(mot+r.omega*(6.305f*current-velocity-mot/6.15f));
        follow(secondary,v+(1-p.load)*soften(r.coilGain*extra/18)*18,r.leak);
        // F1 cycle-averaged reservoir, four-henry choke, driver RC.
        if(cachedBias!=bias) {
            auto q=lut.read(bias,0,0);
            cachedBias=bias;
            idlePlate=q.plate;
            idleScreen=q.screen;
        }
        float demand=(pair.plate-idlePlate)+(pair.screen-idleScreen);
        follow(drop,std::clamp(240*p.sag*demand,0.f,72.f),r.supply);
        choke=clean(choke+r.dt*.25f*(drop-screenDrop-108*choke));
        screenDrop=clean(std::clamp(screenDrop+r.dt*50000*
            (choke+p.sag*(pair.screen-idleScreen)-(screenDrop-driver)*.001f),-15.f,90.f));
        driver=clean(driver+r.dt*50*(screenDrop-driver));
        // Smooth shoulder before DC removal and output gain. This leaves
        // deliberate positive Output settings and FIR overshoot possible.
        float y=secondary*.05f;
        float u=std::abs(y)-.82f;
        if(u>0) y=std::copysign(.82f+u/std::sqrt(1+u*u/(.48f*.48f)),y);
        follow(offset,y,r.dc);
        return y-offset;
    }
};
}
