#pragma once
#include "RigAssets.h"
#include <vector>

namespace rigx
{
class AssetCatalog
{
public:
    enum class Kind { rig, nam, aidax, impulse, plugin, unknown };
    enum class Health { unchecked, ready, missing, changed, unreadable };
    struct Asset
    {
        juce::File file;
        Kind kind=Kind::unknown;
        bool factory=false;
        juce::String id,creator,source,distribution,expected,digest,duplicateOf;
        Health health=Health::unchecked;
    };
    struct Dependency
    {
        int slot;
        Kind kind;
        juce::String field,reference;
        juce::File file;
        bool available;
    };
    explicit AssetCatalog(juce::File personal,juce::File factoryRoot=rigAssets().getChildFile("starter_pack/Factory"));
    juce::Result discover();
    // Explicit disk audit only. Never hash on the audio thread or on editor refresh.
    void verify();
    std::vector<Asset> entries;
    static Kind classify(const juce::File&);
    static juce::String digest(const juce::File&);
    juce::File resolve(const juce::String&,const juce::File& rig={}) const;
    void addReferences(juce::var&,const juce::File& rig) const;
    void resolveReferences(juce::var&,const juce::File& rig) const;
    std::vector<Dependency> dependencies(const juce::var&,const juce::File& rig,
                                         const juce::StringArray& availablePlugins) const;
private:
    juce::Result discoverFactory();
    juce::File factory,user;
    juce::String portable(const juce::File&,const juce::File&) const;
    juce::File locate(const juce::var&,const char*,const juce::File&) const;
};
}
