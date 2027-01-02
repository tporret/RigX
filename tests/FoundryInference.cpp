#include <NAM/get_dsp.h>
#ifdef NAM_ENABLE_A2_FAST
#include <NAM/wavenet/a2_fast.h>
#endif
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <typeinfo>
#include <string_view>

namespace {
using Audio=std::vector<float>;
using Json=nlohmann::json;
void require(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
Audio run(const Json& spec, const Audio& signal) {
    auto model=nam::get_dsp(spec,nam::DspLoadOptions{false});
    require(model && model->NumInputChannels()==1 && model->NumOutputChannels()==1,"expected mono");
    model->Reset(48000,512);
    if(spec.at("architecture")=="WaveNet") {
        const bool fast=std::string_view(typeid(*model).name()).find("A2FastModel")!=std::string_view::npos;
#ifdef NAM_ENABLE_A2_FAST
        require(fast,"unexpected generic fallback");
#else
        require(!fast,"reference uses optimized model");
#endif
    }
    Audio in=signal,out(in.size());
    constexpr int blocks[]={1,63,113,257,512};
    for(int i=0,k=0;i<int(in.size());++k) {
        auto* x=in.data()+i;
        auto* y=out.data()+i;
        int n=std::min(blocks[k%5],int(in.size())-i);
        model->process(&x,&y,n);
        i+=n;
    }
    for(float v:out) require(std::isfinite(v),"nonfinite output");
    return out;
}
}
int main(int argc,char** argv) try {
    if(argc!=3 && argc!=4) return 2;
    Audio in(32768);
    for(int i=0;i<16384;++i)
        in[i]=float((i<8192?.04:.6)*(std::sin(.05*i)+.3*std::sin(.17*i)));
    in[0]=.75f;
    if(argc==4) {
        std::ifstream di(argv[3],std::ios::binary|std::ios::ate);
        auto bytes=std::streamoff(di.tellg());
        require(bytes>0 && bytes%4==0 && bytes<200000000,"expected mono 48 kHz float32 DI");
        in.resize(size_t(bytes/4));
        di.seekg(0);
        require(bool(di.read(reinterpret_cast<char*>(in.data()),bytes)),"DI read failed");
        in.resize(in.size()+96000);
    }
    std::ifstream file(argv[1]);
    Json container=Json::parse(file);
    const auto& tiers=container.at("config").at("submodels");
    require(tiers.size()==2,"expected Lite and Full");
    std::filesystem::path dir=argv[2];
    std::filesystem::create_directories(dir);
    const auto path=dir/"generic.f32";
#ifdef NAM_ENABLE_A2_FAST
    std::ifstream ref(path,std::ios::binary);
    std::ofstream csv(dir/"inference.csv");
    csv<<"channels,peak_error,relative_rms\n";
#else
    std::ofstream ref(path,std::ios::binary);
#endif
    for(size_t i=0;i<tiers.size();++i) {
        const auto& spec=tiers[i].at("model");
        auto result=run(spec,in);
        auto bytes=std::streamsize(result.size()*sizeof(float));
#ifdef NAM_ENABLE_A2_FAST
        int channels=0;
        require(nam::wavenet::a2_fast::is_a2_shape(spec.at("config"),&channels)
                && channels==(i?8:3),"unexpected A2 dispatch shape");
        if(i==1) require(result==run(container,in),"default A2 tier differs from Full");
        Audio expected(result.size());
        require(bool(ref.read(reinterpret_cast<char*>(expected.data()),bytes)),"missing generic data");
        double peak=0,error=0,power=0;
        for(size_t j=0;j<result.size();++j) {
            double delta=double(result[j])-expected[j];
            peak=std::max(peak,std::abs(delta));
            error+=delta*delta;
            power+=double(expected[j])*expected[j];
        }
        require(power>1.e-10,"silent reference");
        double relative=std::sqrt(error/power);
        csv<<channels<<','<<peak<<','<<relative<<'\n';
        std::cout<<channels<<" channels, peak error "<<peak<<", relative RMS "<<relative<<std::endl;
        require(peak<1.e-4 && relative<1.e-4,"A2 fast/generic mismatch");
#else
        require(bool(ref.write(reinterpret_cast<const char*>(result.data()),bytes)),"reference write");
#endif
    }
#ifdef NAM_ENABLE_A2_FAST
    csv.close();
    require(bool(csv) && ref.peek()==EOF,"report or reference length");
#else
    ref.close();
    require(bool(ref),"reference flush");
#endif
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
