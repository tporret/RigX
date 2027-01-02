// Compile with the desired revision's DSP directory on the include path.
#include "Halo.h"
#include <array>
#include <chrono>
#include <cstdio>

int main(int argc,char**) {
    using Clock=std::chrono::steady_clock;
    std::puts("sample_rate,block,mode,median_us,p95_us,p99_us,max_us,median_budget_pct,checksum");
    for(int sr:{48000,96000,192000}) for(int block:{32,128}) for(int mode:{0,1,2,3,4}) {
        // With an argument, isolate the shortest 192 kHz Uni-Vibe deadline.
        if(argc>1 && (sr!=192000 || block!=32 || mode!=3)) continue;
        rigx::Halo h;
        h.prepare(sr,block);
        rigx::Halo::Params p;
        p.mode=float(mode);
        p.rate=4;
        p.depth=85;
        std::array<float,128> input{},left{},right{};
        std::array<double,2000> elapsed{};
        double checksum=0;
        for(int i=0;i<block;++i) input[i]=float(.25*std::sin(6.283185307179586*i/block));
        for(int n=-200;n<int(elapsed.size());++n) {
            left=right=input;
            const auto start=Clock::now();
            h.process({left.data(),size_t(block)},{right.data(),size_t(block)},p);
            const double us=std::chrono::duration<double,std::micro>(Clock::now()-start).count();
            if(n>=0) elapsed[n]=us;
            checksum+=left[(n+200)%block]+right[(n+205)%block];
        }
        std::sort(elapsed.begin(),elapsed.end());
        std::printf("%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%.6f\n",sr,block,mode,elapsed[1000],
                    elapsed[1900],elapsed[1980],elapsed.back(),elapsed[1000]*sr/(block*10000.),checksum);
    }
}
