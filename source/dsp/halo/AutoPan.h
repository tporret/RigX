#pragma once
#include <algorithm>
#include <cmath>

namespace rigx::halo {
struct AutoPanCore {
    struct Stereo { float l,r; };
    // Return the mixed stereo pair. The caller crossfades *modes* separately.
    static Stereo process(float l,float r,float position,float law,float mix) noexcept {
        if(mix==0) return {l,r};
        const float angle=.7853981633974483f*(1+std::clamp(position,-1.f,1.f));
        const float a=std::max(0.f,std::cos(angle)), b=std::sin(angle);
        // Move a fraction of the receding side to the other channel.
        // Each input column sums to one even for uncorrelated stereo.
        const float transfer=mix*((b-a)/(a+b));
        const float moved=transfer*(transfer>0?l:r);
        const Stereo mono{l-moved,r+moved};
        if(law<=0) return mono;

        // Normalize the mixed gain vector, retaining the original center level.
        const float x=std::lerp(1.f,a,mix), y=std::lerp(1.f,b,mix);
        const float radius=std::lerp(1.41421356237f,1.f,mix);
        const float gain=radius/std::sqrt(x*x+y*y);
        return {std::lerp(mono.l,l*(gain*x),law),std::lerp(mono.r,r*(gain*y),law)};
    }
};
}
