// Compile separately against each revision of Halo.h. Mono f32le, 48 kHz.
#include "Halo.h"
#include <array>
#include <fstream>
#include <iostream>
#include <string_view>
int main(int argc,char** argv) {
    if(argc!=3 && argc!=4) return 2;
    const std::string_view voice=argc==4?argv[3]:"vibe";
    const bool pan=voice=="mono-safe" || voice=="power";
    if(!pan && voice!="vibe" && voice!="vibrato" && voice!="optical" && voice!="bias" && voice!="harmonic") return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::ofstream out(argv[2],std::ios::binary);
    if(!in || !out) return 3;
    rigx::Halo h;
    h.prepare(48000,256);
    rigx::Halo::Params p;
    p.mode=3; p.vibe=0; p.rate=1.4f; p.depth=85; p.mix=100; p.wave=0;
    if(voice=="vibrato") p.vibe=1;
    else if(voice!="vibe") { p.mode=voice=="harmonic"?2:voice=="bias"?1:0; p.rate=4; p.depth=65; }
    if(pan) { p.mode=4; p.rate=.65f; p.depth=85; p.mix=70; p.pan=voice=="power"?1.f:0.f; }
    p.clock=0; p.target=0;
    std::array<float,256> l{},r{};
    std::array<float,512> stereo{};
    size_t frames=0;
    while(in.read(reinterpret_cast<char*>(l.data()),sizeof(l)) || in.gcount()) {
        auto bytes=in.gcount();
        if(bytes%sizeof(float)) return 4;
        size_t n=bytes/sizeof(float);
        r=l;
        h.process({l.data(),n},{r.data(),n},p);
        for(size_t i=0;i<n;++i) {
            if(!std::isfinite(l[i]) || !std::isfinite(r[i]) || (!pan && l[i]!=r[i])) return 5;
            stereo[2*i]=l[i];
            stereo[2*i+1]=r[i];
        }
        if(pan) out.write(reinterpret_cast<const char*>(stereo.data()),2*bytes);
        else out.write(reinterpret_cast<const char*>(l.data()),bytes);
        frames+=n;
    }
    out.close();
    std::cout<<frames<<" frames\n";
    return !frames || !in.eof() || !out;
}
