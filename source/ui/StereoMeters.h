#pragma once
#include "../PluginProcessor.h"
#include "CustomLookAndFeel.h"

class StereoMeters final : public juce::Component, public juce::SettableTooltipClient
{
    struct Channel
    {
        float level=-60, held=-60;
        double until=0;
        bool clip=false;
    };
    std::array<Channel,4> channels;
    double last=0;
    int load=0;
    bool late=false;

    // Give the top 24 dB most of the available width.
    static float position(float db)
    {
        return db < -24 ? (db+60)/120.f : 1.f+juce::jmin(db,0.f)*.7f/24.f;
    }

public:
    StereoMeters()
    {
        setName("Stereo peak meters");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        setTooltip("Sample peaks in dBFS. IN: before input selection. OUT: final stereo mix. "
                   "Amber from -12, red from -3. Click to reset peak holds and clip lights.");
    }

    float inputPeak(int channel) const { return channels[size_t(channel)].held; }

    void update(RigXAudioProcessor& processor,bool missed)
    {
        const auto now=juce::Time::getMillisecondCounterHiRes()*.001;
        const float elapsed=float(now-last);
        last=now;
        const auto previousLoad=load;
        bool dirty=late!=missed;
        load=juce::roundToInt(100.f*juce::jlimit(0.f,1.f,processor.cpu.load()));
        late=missed;
        for (size_t i=0;i<channels.size();++i)
        {
            auto& c=channels[i];
            const auto previous=c;
            const float peak=processor.peaks[i].take();
            const float db=juce::Decibels::gainToDecibels(peak,-60.f);
            c.clip |= peak>=1.f;
            c.level=std::max(db,c.level-30.f*elapsed);
            if (db>=c.held) { c.held=db; c.until=now+1.5; }
            else if (now>c.until) c.held=std::max(c.level,c.held-18.f*elapsed);
            dirty |= previous.level!=c.level || previous.held!=c.held || previous.clip!=c.clip;
        }
        if (dirty || previousLoad!=load) repaint();
    }

    void mouseDown(const juce::MouseEvent&) override
    {
        for (auto& c:channels) { c.clip=false; c.held=c.level; c.until=0; }
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        using namespace palette;
        auto area=getLocalBounds();
        const bool compact=getWidth()<330;
        auto cpu=area.removeFromLeft(44);
        g.setFont(ui::caps(10));
        g.setColour(late?alert:muted);
        g.drawText(late?"LATE":"CPU",cpu.withY(2).withHeight(14),juce::Justification::centred);
        g.setColour(text);
        g.setFont(ui::font(13,true));
        g.drawText(juce::String(load)+"%",cpu.withY(15).withHeight(17),juce::Justification::centred);
        g.setColour(rule);
        g.fillRect(4,35,36,3);
        g.setColour(late || load>=90?alert:load>=70?gold:mint);
        g.fillRect(4,35,36*load/100,3);
        area.removeFromLeft(5);
        for (int side=0;side<2;++side)
        {
            auto box=compact ? area.removeFromTop(23) : area.removeFromLeft(area.getWidth()/(2-side)).reduced(4,0);
            const int x=box.getX()+(compact?34:17);
            const int w=box.getRight()-x-42;
            if (w<8) continue;
            const auto at=[&](float db){return x+juce::roundToInt(w*position(db));};
            const int y=box.getY()+(compact?3:18);
            const int gap=compact?9:14, h=compact?6:9;
            g.setColour(side?gold:mint);
            g.setFont(ui::caps(10));
            g.drawText(side?"OUT":"IN",box.getX(),box.getY(),25,compact?22:14,juce::Justification::centredLeft);
            if (!compact)
            {
                g.setColour(muted);
                g.setFont(ui::font(10,true));
                for (int db:{-24,-12,-6,0})
                {
                    if (w<130 && db==-6) continue;
                    g.drawText(juce::String(db),at(float(db))-11,0,22,14,juce::Justification::centred);
                }
                g.drawText("dBFS",box.getRight()-32,0,32,14,juce::Justification::centredRight);
            }
            for (int ch=0;ch<2;++ch)
            {
                const auto& c=channels[size_t(2*side+ch)];
                const int top=y+ch*gap;
                g.setFont(ui::font(compact?9.f:11.f,true));
                g.setColour(muted);
                g.drawText(ch?"R":"L",x-11,top-3,10,h+6,juce::Justification::centred);
                g.setColour(rule);
                g.fillRect(x,top,w,h);
                const int end=at(c.level);
                for (int j=x;j<end;j+=4)
                {
                    g.setColour(j>=at(-3)?alert:j>=at(-12)?gold:mint);
                    g.fillRect(j,top,std::min(3,end-j),h);
                }
                if (c.held>-60)
                {
                    g.setColour(text);
                    g.fillRect(std::min(x+w-2,at(c.held)),top,2,h);
                }
                g.setColour(c.clip?alert:faint);
                g.fillRect(x+w+3,top,4,h);
                g.setColour(c.clip?alert:c.held>=-12?gold:text);
                g.setFont(ui::font(compact?10.f:12.f,true));
                g.drawText(c.held<=-60?"--":juce::String(c.held,1),x+w+8,top-3,34,h+6,juce::Justification::centredRight);
            }
        }
    }
};
