#pragma once
#include <array>
#include <cmath>
#include <algorithm>

namespace rigx::forge {
// Provisional normalized transfer surfaces. No measured plate currents implied.
struct Current { float plate, screen; };
struct Tables {
    static constexpr int G=128, P=48;
    Current map[4][P+1][G+1]{};
    Tables() {
        struct Voice { float mu, knee, slope, screen; };
        constexpr Voice v[]={{1.08f,.17f,.14f,.12f},{1,.12f,.09f,.08f},
                             {1.3f,.21f,.18f,.16f},{.89f,.09f,.07f,.06f}};
        for(int t=0;t<4;t++) for(int j=0;j<=P;j++) for(int i=0;i<=G;i++) {
            const auto a=v[t];
            float p=2.f*j/P, g=3.f*i/G-1.5f;
            float u=.035f*std::log1p(std::exp(g*a.mu/.035f));
            float conduction=u*std::sqrt(u);
            float knee=p/(p+a.knee);
            map[t][j][i]={conduction*knee*(1+a.slope*p),conduction*a.screen*(2-knee)};
        }
    }
    Current read(int t,float g,float p) const noexcept {
        float x=std::clamp((g+1.5f)*(G/3.f),0.f,float(G));
        float y=std::clamp(p*(P*.5f),0.f,float(P));
        int i=std::min(int(x),G-1),j=std::min(int(y),P-1);
        auto mix=[](Current a,Current b,float f) {
            return Current{a.plate+f*(b.plate-a.plate),a.screen+f*(b.screen-a.screen)};
        };
        auto row=[&](int r){return mix(map[t][r][i],map[t][r][i+1],x-i);};
        return mix(row(j),row(j+1),y-j);
    }
};
}
