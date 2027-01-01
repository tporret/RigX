#pragma once
#include "Optics.h"

namespace rigx::halo {
// Reduced AB763 intensity network. See docs/dsp/halo/TREMOLO.md.
// Resistances in ohms. The oscillator remains HALO's selectable, synced LFO.
struct OpticalTremolo {
    static constexpr double pot=50000, source=38000, load=440000;
    static constexpr double dark=2000000, bright=2000;
    optics::Lag cell;
    bool lit=false;
    double logRatio=0;

    void prepare(double sr) noexcept {
        cell.prepare(sr,2,28);
        lit=false;
        logRatio=std::log(bright/dark);
    }

    double resistance(double drive) noexcept {
        if(drive>=.38) lit=true;
        else if(drive<=.26) lit=false;
        const double light=lit ? .2+.8*std::clamp((drive-.26)/.74,0.,1.) : 0.;
        const double exposure=cell.tick(light);
        return std::clamp(dark*std::exp(logRatio*std::pow(exposure,.70)),bright,dark);
    }

    static double gain(double depth,double ohms) noexcept {
        if(depth<=0) return 1;
        // Reverse taper maps half travel to 5/6 of the track from ground.
        const double top=pot*(1-depth)/(1+4*depth);
        const double bottom=pot-top;
        const auto shunt=[=](double r) { return top+bottom*r/(bottom+r); };
        // The fixed source and downstream load cancel except for their parallel R.
        constexpr double parallel=source*load/(source+load);
        const double on=shunt(ohms), off=shunt(dark);
        return std::clamp(on*(off+parallel)/(off*(on+parallel)),0.,1.);
    }
    float tick(float bipolar,float depth) noexcept {
        return float(gain(depth,resistance(.5+.5*bipolar)));
    }
};
} // namespace rigx::halo
