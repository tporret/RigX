#include "../source/core/Capture.h"
#include <NAM/get_dsp.h>
#include <algorithm>
#include <string_view>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using Audio=std::vector<float>;
using Path=std::filesystem::path;
void check(bool ok,const char* reason) {
    if(!ok) throw std::runtime_error(reason);
}

template<class Process>
Audio render(Audio x,bool split,Process process) {
    constexpr int sizes[]={1,37,113,257,512,63};
    Audio y(x.size());
    for(int i=0,b=0;i<int(x.size());++b) {
        int n=std::min(split?sizes[b%6]:512,int(x.size())-i);
        process(x.data()+i,y.data()+i,n);
        i+=n;
    }
    for(float v:y) check(std::isfinite(v),"nonfinite output");
    return y;
}

double error(const Audio& a,const Audio& b) {
    double e=0;
    for(size_t i=0;i<a.size();++i) e=std::max(e,std::abs(double(a[i])-b[i]));
    return e;
}

Audio core(const Path& path,Audio x,bool prime) {
    auto model=nam::get_dsp(path,nam::DspLoadOptions{false});
    check(model && model->GetExpectedSampleRate()==48000,"reference rate");
    check(model->GetPrewarmOnReset(),"unexpected reset policy");
    model->Reset(48000,512);
    auto process=[&](float* in,float* out,int n){ model->process(&in,&out,n); };
    if(prime) render(Audio(512),false,process);
    return render(x,true,process);
}

Audio wrapped(const Path& path,int rate,const Audio& x,bool split,int& latency) {
    auto c=rigx::loadCapture(path,true,rate,512);
    latency=c->latency;
    return render(x,split,[&](float* in,float* out,int n){c->render(in,out,n);});
}
}

int main(int argc,char** argv) try {
    if(argc!=3) return 2;
    Path examples=argv[1],dir=argv[2];
    std::filesystem::create_directories(dir);
    std::ofstream out;
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out.open(dir/"audit.csv");
    out<<std::setprecision(12)<<"fixture,host_hz,metric,value\n";
    Audio x(4096);
    for(int i=0;i<3072;++i) x[i]=float(.12*std::sin(.061*i)+.03*std::cos(.37*i));
    x[0]=.65f;
    for(auto name:{"A2.nam","lstm.nam","wavenet.nam","slimmable_container.nam",
                   "slimmable_wavenet.nam","wavenet_a2_feature_test.nam","wavenet_condition_dsp.nam"}) {
        Path path=examples/name;
        std::cout<<name<<std::endl;
        int delay=0;
        auto wet=wrapped(path,48000,x,true,delay);
        auto reference=core(path,x,true);
        double e=error(wet,reference);
        double partition=error(wet,wrapped(path,48000,x,false,delay));
        out<<name<<",48000,matched_core_max_error,"<<e<<'\n'
           <<name<<",48000,reset_only_max_error,"<<error(wet,core(path,x,false))<<'\n'
           <<name<<",48000,partition_max_error,"<<partition<<'\n';
        check(delay==0 && e<1.e-6 && partition<1.e-6,"native wrapper mismatch");
        check(error(wet,Audio(x.size()))>1.e-7,"silent model");
    }
    // Document current rejection of legacy models with no declared rate.
    for(auto name:{"my_model.nam","wavenet_a1_standard.nam"}) {
        bool rejected=false;
        try { rigx::loadCapture(examples/name,true,48000,512); }
        catch(const std::invalid_argument& e) {
            rejected=std::string_view(e.what())=="Invalid or unsupported NAM conversion ratio.";
            if(!rejected) throw;
        }
        check(rejected,"review changed missing-rate policy");
        out<<name<<",48000,missing_rate_rejected,1\n";
    }
    const auto path=dir/"probe.nam";
    std::ofstream fixture(path);
    fixture<<R"({"version":"0.5.4","architecture":"LSTM","config":{"input_size":1,"hidden_size":1,"num_layers":1},"weights":[0,0,0,0,1,0,0,0,20,-20,0,20,0,0,1,0],"sample_rate":48000})";
    fixture.close();
    check(bool(fixture),"fixture write");
    for(int rate:{44100,48000,88200,96000,192000}) {
        int delay=0;
        Audio pulse(4096);
        pulse[1024]=.01f;
        auto a=wrapped(path,rate,pulse,true,delay);
        int peak=int(std::max_element(a.begin(),a.end())-a.begin())-1024;
        auto b=wrapped(path,rate,x,true,delay);
        double e=error(b,wrapped(path,rate,x,false,delay));
        out<<"probe,"<<rate<<",reported_frames,"<<delay<<'\n'
           <<"probe,"<<rate<<",peak_frames,"<<peak<<'\n'
           <<"probe,"<<rate<<",partition_max_error,"<<e<<'\n';
        check(peak==delay && e<1.e-6 && a[1024+peak]>0,"SRC alignment or partition error");
    }
    out.close();
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n'; return 1; }
