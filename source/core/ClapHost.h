#pragma once
#include "PluginHostManager.h"

namespace rigx
{
void scanClap(const juce::FileSearchPath&, bool system, juce::KnownPluginList&, juce::StringArray&,
              const std::function<bool(const juce::File&)>& reuse);
std::unique_ptr<HostedEffect> createClap(const juce::PluginDescription&, double, int, juce::String&);
}
