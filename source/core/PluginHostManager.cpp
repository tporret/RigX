#include "core/RigAssets.h"
#include "PluginHostManager.h"
#include "ClapHost.h"

namespace rigx
{
namespace
{
class JuceEffect final : public HostedEffect
{
public:
    explicit JuceEffect(std::unique_ptr<juce::AudioPluginInstance> instance) : plugin(std::move(instance)) {}
    ~JuceEffect() override { closeEditor(); release(); }
    bool hasEditor() const override { return plugin->hasEditor(); }
    juce::Result saveState(juce::MemoryBlock& bytes) override
    {
        plugin->getStateInformation(bytes);
        return juce::Result::ok();
    }
    juce::Result loadState(const juce::MemoryBlock& bytes) override
    {
        const auto rate = preparedRate;
        const auto size = preparedSize;
        release();
        plugin->setStateInformation(bytes.getData(), static_cast<int>(bytes.getSize()));
        if (plugin->getTotalNumInputChannels() != inputs || plugin->getTotalNumOutputChannels() != outputs
            || plugin->getParameters().size() != int(params.size()))
            return juce::Result::fail("Plugin patch changed the supported layout.");
        prepare(rate, size);
        return juce::Result::ok();
    }
    juce::AudioProcessorEditor* createEditor() override
    {
        if (! editor)
            editor.reset(plugin->createEditorIfNeeded());
        return editor.get();
    }
    void closeEditor() override
    {
        if (editor)
        {
            plugin->editorBeingDeleted(editor.get());
            editor.reset();
        }
    }
    void release() override
    {
        if (preparedSize)
            plugin->releaseResources();
        preparedSize = 0;
    }

    bool initialise(double rate, int size)
    {
        plugin->disableNonMainBuses();
        auto layout = plugin->getBusesLayout();
        if (layout.inputBuses.isEmpty() || layout.outputBuses.isEmpty())
            return false;
        layout.inputBuses.getReference(0) = layout.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
        if (plugin->checkBusesLayoutSupported(layout))
            plugin->setBusesLayout(layout);
        inputs = plugin->getTotalNumInputChannels();
        outputs = plugin->getTotalNumOutputChannels();
        if (inputs < 1 || inputs > 2 || outputs < 1 || outputs > 2
            || inputs != plugin->getMainBusNumInputChannels() || outputs != plugin->getMainBusNumOutputChannels())
            return false;
        prepare(rate, size);
        for (int i = 0; i < plugin->getParameters().size(); ++i)
        {
            auto* p = plugin->getHostedParameter(i);
            params.push_back({ p->getParameterID(), p->getName(128), p->getLabel(), p->getNumSteps(),
                               p->isBoolean(), p->isMetaParameter() && ! p->isAutomatable(), p->getDefaultValue() });
        }
        return true;
    }

    void prepare(double rate, int size) override
    {
        if (rate == preparedRate && size == preparedSize)
            return;
        release();
        plugin->setRateAndBufferSizeDetails(rate, size);
        plugin->prepareToPlay(rate, size);
        midi.ensureSize(4096);
        // LV2 latency is an output control port populated by the first run.
        if (plugin->getPluginDescription().pluginFormatName == "LV2")
        {
            juce::AudioBuffer<float> silence(std::max(inputs, outputs), size);
            silence.clear();
            plugin->processBlock(silence, midi);
        }
        latency = plugin->getLatencySamples();
        preparedRate = rate;
        preparedSize = size;
    }

    void process(juce::AudioBuffer<float>& audio) noexcept override
    {
        const int n = audio.getNumSamples();
        if (inputs == 1)
        {
            audio.addFrom(0, 0, audio, 1, 0, n);
            audio.applyGain(0, 0, n, 0.5f);
            audio.clear(1, 0, n);
        }
        juce::AudioBuffer<float> view(audio.getArrayOfWritePointers(), std::max(inputs, outputs), n);
        midi.clear();
        plugin->processBlock(view, midi);
        if (outputs == 1)
            audio.copyFrom(1, 0, audio, 0, 0, n);
    }

private:
    float value(int i) const override { return plugin->getParameters()[i]->getValue(); }
    void set(int i, float v) override
    {
        auto* p = plugin->getParameters()[i];
        p->beginChangeGesture();
        p->setValueNotifyingHost(v);
        p->endChangeGesture();
    }
    juce::String text(int i, float v) const override { return plugin->getParameters()[i]->getText(v, 128); }
    std::unique_ptr<juce::AudioPluginInstance> plugin;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::MidiBuffer midi;
    double preparedRate = 0;
    int preparedSize = 0, inputs = 0, outputs = 0;
};
}

PluginHostManager::PluginHostManager()
{
    formats.addDefaultFormats();
   #ifdef RIGX_FIXTURES
    openLibrary({},rigx::rigAssets());
   #else
    openLibrary(juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("RigX"),
                rigx::rigAssets());
   #endif
}

juce::StringArray PluginHostManager::getAvailableFormatNames() const
{
    juce::StringArray names;
    for (int index = 0; index < formats.getNumFormats(); ++index)
        names.add(formats.getFormat(index)->getName());
    names.add("CLAP");
    return names;
}

juce::Result PluginHostManager::readManifests(const juce::File& assets)
{
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread())
        return juce::Result::fail("Scan plugins on the message thread.");
    std::vector<Manifest> parsed;
    for (const auto& file : assets.getChildFile("manifests").findChildFiles(juce::File::findFiles, false, "*.json"))
    {
        Manifest m;
        if (auto result = Manifest::parse(file.loadFileAsString(), m); result.failed())
            return juce::Result::fail(file.getFileName() + ": " + result.getErrorMessage());
        for (const auto& other : parsed)
        {
            if (m.id == other.id)
                return juce::Result::fail("Duplicate manifest ID: " + m.id);
            for (const auto& alias : m.matches)
                if (other.matches.contains(alias, true))
                    return juce::Result::fail("Ambiguous plugin match: " + alias);
        }
        parsed.push_back(std::move(m));
    }
    manifests = std::move(parsed);
    return juce::Result::ok();
}

namespace
{
juce::String fingerprint(const juce::File& file)
{
    auto stamp=[](const juce::File& f)
    {
        return juce::String(f.getLastModificationTime().toMilliseconds())+":"+juce::String(f.getSize());
    };
    if (!file.isDirectory()) return stamp(file);
    juce::StringArray parts;
    for (const auto& child:file.findChildFiles(juce::File::findFiles,true,"*.vst3;*.dll;*.ttl;*.so;*.json;*.dylib"))
        parts.add(child.getFullPathName()+stamp(child));
    parts.sort(false);
    return stamp(file)+":"+juce::String::toHexString(parts.joinIntoString("|").hashCode64());
}
}

juce::Result PluginHostManager::scan(const juce::File& assets, bool system, bool force)
{
    if (auto r=readManifests(assets);r.failed()) return r;
    const auto previous=knownPlugins.getTypes();
    const auto oldStamps=std::move(stamps);
    stamps.clear();
    lv2Paths.clear();
    const auto priorBundles=std::move(lv2Bundles);
    lv2Bundles.clear();
    reused=0;
    knownPlugins.clear();
    const auto reuse=[&](const juce::String& id,const juce::String& stamp)
    {
        stamps[id]=stamp;
        const auto it=oldStamps.find(id);
        if (force || it==oldStamps.end() || it->second!=stamp) return false;
        bool found=false;
        for (const auto& d:previous)
            if (d.fileOrIdentifier==id)
            {
                knownPlugins.addType(d);
                ++reused;
                found=true;
            }
        return found;
    };
    const auto pack = assets.getChildFile("starter_pack");
    auto local=folders;
    if (pack.isDirectory())
        local.add(pack);
    juce::StringArray errors;
    for (auto* format : formats.getFormats())
    {
        auto paths = local;
        const bool lv2 = format->getName() == "LV2";
        if (system)
        {
            paths.addPath(format->getDefaultLocationsToSearch());
            if (lv2)
            {
                auto env = juce::SystemStats::getEnvironmentVariable("LV2_PATH", {});
               #if ! JUCE_WINDOWS
                env = env.replaceCharacter(':', ';');
               #endif
                paths.addPath(juce::FileSearchPath(env));
               #if JUCE_WINDOWS
                for (const auto& key : { "APPDATA", "COMMONPROGRAMFILES" })
                    if (auto dir = juce::SystemStats::getEnvironmentVariable(key, {}); dir.isNotEmpty())
                        paths.addIfNotAlreadyThere(juce::File(dir).getChildFile("LV2"));
               #endif
            }
        }
        if (paths.getNumPaths() == 0)
            continue;
        juce::StringArray candidates;
        juce::String lv2Stamp;
        std::map<juce::String,juce::String> bundleStamps;
        if (lv2)
        {
            juce::Array<juce::File> bundles;
            paths.findChildFiles(bundles,juce::File::findDirectories,true,"*.lv2");
            juce::StringArray versions;
            for (const auto& bundle:bundles)
            {
                paths.addIfNotAlreadyThere(bundle.getParentDirectory());
                const auto stamp=fingerprint(bundle);
                bundleStamps[bundle.getFullPathName()]=stamp;
                versions.add(bundle.getFullPathName()+stamp);
                if (!system) candidates.addIfNotAlreadyThere(bundle.getFullPathName());
            }
            for (const auto& bundle:bundles) lv2Paths.addIfNotAlreadyThere(bundle.getFullPathName());
            versions.sort(false);
            lv2Stamp=juce::String::toHexString(versions.joinIntoString("|").hashCode64());
            if (system && !bundles.isEmpty())
            {
                juce::FileSearchPath roots;
                for (const auto& bundle:bundles) roots.addIfNotAlreadyThere(bundle.getParentDirectory());
                candidates=format->searchPathsForPlugins(roots,true,false);
            }
        }
        else
            candidates = format->searchPathsForPlugins(paths, true, false);
        for (const auto& candidate : candidates)
        {
            if (lv2 && !system)
            {
                // JUCE describes LV2 by URI, even when discovered by bundle path.
                bool cached=false;
                for (const auto& [id,bundle]:priorBundles)
                    if (bundle.getFullPathName()==candidate && reuse(id,bundleStamps[candidate]))
                    {
                        lv2Bundles[id]=bundle;
                        cached=true;
                    }
                if (cached) continue;
            }
            else if (lv2)
            {
                auto stamp=lv2Stamp;
                if (auto old=priorBundles.find(candidate);old!=priorBundles.end()
                    && bundleStamps.count(old->second.getFullPathName()))
                    lv2Bundles[candidate]=old->second;
                else
                    for (auto& path:lv2Paths)
                        if (juce::File(path).getChildFile("manifest.ttl").loadFileAsString().contains("<"+candidate+">"))
                        {
                            lv2Bundles[candidate]=juce::File(path);
                            break;
                        }
                if (auto b=lv2Bundles.find(candidate);b!=lv2Bundles.end())
                    stamp=bundleStamps[b->second.getFullPathName()];
                else if (priorBundles.count(candidate)) continue;
                if (reuse(candidate,stamp)) continue;
            }
            else if (reuse(candidate,fingerprint(juce::File(candidate)))) continue;
            juce::OwnedArray<juce::PluginDescription> found;
            format->findAllTypesForFile(found, candidate);
            if (found.isEmpty())
                errors.add("No plugin description: " + candidate);
            for (const auto* d : found)
            {
                if (lv2 && !system)
                {
                    stamps[d->fileOrIdentifier]=bundleStamps[candidate];
                    lv2Bundles[d->fileOrIdentifier]=juce::File(candidate);
                }
                knownPlugins.addType(*d);
            }
        }
    }
    scanClap(local, system, knownPlugins, errors,[&](const juce::File& file)
    {
        return reuse(file.getFullPathName(),fingerprint(file));
    });
    knownPlugins.sort(juce::KnownPluginList::sortAlphabetically,true);
    if (auto result=saveCache();result.failed()) return result;
    notice.clear();
    return errors.isEmpty() ? juce::Result::ok() : juce::Result::fail(errors.joinIntoString("\n"));
}

std::unique_ptr<HostedEffect> PluginHostManager::create(const juce::PluginDescription& d,
                                                        double rate, int size, juce::String& error)
{
    error.clear();
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread() || rate <= 0 || size < 1)
    {
        error = "Instantiate on the message thread with a valid audio configuration.";
        return {};
    }
    std::unique_ptr<HostedEffect> effect;
    if (unavailable(d))
    {
        error="Missing plugin: "+d.name+". Check folders and Scan FX.";
        return {};
    }
    if (d.pluginFormatName=="LV2")
        for (auto* format:formats.getFormats())
            if (format->getName()=="LV2" && !format->doesPluginStillExist(d))
                for (const auto& bundle:lv2Paths)
                {
                    if (auto source=lv2Bundles.find(d.fileOrIdentifier);source!=lv2Bundles.end()
                        && source->second.getFullPathName()!=bundle) continue;
                    if (!juce::File(bundle).isDirectory()) continue;
                    juce::OwnedArray<juce::PluginDescription> descriptions;
                    format->findAllTypesForFile(descriptions,bundle);
                    if (format->doesPluginStillExist(d)) break;
                }
    if (d.pluginFormatName == "CLAP")
        effect = createClap(d, rate, size, error);
    else if (auto plugin = formats.createPluginInstance(d, rate, size, error))
    {
        auto instance = std::make_unique<JuceEffect>(std::move(plugin));
        if (! instance->initialise(rate, size))
        {
            error = "Only mono/stereo audio effects are supported.";
            return {};
        }
        effect = std::move(instance);
    }
    if (! effect)
    {
        if (error.isEmpty())
            error = "Cannot instantiate " + d.name;
        return {};
    }
    effect->manifest = Manifest::bind(matchFor(d), d.name, effect->parameters());
    return effect;
}

const Manifest* PluginHostManager::matchFor(const juce::PluginDescription& d) const
{
    for (const auto& m : manifests)
        if (m.matches.contains(d.name, true) || m.matches.contains(d.fileOrIdentifier)
            || (d.pluginFormatName == "CLAP" && m.matches.contains(d.descriptiveName))
            || m.matches.contains(d.createIdentifierString()))
        {
            return &m;
        }
    return nullptr;
}

juce::KnownPluginList& PluginHostManager::getKnownPlugins() noexcept
{
    return knownPlugins;
}
}
