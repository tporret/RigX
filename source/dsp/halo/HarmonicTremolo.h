#pragma once
#include <cmath>

namespace rigx::halo {
// 6G4-A grid network, reduced at the split node. See docs/dsp/halo/HARMONIC.md.
struct HarmonicTremolo {
    static constexpr double matchHz=467.227027970091;
    static constexpr double slow=.0046058722109231985, fast=.0058-slow;
    struct Coefficients {
        float slowLP, fastLP, trebleLP;
        explicit Coefficients(double warped) noexcept {
            // warped = tan(pi * desired crossover / sample rate).
            const double k=warped/(6.283185307179586*matchHz);
            slowLP=float(k/(slow+k));
            fastLP=float(k/(fast+k));
            trebleLP=float(k/(.000125+k));
        }
    };
    struct Pole {
        float z=0;
        float low(float x,float k) noexcept {
            const float d=(x-z)*k, y=z+d;
            z=std::abs(y+d)>1.e-25f ? y+d : 0.f;
            return y;
        }
    };
    Pole lower,upper,treble;
    struct Bands {
        float bass,high;
        float mix(float dry,float wave,float depth) const noexcept {
            const float low=bass*2.32f; // compensate passive insertion loss
            // Restore 75% of the carrier, leave the opposed sidebands intact.
            const float center=.375f*dry+.125f*(low+high);
            // Leave transient headroom for the phase-shifted recombination.
            const float wet=.96f*(center-.5f*wave*(low-high));
            return dry+depth*(wet-dry);
        }
    };
    Bands tick(float x,const Coefficients& c) noexcept {
        const float hp=x-lower.low(x,c.slowLP);
        return {float(.0025/slow)*upper.low(hp,c.fastLP),x-treble.low(x,c.trebleLP)};
    }
};
}
