#include "../source/dsp/PowerAmp.h"
#include <cstdlib>
#include <new>
#include <cstdio>
#include <malloc.h>
#include <fstream>
#include <vector>

#include "AllocationProbe.h"

// Offline only. Compare calibrated, uniformly sampled input/secondary pairs.
// Do not optimise the gain or alignment against the output under test.
static int compareFixture(const char* path) {
    std::ifstream file(path);
    rigx::PowerAmp::Params p;
    int rate;
    double tolerance;
    if(!(file>>rate>>tolerance>>p.tube>>p.wiring>>p.split>>p.drive>>p.bias>>p.sag
             >>p.nfb>>p.presence>>p.depth>>p.load>>p.output)
        || rate<44100 || rate>192000 || !(tolerance>0 && tolerance<1)) return 20;
    std::vector<float> input,expected;
    while(file>>std::ws && !file.eof()) {
        float x,y;
        if(!(file>>x>>y) || !std::isfinite(x) || !std::isfinite(y)) return 21;
        input.push_back(x);
        expected.push_back(y);
    }
    if(expected.size()<256) return 22;
    rigx::PowerAmp amp;
    amp.prepare(rate,256);
    auto latency=amp.getLatencySamples();
    input.resize(input.size()+latency);
    std::vector<float> other(input.size());
    amp.process(input,other,p);
    double err=0,energy=0;
    for(size_t i=0;i<expected.size();++i) {
        double delta=input[i+latency]-expected[i];
        err+=delta*delta;
        energy+=double(expected[i])*expected[i];
    }
    if(!(energy>1.e-12)) return 23;
    std::printf("Secondary ESR %.8f, maximum %.8f\n",err/energy,tolerance);
    return err/energy<=tolerance?0:24;
}

int main(int argc,char** argv) {
    if(argc==2) return compareFixture(argv[1]);
    using rigx::PowerAmp;
    for(int rate:{44100,48000,96000}) {
        PowerAmp amp;
        amp.prepare(rate,64);
        std::array<float,257> l{},r{};
        PowerAmp::Params p;
        auto render=[&](size_t n){
            checking=true;
            amp.process({l.data(),n},{r.data(),n},p);
            checking=false;
        };
        l[0]=.1f;
        render(l.size());
        auto reference=l;
        int peak=0;
        for(int i=0;i<257;i++) {
            if(r[i]!=0) return 1;
            if(std::abs(l[i])>std::abs(l[peak])) peak=i;
        }
        // Wet 0.1 impulse peaks differ from the fixed FIR group delay.
        if(amp.getLatencySamples()!=16 || peak!=(rate==96000?15:17)) return 2;
        amp.reset();
        l.fill(0); l[0]=.1f;
        render(257);
        if(l!=reference) return 3;
        p.nfb=p.depth=p.presence=p.sag=100;
        p.drive=30; p.output=12;
        for(int block=0;block<700;block++) {
            if(block<400) {
                p.tube=float((block/20)%4);
                p.wiring=float((block/80)%2);
                p.split=float((block/40)%2);
                p.load=float(block/160%2);
                p.bias=float(block/10%2)*100;
                p.presence=p.depth=block%32<16?100.f:0.f;
            }
            size_t n=block>=400?257:1+block*73%257;
            for(size_t i=0;i<n;i++){
                l[i]=block<400?float(4*std::sin((i+block)*.074)):0;
                r[i]=-l[i];
            }
            render(n);
            for(size_t i=0;i<n;i++) for(float v:{l[i],r[i]}) {
                if(!std::isfinite(v)||std::abs(v)>10) return 4;
                if(block==699 && std::abs(v)>1.e-4f) return 5;
            }
        }
        if(allocations) return 6;
        std::printf("%d Hz: impulse peak %d, no C++ allocations, stable decay\n",rate,peak);
    }
}
