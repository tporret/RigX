#include "../source/core/RateBridge.h"
#include "../source/core/Capture.h"
#include <NAM/get_dsp.h>
#include <fstream>
#include <iostream>
#include <iomanip>
#include <stdexcept>
using rigx::detail::RateBridge;
using Audio=std::vector<float>;
namespace fs=std::filesystem;
constexpr double tau=2*std::numbers::pi;
void require(bool b,const char* message){if(!b) throw std::runtime_error(message);}
struct Probe {
    bool cubic=false;
    long long count=0;
    void process(float** x,float** y,int n) {
        count+=n;
        for(int i=0;i<n;++i) {
            float v=(*x)[i];
            (*y)[i]=cubic?v*v*v:v;
        }
    }
};
double db(double v){return 20*std::log10(std::max(v,1.e-10));}
struct Metrics {double gain, residual, phase;};
Metrics measure(int host,int trained,int hz,bool cubic=false) {
    RateBridge bridge(host,trained,512);
    Probe probe{cubic};
    const int start=2048+bridge.latency;
    Audio x(start+host),y(x.size());
    for(int i=0;i<int(x.size());++i) x[i]=float(std::sin(tau*hz*i/host));
    for(int i=0;i<int(x.size());i+=257)
        bridge.process(probe,x.data()+i,y.data()+i,std::min(257,int(x.size())-i));
    double sine=0,cosine=0,total=0;
    for(int i=start;i<int(x.size());++i) {
        const double a=tau*hz*(i-bridge.latency)/host;
        double v=y[i];
        sine+=v*std::sin(a); cosine+=v*std::cos(a); total+=v*v;
    }
    double amp=2*std::hypot(sine,cosine)/host;
    double residual=2*total/host-amp*amp;
    require(std::isfinite(total),"nonfinite");
    return {db(amp),db(std::sqrt(std::max(0.,residual))),std::atan2(cosine,sine)*host/(tau*hz)};
}
void clockTest(int host,int trained) {
    RateBridge bridge(host,trained,512);
    Probe probe;
    float x[512]{},y[512]{};
    constexpr int sizes[]={1,511,63,257,37,512,113};
    int end=host*60+137;
    for(int i=0,k=0;i<end;++k) {
        int n=std::min(end-i,sizes[k%7]);
        for(int j=0;j<n;++j) x[j]=float(((i+j)%257)-128)*.001f;
        bridge.process(probe,x,y,n);
        i+=n;
        require(probe.count==1+(i-1LL)*trained/host,"model clock drift");
        for(int j=0;j<n;++j) require(std::isfinite(y[j]),"long render");
    }
}
void linearTest(const fs::path& dir) {
    const auto path=dir/"linear.nam";
    std::ofstream file(path);
    file<<R"({"version":"0.5.4","architecture":"Linear","config":{"receptive_field":1,"bias":false},"weights":[0.5],"sample_rate":48000})";
    file.close();
    require(bool(file),"linear fixture");
    std::ofstream results(dir/"linear.csv");
    results<<"host,core_dc,wrapper_dc,max_error,delay\n"<<std::setprecision(10);
    for(int host:{44100,48000,88200,96000,192000}) {
        auto model=nam::get_dsp(path,nam::DspLoadOptions{false});
        require(model && model->SupportsArbitrarySampleRate(),"linear policy changed");
        model->Reset(host,512);
        auto capture=rigx::loadCapture(path,true,host,512);
        float x[512]{},y[512]{},z[512]{};
        auto* in=x;
        auto* out=y;
        model->process(&in,&out,512);
        double error=0;
        for(int n:{1,63,257,512,37,512}) {
            for(int i=0;i<n;++i) x[i]=n==512?.25f:float(.5*std::sin(.13*i));
            model->process(&in,&out,n);
            capture->render(x,z,n);
            for(int i=0;i<n;++i) {
                require(std::isfinite(y[i]) && std::isfinite(z[i]),"linear output");
                error=std::max(error,std::abs(double(y[i])-z[i]));
            }
        }
        results<<host<<','<<y[511]<<','<<z[511]<<','<<error<<','<<capture->latency<<std::endl;
        require(error<1.e-6 && capture->latency==0 && std::abs(y[511])>.01f,"linear reference mismatch");
    }
    results.close();
    require(bool(results),"linear report");
}
int main(int argc,char** argv) try {
    if(argc!=2) return 2;
    fs::path dir=argv[1];
    fs::create_directories(dir);
    std::ofstream report(dir/"rates.csv");
    report<<"host,model,latency,peak,passband_abs_db,phase_error_samples,residual_dbfs,stop_dbfs,cubic_residual_dbfs\n"<<std::setprecision(9);
    bool ok=true;
    for(auto [h,t]:{std::pair{44100,48000},{48000,44100},{88200,48000},{96000,48000},{192000,48000},{44100,96000},{48000,96000},{96000,44100},{47999,48000}}) {
        RateBridge b(h,t,512);
        Probe linear;
        Audio a(4096),y(a.size()); a[1013]=1;
        for(int i=0;i<4096;i+=512) b.process(linear,a.data()+i,y.data()+i,512);
        int peak=int(std::max_element(y.begin(),y.end())-y.begin())-1013;
        double gain=0,phase=0,noise=-200;
        for(int f:{100,997,5000,10000,15000,18000,19000,20000}) {
            auto m=measure(h,t,f);
            gain=std::max(gain,std::abs(m.gain));
            phase=std::max(phase,std::abs(m.phase));
            noise=std::max(noise,m.residual);
        }
        double stop=-200,cubic=-200;
        if(h>t) {
            for(int f:{t/2+1,t/2+201,(h+t)/4}) if(2*f<h) {
                auto m=measure(h,t,f);
                stop=std::max({stop,m.gain,m.residual});
            }
        }
        if(t>60000 && h<52000) cubic=measure(h,t,9000,true).residual;
        report<<h<<','<<t<<','<<b.latency<<','<<peak<<','<<gain<<','<<phase<<','<<noise<<',';
        if(stop>-200) report<<stop;
        report<<',';
        if(cubic>-200) report<<cubic;
        report<<std::endl;
        ok &= peak==b.latency && gain<.01 && phase<.0001 && noise< -95 && stop< -90 && cubic< -90;
    }
    report.close();
    require(bool(report),"measurement report");
    linearTest(dir);
    clockTest(44100,48000);
    clockTest(96000,44100);
    require(ok,"SRC limits exceeded");
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
