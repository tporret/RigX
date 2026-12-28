#include "core/RigSerializer.h"
#include <iostream>
#include "ui/PresetBrowser.h"

int factoryTest()
{
    using namespace rigx;
    auto dir=juce::File(RIGX_ASSETS).getChildFile("starter_pack/Factory");
    auto files=dir.findChildFiles(juce::File::findFiles,false,"*.rigx");
    files.sort();
    if(files.size()!=15) return 1;
    {
        GraphEngine graph;
        PresetBrowser browser(graph);
        browser.changed=[]{};
        browser.folder=dir;
        browser.refresh();
        if(browser.presets!=files) return 11;
    }
    int rendered=0;
    for(auto& f:files)
    {
        auto data=juce::JSON::parse(f);
        int amps=0;
        if(!data["slots"].isArray()) return 2;
        for(auto& slot:*data["slots"].getArray())
        {
            if(slot["type"].toString()=="hosted") return 3;
            if(slot["type"].toString()=="nam") {
                ++amps;
                auto path=slot["a"].toString();
                if(!path.startsWith("factory://")) return 4;
            }
        }
        if(amps!=1) return 5;
        GraphEngine graph;
        graph.prepareToPlay(48000,256);
        auto result=RigSerializer::restore(data,graph,true);
        if(result.failed()) { std::cerr<<f.getFileName()<<" "<<result.getErrorMessage()<<std::endl; return 6; }
        bool missing=false;
        for(auto& slot:graph.getSlots()) {
            if(slot.unavailable.isObject()) missing=true;
            if(slot.type==BuiltInType::nam && slot.bypassed) return 7;
        }
        if(missing) { std::cerr<<"Missing capture for "<<f.getFileName()<<std::endl; continue; }
        juce::AudioBuffer<float> buf(2,256);
        juce::MidiBuffer midi;
        double energy=0,peak=0;
        for(int block=0;block<96;++block)
        {
            for(int i=0;i<256;++i)
            {
                double t=(block*256+i)/48000.;
                float x=float(.14*std::exp(-3*t)*(std::sin(691*t)+.4*std::sin(1382*t)+.2*std::sin(3455*t)));
                for(int c=0;c<2;++c) buf.setSample(c,i,x);
            }
            graph.processBlock(buf,midi);
            if(block<6) continue;
            for(int i=0;i<256;++i) for(int c=0;c<2;++c) {
                double x=buf.getSample(c,i);
                if(!std::isfinite(x)) return 8;
                peak=std::max(peak,std::abs(x));
                energy+=x*x;
            }
        }
        std::cout<<f.getFileName()<<" peak "<<peak<<" rms "<<std::sqrt(energy/46080)<<std::endl;
        if(peak<.0001 || peak>1.0) return 9;
        ++rendered;
        // Exercise normal asynchronous editor loading at a different device rate.
        GraphEngine live;
        live.prepareToPlay(44100,256);
        if(RigSerializer::restore(data,live).failed()) return 12;
        int ready=0;
        for(size_t i=0;i<live.getSlots().size();++i)
            if(live.loading(i)) {
                for(int poll=0;poll<5000;++poll) {
                    if(auto r=live.modelLoadResult(i)) {
                        if(r->failed() || live.getSlot(i)->type!=BuiltInType::nam) return 13;
                        ++ready;
                        break;
                    }
                    juce::Thread::sleep(1);
                }
            }
        if(ready!=1) return 14;
    }
    if(!rendered && !dir.getChildFile("NAM").findChildFiles(juce::File::findFiles,false,"*.nam").size())
        return 77;
    return rendered==15?0:10;
}
