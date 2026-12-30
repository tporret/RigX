#pragma once
#include "../core/RigSerializer.h"

namespace rigx::templates
{
enum Kind { stereo, monoLeft, monoRight, empty, wide, centre, wetDry, wetDryWet, parallel, bass, acoustic, twin, timber };
inline constexpr const char* names[] {
    "Stereo to stereo", "Mono left (1) to stereo", "Mono right (2) to stereo",
    "Empty Serial", "Dual Amp - Hard Left / Right", "Dual Amp - Center Blend",
    "Wet / Dry", "Wet / Dry / Wet", "Parallel Effects", "Bass - Crossover Split", "Acoustic - Dual IR", "TWIN - Dual Amp L/R", "TIMBER - Dual IR"
};

// Prepare everything away from the live rig. Recall uses the regular preset loader.
inline juce::Result make(int kind, int currentInput, juce::var& data,
                         juce::File a = {}, juce::File b = {})
{
    using T = BuiltInType;
    if (kind < stereo || kind > timber) return juce::Result::fail("Unknown template");
    const bool amps = kind == wide || kind == centre || kind == twin;
    const bool triple = kind == wetDryWet || kind == parallel;
    const int layout = triple ? 3 : (amps || (kind >= wide && kind <= bass)) ? 2 : 1;
    auto g = std::make_unique<GraphEngine>();
    if (auto r = g->setTemplate(layout); r.failed()) return r;
    g->inputMode = kind <= monoRight ? kind : currentInput;
    auto& paths = g->paths;
    const auto slot = [&](int branch) { return g->routing().sections.at(size_t(branch+1)).start; };
    if (amps)
    {
        paths[0].mono = paths[1].mono = true;
        if (kind == twin)
        {
            if (auto r = g->selectBuiltIn(0,T::twin); r.failed()) return r;
            g->split.mode = SplitMode::leftRight;
        }
        if (kind == wide || kind == twin)
        {
            paths[0].pan = -1;
            paths[1].pan = 1;
            paths[0].blend = paths[1].blend = 1.f;
        }
    }
    if (kind == bass)
    {
        g->split.mode = SplitMode::crossover;
        g->split.frequencyHz = 180.f;
        paths[0].blend = paths[1].blend = 1.f;
    }
    if (kind == wetDry || triple)
    {
        // Dry on B for wet/dry(/wet), A for the centred parallel sends.
        const int dry = kind == parallel ? 0 : 1;
        const int verb = triple ? 2 : 0;
        paths[dry].blend = .75f;
        paths[verb].blend = .25f;
        if (auto r = g->selectBuiltIn(slot(verb),T::ambientFdnVerb); r.failed()) return r;
        for (auto& control : RigSerializer::bindings(*g,slot(verb),T::ambientFdnVerb,nullptr))
            if (control.id == "mix") control.write(1.f);
        if (triple)
        {
            const int delay = 1-dry;
            paths[delay].blend = .25f;
            if (auto r = g->selectBuiltIn(slot(delay),T::bucketDelay); r.failed()) return r;
            g->effects[slot(delay)].bucketDelay.mix = 1.f;
            if (kind == wetDryWet) { paths[0].pan = -1; paths[2].pan = 1; }
        }
    }
    if (kind == timber)
    {
        if (auto r=g->selectBuiltIn(0,T::timber); r.failed()) return r;
        // Let the user's impulses supply most of the body colour.
        for (auto& c : RigSerializer::bindings(*g,0,T::timber,nullptr))
            if (c.id=="body" || c.id=="distance") c.write(.15f);
    }
    data = RigSerializer::snapshot(*g);
    if (kind == acoustic || kind == timber || (amps && (a != juce::File() || b != juce::File())))
    {
        if (!a.existsAsFile() || !b.existsAsFile())
            return juce::Result::fail("Choose both files to build this rig.");
        for (int i=0; i<(amps ? 2 : 1); ++i)
        {
            const auto index = amps ? slot(i) : size_t(kind==timber ? 1 : 0);
            auto& item = *data["slots"][int(index)].getDynamicObject();
            item.setProperty("type",amps ? "nam" : "dualIR");
            item.setProperty("a",(i ? b : a).getFullPathName());
            if (!amps) item.setProperty("b",b.getFullPathName());
            juce::Array<juce::var> params;
            for (const auto& c : RigSerializer::bindings(*g,index,amps ? T::nam : T::dualIR,nullptr))
                if (c.write)
                {
                    juce::var param(new juce::DynamicObject());
                    param.getDynamicObject()->setProperty("id",c.id);
                    param.getDynamicObject()->setProperty("value",double(c.read()));
                    params.add(param);
                }
            item.setProperty("parameters",params);
        }
    }
    return juce::Result::ok();
}
}
