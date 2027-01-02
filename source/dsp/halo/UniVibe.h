#pragma once
#include "Optics.h"
#include <numbers>

namespace rigx::halo {
// Fixed-light transfer and source data: docs/dsp/halo/CIRCUITS.md.
struct UniVibeCore {
    // Keep the bridge at 176.4-192 kHz on the supported rate families.
    static constexpr int steps(double sr) noexcept {
        return sr>=176400 ? 1 : sr>=88200 ? 2 : 4;
    }
    int substeps=4;
    double driveStep=0, residualStep=0;
    static constexpr double pi=std::numbers::pi;
    struct Stage {
        double cp, alpha, beta;
        double dc() const noexcept { return (alpha*1e-6-beta*cp)/(1e-6+cp); }
        double coefficient(double ohms,double internalRate) const noexcept {
            const double pole=(1/cp+1e6)/(ohms+4700);
            const double k=std::tan(std::min(.45*pi,pole/(2*internalRate)));
            return std::clamp(k/(1+k),1.e-9,1.-1.e-9);
        }
    };
    static constexpr Stage stages[]={{15e-9,1.01,1.11},{220e-9,.98,1.09},
                                     {470e-12,.97,1.10},{4.7e-9,.95,1.09}};
    static double flush(double x) noexcept {
        return std::isfinite(x) && std::abs(x)>1.e-24 ? x : 0.;
    }
    struct Bridge {
        double state=0;
        double tick(double x, double g, Stage s) noexcept {
            const double delta=(x-state)*g;
            const double low=state+delta;
            state=flush(low+delta);
            return (s.dc()+s.beta)*low-s.beta*x;
        }
    };
    // Unity slope at zero. tanh addition identity removes the bias at silence.
    // These are voicing estimates, not transistor measurements.
    static double saturate(double x) noexcept {
        constexpr double drive=.32, bias=.075;
        // [7/6] Pade tanh on the normal operating range, exact tails.
        const double u=drive*x, z=u*u;
        const double t=std::abs(u)>3 ? std::tanh(u) :
            u*(135135+z*(17325+z*(378+z))) / (135135+z*(62370+z*(3150+28*z)));
        return t/(drive*(1+bias*t));
    }
    struct Residual {
        double a=0,b=0,output=0;
        double tick(double x,double drive,double post) noexcept {
            // Band-limit only the nonlinear difference. The full-band
            // feedthrough retains the bridge phase and small-signal slope.
            a=flush(a+drive*(x-a));
            b=flush(b+drive*(a-b));
            output=flush(output+post*(saturate(b)-b-output));
            return x+output;
        }
    };
    struct Channel {
        Residual clip[4];
        Bridge bridge[4];
        double history[10]{}, dc=0;
    } channels[2];
    optics::Bank opticsBank;
    double g[4]{}, internalRate=0, dcStep=0;
    bool active=false;

    void prepare(double sr) noexcept {
        substeps=steps(sr);
        internalRate=sr*substeps;
        driveStep=-std::expm1(-2*pi*7600/internalRate);
        residualStep=-std::expm1(-2*pi*12000/internalRate);
        dcStep=-std::expm1(-2*pi*1.5/sr);
        opticsBank.prepare(sr);
        active=false;
    }
    void tune(double v,double depth) noexcept {
        const double drive=.54+.46*depth*v;
        if(!active) {
            opticsBank.reset(drive);
            for(auto& channel:channels) channel={};
            active=true;
        }
        auto resistance=opticsBank.tick(drive);
        for(int i=0;i<4;++i)
            g[i]=stages[i].coefficient(resistance[i],internalRate);
    }
    float tick(int c,float input) noexcept {
        auto& ch=channels[c];
        double y=0;
        // Causal fractional delay kernels for -3/4, -1/2 and -1/4 sample.
        // Weighted least squares with three moment constraints, generated
        // by tools/dsp/halo/interpolation.py. Narrow the band above 46 kHz.
        static constexpr double kernels[2][3][10]={
            {
                {0.104667950669661, 1.14544044470475, -0.447929709359473, 0.368512044494981, -0.311463070000553, 0.246255920394463, -0.174319827849841, 0.104769214471793, -0.0453866920876466, 0.00945372456186884},
                {0.297649829211095, 1.07225492255481, -0.695336077436059, 0.618411386606685, -0.540290145625314, 0.435399239524794, -0.312147796064181, 0.189304551219852, -0.0823155651457781, 0.0170696551540989},
                {0.594590203513128, 0.703816391088058, -0.583155819049145, 0.550396181603951, -0.494538344002211, 0.405336614720018, -0.293975867022724, 0.179764551804713, -0.0783855580125792, 0.0161516453567915},
            },
            {
                {0.0948567488132105, 1.18463221623874, -0.520755965299915, 0.45975641023878, -0.400273278339633, 0.314000765661866, -0.21247473874116, 0.117386511404756, -0.0460006510974438, 0.00887198112079614},
                {0.278313577511496, 1.14974298536205, -0.840261812282039, 0.801778406590727, -0.721177811710664, 0.576283834237967, -0.394710681856473, 0.219936735758789, -0.0865915384166932, 0.0166863048048369},
                {0.574562591880819, 0.784325131078745, -0.734671415334236, 0.743880513937663, -0.687778721956663, 0.558654536871255, -0.38687288297909, 0.217263682316053, -0.0858808052401936, 0.0165173694256484},
            },
        };
        const auto& table=kernels[internalRate>46000*substeps ? 1 : 0];
        if(substeps>1) {
            for(int i=9;i>0;--i) ch.history[i]=ch.history[i-1];
            ch.history[0]=input;
        }
        // Prevent fractional-delay extrapolation from magnifying hot impulses.
        double peak=0;
        if(substeps>1) for(double x:ch.history) peak=std::max(peak,std::abs(x));
        const double linear=std::clamp(peak-1.,0.,1.);
        for(int n=1;n<=substeps;++n) {
            y=input;
            if(n<substeps) {
                y=0;
                for(int j=0;j<10;++j) y+=table[n*(4/substeps)-1][j]*ch.history[j];
                const double line=std::lerp(ch.history[1],ch.history[0],double(n)/substeps);
                y=std::lerp(y,line,std::max(linear,std::clamp(std::abs(y)-1.,0.,1.)));
            }
            for(int i=0;i<4;++i) {
                const double driven=ch.clip[i].tick(y,driveStep,residualStep);
                y=ch.bridge[i].tick(driven,g[i],stages[i]);
            }
        }
        ch.dc=flush(ch.dc+dcStep*(y-ch.dc));
        return float(flush(y-ch.dc));
    }
};
} // namespace rigx::halo
