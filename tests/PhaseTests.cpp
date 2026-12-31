#include "PluginProcessor.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>

void startJamAllocationCheck(int&);
void endJamAllocationCheck();
void trackRealtimeFrees(int*);
namespace {
using namespace rigx;
using Audio=juce::AudioBuffer<float>;
using Complex=std::complex<double>;
constexpr double pi=juce::MathConstants<double>::pi;
void require(bool ok,const char* why) {if(!ok) throw std::runtime_error(why);}
template<class Fn> void checked(Fn fn) {
    int a=0,d=0;
    startJamAllocationCheck(a);
    trackRealtimeFrees(&d);
    fn();
    trackRealtimeFrees(nullptr);
    endJamAllocationCheck();
    require(!a&&!d,"Heap activity during phase probe");
}
struct Delay final : SlotProcess {
    Audio ring;
    int pos=0;
    explicit Delay(int n):ring(2,n) {}
    int latencySamples() const noexcept override {return ring.getNumSamples();}
    void prepare(double,int) override {ring.clear();pos=0;}
    void process(Audio& audio) noexcept override {
        for(int i=0;i<audio.getNumSamples();++i) {
            for(int ch=0;ch<2;++ch)
                std::swap(audio.getWritePointer(ch)[i],ring.getWritePointer(ch)[pos]);
            if(++pos==latencySamples()) pos=0;
        }
    }
};
constexpr int delays[]={3,257,17,83,509,29,131,7,71,11};
int expected(int layout) {
    if(layout==1) return delays[0];
    if(layout==9) return 3+257+83+509+131;
    if(layout==10) return 3+std::max(257,17+509)+29;
    return delays[0]+*std::max_element(delays+1,delays+1+layout)+delays[layout+1];
}
float input(int i,int ch) {
    if(i<0 || i>=3072) return 0;
    if(i<64) return i==ch*11?.5f:0.f;
    return float((i*(ch?47:31)+17)%251-125)/1024;
}
void routing(std::ostream& out,int rate) {
    RigXAudioProcessor p;
    p.setRateAndBufferSizeDetails(rate,512);
    p.prepareToPlay(rate,512);
    auto& g=p.getGraphEngine();
    Audio storage(2,512);
    juce::MidiBuffer midi;
    for(int layout=1;layout<=10;++layout) {
        require(g.setTemplate(layout).wasOk(),"Template");
        const auto& sections=g.routing().sections;
        for(size_t j=0;j<sections.size();++j)
            require(g.replaceSlot(sections[j].start,std::make_unique<Delay>(delays[j])),"Install delay");
        for(bool master:{false,true}) {
            g.setMasterEnabled(master);
            int latency=expected(layout)+(master?128:0);
            require(g.getLatencySamples()==latency && p.getLatencySamples()==latency,"Host latency");
            for(int block:{16,64,512,0}) {
                constexpr int sizes[]={1,7,37,127,511,13,63};
                int index=0,arrival=-1;
                float error=0;
                for(int t=0;t<4608;) {
                    if(t==1024 || t==2048)
                        for(auto& section:sections) g.setSlotBypassed(section.start,t==1024);
                    int stop=t<1024?1024:t<2048?2048:4608;
                    int n=std::min(stop-t,block?block:sizes[index++%7]);
                    Audio chunk(storage.getArrayOfWritePointers(),2,n);
                    for(int ch=0;ch<2;++ch) for(int i=0;i<n;++i)
                        chunk.setSample(ch,i,input(t+i,ch));
                    checked([&]{p.processBlock(chunk,midi);});
                    for(int ch=0;ch<2;++ch) for(int i=0;i<n;++i) {
                        float v=chunk.getSample(ch,i);
                        require(std::isfinite(v),"Invalid graph output");
                        if(ch==0 && arrival<0 && v>.45f) arrival=t+i;
                        error=std::max(error,std::abs(v-input(t+i-latency,ch)));
                    }
                    t+=n;
                }
                out<<"routing,"<<rate<<','<<layout<<','<<block<<','<<master<<','<<latency<<','<<arrival<<','<<error<<",,,\n";
                if(arrival!=latency || error>1.e-6f) {
                    std::cerr<<rate<<" layout "<<layout<<" frames "<<block<<" expected "<<latency<<" arrived "<<arrival<<" error "<<error<<std::endl;
                    throw std::runtime_error("Stereo delayed reference mismatch");
                }
            }
        }
        g.setMasterEnabled(false);
        for(auto& section:sections) require(g.replaceSlot(section.start,nullptr),"Remove delay");
        require(p.getLatencySamples()==0,"Stale host latency");
    }
}

void response(std::ostream& out,const char* tag,int rate,int hz,Complex h) {
    out<<tag<<','<<rate<<",,,,,,,"<<hz<<','<<20*std::log10(std::max(1.e-9,std::abs(h)))<<',';
    if(std::abs(h)>1.e-6) out<<std::arg(h)*180/pi;
    out<<'\n';
}
// Invert the shorter branch only after verifying constructive summation.
// The NAM pedal's dry leg still uses its rate-converter latency.
void mixed(std::ostream& out) {
    RigXAudioProcessor p;
    p.setRateAndBufferSizeDetails(44100,127);
    p.prepareToPlay(44100,127);
    auto& g=p.getGraphEngine();
    auto& host=g.pluginHost();
    require(host.scan(juce::File(RIGX_FIXTURES),false).wasOk(),"Probe scan");
    for(const auto& d:host.getKnownPlugins().getTypes())
        if(d.name=="RigXProbe" && d.pluginFormatName=="VST3")
            require(g.insertPlugin(3,d).wasOk(),"VST3 insert");
    require(g.hostedEffect(3) && p.getLatencySamples()==7,"Probe latency");
    require(g.selectBuiltIn(4,BuiltInType::transpose).wasOk(),"Transpose");
    g.effects[4].spatial.set(58,.5f);
    g.models[6].pedalMix=0;
    require(g.selectBuiltIn(6,BuiltInType::namPedal,juce::File(RIGX_A2_FILE)).wasOk(),"NAM queue");
    bool ready=false;
    for(int i=0;i<15000;++i) {
        if(auto result=g.modelLoadResult(6)) {ready=result->wasOk();break;}
        juce::Thread::sleep(2);
    }
    require(ready && g.getLatencySamples()==1031 && p.getLatencySamples()==1031,"Mixed PDC");
    Audio a(2,127);
    juce::MidiBuffer midi;
    for(bool invert:{false,true}) {
        g.paths[1].invert=invert;
        float error=0;
        int arrival=-1;
        for(int b=-24;b<40;++b) {
            for(int ch=0;ch<2;++ch) for(int i=0;i<127;++i)
                a.setSample(ch,i,input(127*b+i,ch));
            p.processBlock(a,midi);
            if(b<0) continue;
            for(int ch=0;ch<2;++ch) for(int i=0;i<127;++i) {
                float v=a.getSample(ch,i);
                require(std::isfinite(v),"Mixed output");
                if(ch==0 && arrival<0 && v>.45f) arrival=b*127+i;
                float ref=invert?0.f:input(127*b+i-1031,ch);
                error=std::max(error,std::abs(v-ref));
            }
        }
        out<<(invert?"mixed_null":"mixed_sum")<<",44100,2,127,0,1031,"<<arrival<<','<<error<<",,,\n";
        std::cout<<"Mixed path invert "<<invert<<" arrival "<<arrival<<" error "<<error<<std::endl;
        require(error<1.e-6f && arrival==(invert?-1:1031),"Mixed path mismatch");
    }
    require(g.clearSlot(3) && g.clearSlot(4) && p.getLatencySamples()>0 &&
            p.getLatencySamples()<1031,"Missing NAM conversion latency");
}

Complex project(const Audio& ir,int hz,int rate) {
    Complex sum{};
    for(int i=0;i<ir.getNumSamples();++i)
        sum+=double(ir.getSample(0,i))*std::polar(1.,-2*pi*hz*i/rate);
    return sum;
}
void crossover(std::ostream& out,int rate) {
    RoutingSettings settings;
    settings.split.mode=SplitMode::crossover;
    settings.split.frequencyHz=1000;
    SplitterNode split(settings,2);
    split.prepareToPlay(rate,64);
    Audio ir(4,8192);
    ir.clear(); ir.setSample(0,0,1);
    juce::MidiBuffer midi;
    for(int pos=0;pos<8192;pos+=64) {
        Audio chunk(ir.getArrayOfWritePointers(),4,pos,64);
        split.processBlock(chunk,midi);
    }
    ir.addFrom(0,0,ir,2,0,8192);
    for(int hz:{50,100,250,500,750,1000,1250,2000,4000,8000,16000,20000}) {
        auto h=project(ir,hz,rate);
        response(out,"crossover_sum",rate,hz,h);
        require(std::abs(std::abs(h)-1)<.0001,"Crossover magnitude");
        if(hz==1000) require(std::abs(h+1.)<.0001,"Crossover phase");
    }
}

void impulse(const juce::File& file,int offset) {
    auto stream=file.createOutputStream();
    require(stream!=nullptr,"IR stream");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(),48000,1,24,{},0));
    require(writer!=nullptr,"IR writer");
    stream.release();
    Audio ir(1,2048);
    ir.clear();ir.setSample(0,offset,.5f);
    require(writer->writeFromAudioSampleBuffer(ir,0,2048),"Write IR");
}
void cabinet(std::ostream& out,const juce::File& a,const juce::File& b,bool invert) {
    CabinetSettings s;
    s.invertB=invert;
    IRLoaderNode cab(s);
    require(cab.load(a,b).wasOk(),"Cab load");
    cab.prepare(48000,64);
    Audio ir(2,2048);
    ir.clear();ir.setSample(0,0,1);
    for(int pos=0;pos<2048;pos+=64) {
        Audio chunk(ir.getArrayOfWritePointers(),2,pos,64);
        cab.process(chunk);
    }
    for(int hz:{100,500,1000,2000,3000,4000,6000,9000,12000,15000,18000}) {
        auto h=project(ir,hz,48000);
        response(out,invert?"cab_inverted":"cab_offset8",48000,hz,h);
        auto target=invert?Complex{}:.25*(1.+std::polar(1.,-2*pi*hz*8/48000));
        require(std::abs(h-target)<1.e-6,"Cab phase mismatch");
    }
}
float stale(std::ostream& out,const juce::File& file,bool baked) {
    GraphEngine g;
    g.prepareToPlay(48000,64);
    require(g.setTemplate(1).wasOk() && g.selectBuiltIn(0,BuiltInType::dualIR,file,file).wasOk(),"Cab setup");
    Audio audio(2,64);
    juce::MidiBuffer midi;
    float peak=0;
    float freshError=0;
    for(int n=0;n<160;++n) {
        if(n==2 || n==64) {
            if(baked) g.cabinets[0].captureIncludesCab=n==2;
            else g.setSlotBypassed(0,n==2);
        }
        audio.clear();
        if(n==1 || n==112) audio.setSample(0,0,1.f);
        checked([&]{g.processBlock(audio,midi);});
        if(n>=64 && n<112) peak=std::max(peak,audio.getMagnitude(0,64));
        if(n>=112) for(int i=0;i<64;++i) {
            const float target=(n-112)*64+i==1792?.5f:0.f;
            freshError=std::max(freshError,std::abs(audio.getSample(0,i)-target));
        }
    }
    require(freshError<1.e-6f,"Cabinet failed to resume with original IR timing");
    out<<(baked?"cab_baked":"cab_bypass")<<",48000,1,64,0,0,,"<<peak<<",,,\n";
    return peak;
}
}
int phaseTests(const char* path) try {
    juce::ScopedNoDenormals guard;
    std::ofstream out(path);
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out<<std::setprecision(10)<<"probe,rate,layout,block,master,expected_samples,arrival_samples,max_error,hz,magnitude_db,phase_deg\n";
    for(int rate:{44100,48000,88200,96000,192000}) {
        std::cout<<rate<<std::endl;
        routing(out,rate);
        crossover(out,rate);
    }
    mixed(out);
    juce::TemporaryFile a(".wav"),b(".wav"),late(".wav");
    impulse(a.getFile(),0);impulse(b.getFile(),8);impulse(late.getFile(),1792);
    cabinet(out,a.getFile(),b.getFile(),false);
    cabinet(out,a.getFile(),a.getFile(),true);
    auto x=stale(out,late.getFile(),false), y=stale(out,late.getFile(),true);
    std::cout<<"Residual after slot and baked-cab bypass: "<<x<<", "<<y<<std::endl;
    out.close();
    require(x<1.e-6f && y<1.e-6f,"Stale cabinet response");
    return 0;
} catch(const std::exception& e) {
    std::cerr<<e.what()<<std::endl;
    return 1;
}
