#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace rigx::halo::optics {
// All time constants, gamma and the light threshold are estimates.
// Only the individual resistance bounds come from DAFx 2019, Table 1.
struct CellSpec {
    double brightOhms, darkOhms, riseMs, decayMs, gamma;
};
inline constexpr std::array<CellSpec,4> spec{{
    {12700,2790000,6,24,.70}, {6860,2590000,8,32,.75},
    {7690,3320000,5,28,.65}, {6220,4160000,7,36,.80}
}};

struct Lag {
    double state{}, rise{}, decay{};
    void prepare(double sr, double upMs, double downMs) noexcept {
        rise = -std::expm1(-1000/(sr*upMs));
        decay = -std::expm1(-1000/(sr*downMs));
        state = 0;
    }
    double tick(double target) noexcept {
        state += (target-state)*(target>state ? rise : decay);
        if (state<1.e-24) state=0;
        return state;
    }
};

struct IncandescentLamp {
    Lag heat;
    static double power(double drive) noexcept {
        return std::isfinite(drive) ? std::clamp((drive-.08)/.92,0.,1.) : 0.;
    }
    void prepare(double sr) noexcept { heat.prepare(sr,9,47); }
    double tick(double drive) noexcept { return heat.tick(power(drive)); }
};

struct CdSPhotoresistor {
    Lag fast;
    CellSpec parameters{};
    double logSpan{};
    void prepare(double sr, CellSpec s) noexcept {
        parameters=s;
        logSpan=std::log(s.brightOhms/s.darkOhms);
        fast.prepare(sr,s.riseMs,s.decayMs);
    }
    double tick(double light, double memory) noexcept {
        const double exposure=std::clamp(.9*fast.tick(light)+.1*memory,0.,1.);
        return std::clamp(parameters.darkOhms*std::exp(logSpan*std::pow(exposure,parameters.gamma)),
                          parameters.brightOhms,parameters.darkOhms);
    }
};

// One normalized drive per sample, shared thermal and slow exposure states.
// No audio, UI or preset dependencies. Call prepare before processing.
struct Bank {
    IncandescentLamp lamp;
    Lag memory;
    std::array<CdSPhotoresistor,4> cells{};
    void prepare(double sr) noexcept {
        lamp.prepare(sr);
        memory.prepare(sr,80,240);
        for (unsigned i=0;i<cells.size();++i) cells[i].prepare(sr,spec[i]);
    }
    void reset(double drive=0) noexcept {
        const double level=IncandescentLamp::power(drive);
        lamp.heat.state=memory.state=level;
        for (auto& cell:cells) cell.fast.state=level;
    }
    std::array<double,4> tick(double drive) noexcept {
        const double before=lamp.heat.state;
        const double after=lamp.tick(drive);
        // Mid-interval forcing avoids a one-sample lead in cascaded followers.
        const double light=.5*(before+after);
        const double slow=memory.tick(light);
        std::array<double,4> result{};
        for (unsigned i=0;i<cells.size();++i) result[i]=cells[i].tick(light,slow);
        return result;
    }
};
} // namespace rigx::halo::optics
