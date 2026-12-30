#pragma once
namespace rigx {
// Trapezoidal state-variable section. Normalised band output is unity at centre.
struct FilterSection {
    float s1[2]{}, s2[2]{}, g=0, k=0, a=0;
    void tune(float tangent,float damping) {
        g=tangent; k=damping; a=1/(1+g*(g+k));
    }
    float run(int c,float x,int kind=0) {
        const float v=a*(s1[c]+g*(x-s2[c])), low=s2[c]+g*v;
        s1[c]=2*v-s1[c]; s2[c]=2*low-s2[c];
        return kind==0?k*v:kind==1?x-k*v-low:low;
    }
};
}
