#pragma once

#include "GraphEngine.h"
#include <juce_core/juce_core.h>

namespace rigx
{
struct Binding
{
    juce::String id, label, type;
    juce::StringArray choices;
    std::function<float()> read;
    std::function<void(float)> write;
    std::function<juce::String()> display;
    juce::AudioProcessorParameter* automation = nullptr;
    // Convert a number in the faceplate's units to the stored 0..1 value.
    std::function<float(float)> normalise {};
    float fromNumber(float x) const { return normalise ? normalise(x) : x; }
};

class RigSerializer
{
public:
    // Full snapshots and hosted patch data are captured on the message thread.
    static std::vector<Binding> bindings(GraphEngine&, std::size_t, BuiltInType, HostedEffect*, int width = 0);
    static std::vector<float> defaults(GraphEngine&,size_t,BuiltInType,HostedEffect*);
    // Read-only lookup for editor previews. Unknown names have no faceplate.
    static BuiltInType previewType(const juce::String&);
    static juce::var snapshot(GraphEngine&);
    static juce::Result restore(const juce::var&, GraphEngine&, bool hostRecall=false);
    static juce::Result capture(GraphEngine&,juce::var&);
    static juce::Result save(const juce::File&, GraphEngine&);
    static juce::var serialize(const GraphEngine& graph);
    static bool deserialize(const juce::var& data, GraphEngine& graph);
};
}
