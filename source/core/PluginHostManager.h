#pragma once

#include "BuiltInNodes.h"
#include <optional>
#include <map>

namespace rigx
{
struct Parameter
{
    juce::String id, name, unit;
    int steps = 0;
    bool toggle = false, readOnly = false;
    float defaultValue = 0;
};

struct Control
{
    int index = -1;
    juce::String id, label, type, unit, format;
};

struct Manifest
{
    juce::String id, displayName, category, theme;
    juce::StringArray matches;
    std::vector<Control> controls;

    static juce::Result parse(const juce::String&, Manifest&);
    static Manifest bind(const Manifest*, const juce::String& name, const std::vector<Parameter>&);
};

class HostedEffect : public SlotProcess
{
public:
    int latencySamples() const noexcept override { return latency; }
    const std::vector<Parameter>& parameters() const noexcept { return params; }
    const Manifest& descriptor() const noexcept { return manifest; }
    std::optional<float> read(int index) const;
    bool write(int index, float normalised);
    juce::String formatted(const Control&) const;
    virtual juce::Result saveState(juce::MemoryBlock&) = 0;
    virtual juce::Result loadState(const juce::MemoryBlock&) = 0;
    virtual bool hasEditor() const { return false; }
    virtual juce::AudioProcessorEditor* createEditor() { return nullptr; }
    virtual void closeEditor() {}
    juce::String choice(int i, float v) const { return text(i, v); }

protected:
    int latency = 0;
    std::vector<Parameter> params;

private:
    friend class PluginHostManager;
    Manifest manifest;
    virtual float value(int) const = 0;
    virtual void set(int, float) = 0;
    virtual juce::String text(int, float) const = 0;
};

class PluginHostManager
{
public:
    PluginHostManager();

    juce::StringArray getAvailableFormatNames() const;
    juce::KnownPluginList& getKnownPlugins() noexcept;
    juce::Result scan(const juce::File& assets, bool includeSystem = true, bool force = false);
    void openLibrary(const juce::File& directory,const juce::File& assets);
    juce::FileSearchPath folders;
    juce::File libraryFolder;
    juce::Result saveFolders() const;
    juce::String notice;
    int reused = 0;
    bool unavailable(const juce::PluginDescription&) const;
    const Manifest* matchFor(const juce::PluginDescription&) const;
    std::unique_ptr<HostedEffect> create(const juce::PluginDescription&, double, int, juce::String& error);

private:
    juce::Result readManifests(const juce::File&);
    juce::Result saveCache() const;
    juce::File cacheDir;
    juce::StringArray lv2Paths;
    std::map<juce::String,juce::File> lv2Bundles;
    std::map<juce::String,juce::String> stamps;
    juce::AudioPluginFormatManager formats;
    juce::KnownPluginList knownPlugins;
    std::vector<Manifest> manifests;
};
}
