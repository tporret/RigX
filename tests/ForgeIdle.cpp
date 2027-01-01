// Audit the normalized idle fixed point. Nothing here assigns volts or mA.
#include "../source/dsp/PowerAmp.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

namespace rigx {
struct PowerAmpProbe {
    static void idle(std::ostream& out,int tube,int triode,int bias,int sag) {
        PowerAmp amp;
        amp.prepare(48000,128);
        PowerAmp::Params p;
        // Exercise the original normalized LUT through the cathodyne path.
        if(tube==1 && !triode) p.split=1;
        p.tube=float(tube); p.wiring=float(triode); p.bias=float(bias); p.sag=float(sag);
        std::array<float,128> l{},r{};
        for(int i=0;i<375;++i) {
            l.fill(0); r.fill(0);
            amp.process(l,r,p);
            for(float v:l) if(v!=0) throw std::runtime_error("Nonzero idle output");
        }
        // Also test the same bias and sag with the new LTP selected.
        if(p.split==1) {
            amp.reset();
            p.split=0;
            for(int i=0;i<375;++i) {
                amp.process(l,r,p);
                for(auto v:l) if(v!=0) throw std::runtime_error("Loaded idle leak");
            }
            const auto& v=amp.channels[0].valve;
            if(v.secondary!=0 || v.drop!=0 || v.screenDrop!=0)
                throw std::runtime_error("Loaded idle imbalance");
            amp.reset();
            p.split=1;
            for(int i=0;i<375;++i) amp.process(l,r,p);
        }
        const auto& s=amp.channels[0];
        // At silence the two legs have equal current and cancel exactly.
        // Independently check the feedback-free DC balance using the runtime LUT.
        const double plate=1-.43*sag*.01*s.plate;
        const double screen=triode?.96*plate:1-.52*sag*.01*s.screen;
        const double grid=.025+.265*bias*.01+.36*(screen-1);
        const auto c=amp.tables->read(tube,float(grid),float(plate));
        const double plateTarget=std::clamp(2.*(c.plate+triode*c.screen),0.,1.);
        const double screenTarget=triode?0.:std::clamp(10.*c.screen,0.,1.);
        const double error=std::max(std::abs(plateTarget-s.plate),std::abs(screenTarget-s.screen));
        if(!std::isfinite(plate+screen+grid+c.plate+c.screen+error) || error>.001
           || s.feedback!=0 || c.plate<0 || c.screen<0)
            throw std::runtime_error("Idle balance failed");
        out<<tube<<','<<triode<<','<<bias<<','<<sag<<','<<plate<<','<<screen<<','<<grid
           <<','<<c.plate<<','<<c.screen<<','<<s.plate<<','<<s.screen<<','<<error<<'\n';
    }
};
}
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    std::ofstream out;
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.open(argv[1]);
    out<<"tube,triode,bias_pct,sag_pct,plate_norm,screen_norm,grid_norm,leg_plate_norm,leg_screen_norm,plate_state,screen_state,max_residual\n"
       <<std::setprecision(10);
    for(int tube=0;tube<4;++tube)
        for(int triode:{0,1})
            for(int bias:{0,50,100})
                for(int sag:{0,35,100})
                    rigx::PowerAmpProbe::idle(out,tube,triode,bias,sag);
    out.close();
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
