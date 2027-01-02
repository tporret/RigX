// Offline, full-depth sine probes at the last cycle's frozen grid extrema.
#include "../../source/dsp/halo/BiasTremolo.h"
#include <cstdio>
#include <numbers>

int main() {
    constexpr int n=4096;
    const double swing=1/std::hypot(1.,8*std::numbers::pi*.022);
    std::puts("grid_v,drive_v_peak,gain_db,h3_dbc,thd_pct");
    for(double grid:{-swing,0.,swing}) for(double drive:{.125,3.,9.}) {
        rigx::halo::BiasTremolo m;
        m.prepare(48000);
        m.grid=grid;
        m.tick(float(grid),1);
        double power=0,h1=0,h3=0;
        for(int i=0;i<n;++i) {
            double phase=2*std::numbers::pi*i/n;
            double y=m.process(float(drive/6*std::sin(phase)),1);
            power+=y*y;
            h1+=y*std::sin(phase);
            h3+=y*std::sin(3*phase);
        }
        std::printf("%.5f,%.3f,%.6f,%.6f,%.6f\n",-26+grid*m.U,drive,
                    20*std::log10(12*h1/n/drive),20*std::log10(std::abs(h3/h1)),
                    100*std::sqrt(std::max(0.,n*power/(2*h1*h1)-1)));
    }
}
