#include "ClapHost.h"
#include <clap/clap.h>
#include <deque>
#include <map>

namespace rigx
{
namespace
{
struct Module
{
    explicit Module(const juce::String& path)
    {
        if (! lib.open(path))
            return;
        auto* e = static_cast<const clap_plugin_entry_t*>(lib.getFunction("clap_entry"));
        if (! e || ! clap_version_is_compatible(e->clap_version) || ! e->init(path.toRawUTF8()))
            return;
        entry = e;
        factory = static_cast<const clap_plugin_factory_t*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
    }
    ~Module() { if (entry) entry->deinit(); }
    juce::DynamicLibrary lib;
    const clap_plugin_entry_t* entry = nullptr;
    const clap_plugin_factory_t* factory = nullptr;
};

std::shared_ptr<Module> openModule(const juce::String& path)
{
    // Main-thread cache: multiple instances must share one init/deinit pair.
    static std::map<juce::String, std::weak_ptr<Module>> modules;
    auto& weak = modules[path];
    auto result = weak.lock();
    if (! result)
        weak = result = std::make_shared<Module>(path);
    return result;
}

struct Binding
{
    clap_param_info_t info {};
    std::atomic<float> current { 0 }, pending { -1 };
    float normalise(double v) const
    {
        return static_cast<float>((v - info.min_value) / (info.max_value - info.min_value));
    }
    double plain(float v) const { return std::lerp(info.min_value, info.max_value, double(v)); }
};

class ClapEffect final : public HostedEffect, private juce::Timer
{
public:
    explicit ClapEffect(std::shared_ptr<Module> m) : module(std::move(m)) {}
    ~ClapEffect() override
    {
        stopTimer();
        if (plugin)
        {
            deactivate();
            plugin->destroy(plugin);
        }
    }

    bool initialise(const juce::String& id, double rate, int size)
    {
        const auto* factory = module->factory;
        if (! factory)
            return false;
        plugin = factory->create_plugin(factory, &host, id.toRawUTF8());
        if (! plugin || ! plugin->init(plugin))
            return false;
        auto* ports = static_cast<const clap_plugin_audio_ports_t*>(plugin->get_extension(plugin, CLAP_EXT_AUDIO_PORTS));
        if (! ports || ports->count(plugin, true) != 1 || ports->count(plugin, false) != 1)
            return false;
        clap_audio_port_info_t in {}, out {};
        if (! ports->get(plugin, 0, true, &in) || ! ports->get(plugin, 0, false, &out)
            || in.channel_count < 1 || in.channel_count > 2 || out.channel_count < 1 || out.channel_count > 2)
            return false;
        inputs = in.channel_count;
        outputs = out.channel_count;
        ext = static_cast<const clap_plugin_params_t*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
        state = static_cast<const clap_plugin_state_t*>(plugin->get_extension(plugin, CLAP_EXT_STATE));
        if (ext)
        {
            bindings.resize(ext->count(plugin));
            events.resize(bindings.size());
            for (uint32_t i = 0; i < bindings.size(); ++i)
            {
                auto& b = bindings[i];
                auto& p = b.info;
                double v = 0;
                if (! ext->get_info(plugin, i, &p) || ! (p.max_value > p.min_value)
                    || ! ext->get_value(plugin, p.id, &v))
                    return false;
                b.current = b.normalise(v);
                const bool stepped = (p.flags & CLAP_PARAM_IS_STEPPED) != 0;
                const auto range = p.max_value - p.min_value;
                const int steps = stepped && range < INT_MAX - 1 ? static_cast<int>(range) + 1 : 0;
                params.push_back({ juce::String(p.id), juce::String::fromUTF8(p.name), {}, steps,
                                   steps == 2, (p.flags & CLAP_PARAM_IS_READONLY) != 0, b.normalise(p.default_value) });
            }
        }
        prepare(rate, size);
        startTimerHz(30);
        return active;
    }

    void prepare(double rate, int size) override
    {
        if (active && sampleRate == rate && maxSize == size)
            return;
        deactivate();
        failed = false;
        reported = false;
        sampleRate = rate;
        maxSize = size;
        scratch.setSize(3, size);
        active = plugin->activate(plugin, rate, 1, static_cast<uint32_t>(size));
        if (! active)
        {
            juce::Logger::writeToLog("RigX: CLAP activation failed.");
            return;
        }
        if (auto* p = static_cast<const clap_plugin_latency_t*>(plugin->get_extension(plugin, CLAP_EXT_LATENCY)))
            latency = static_cast<int>(p->get(plugin));
    }

    void release() override { deactivate(); }
    juce::Result saveState(juce::MemoryBlock& bytes) override
    {
        if (! state)
            return juce::Result::ok(); // Parameter-only CLAP effect.
        juce::MemoryOutputStream output(bytes, false);
        const clap_ostream_t stream { &output, [](const clap_ostream_t* s, const void* data, uint64_t n) -> int64_t
        {
            auto& out = *static_cast<juce::MemoryOutputStream*>(s->ctx);
            if (n > INT_MAX - out.getDataSize() || ! out.write(data, static_cast<std::size_t>(n)))
                return -1;
            return static_cast<int64_t>(n);
        } };
        if (! state->save(plugin, &stream))
            return juce::Result::fail("CLAP state save failed.");
        return juce::Result::ok();
    }
    juce::Result loadState(const juce::MemoryBlock& bytes) override
    {
        if (! state)
            return juce::Result::fail("CLAP state extension unavailable.");
        deactivate();
        juce::MemoryInputStream input(bytes, false);
        const clap_istream_t stream { &input, [](const clap_istream_t* s, void* data, uint64_t n) -> int64_t
        {
            return static_cast<juce::MemoryInputStream*>(s->ctx)->read(data, int(std::min<uint64_t>(n, INT_MAX)));
        } };
        if (! state->load(plugin, &stream))
            return juce::Result::fail("CLAP rejected saved patch.");
        if (ext && ext->count(plugin) != bindings.size())
            return juce::Result::fail("CLAP patch changed parameter layout.");
        for (auto& b : bindings)
        {
            double v = 0;
            if (! ext->get_value(plugin, b.info.id, &v) || ! std::isfinite(v))
                return juce::Result::fail("Invalid CLAP patch parameter.");
            b.current = b.normalise(v);
            b.pending = -1;
        }
        prepare(sampleRate, maxSize);
        return active ? juce::Result::ok() : juce::Result::fail("CLAP reactivation failed.");
    }
    void process(juce::AudioBuffer<float>& audio) noexcept override
    {
        if (! active || failed.load())
            return;
        if (! processing && ! (processing = plugin->start_processing(plugin)))
        {
            failed = true;
            return;
        }
        eventCount = 0;
        for (auto& b : bindings)
        {
            const float v = b.pending.exchange(-1);
            if (v >= 0)
            {
                b.current = v;
                events[eventCount++] = { { sizeof(clap_event_param_value_t), 0, CLAP_CORE_EVENT_SPACE_ID,
                                            CLAP_EVENT_PARAM_VALUE, 0 },
                                          b.info.id, b.info.cookie, -1, -1, -1, -1, b.plain(v) };
            }
        }
        const int n = audio.getNumSamples();
        float* in[] { audio.getWritePointer(0), audio.getWritePointer(1) };
        float* out[] { scratch.getWritePointer(0), scratch.getWritePointer(1) };
        if (inputs == 1)
        {
            scratch.copyFrom(2, 0, audio, 0, 0, n);
            scratch.addFrom(2, 0, audio, 1, 0, n);
            scratch.applyGain(2, 0, n, 0.5f);
            in[0] = scratch.getWritePointer(2);
        }
        clap_audio_buffer_t input { in, nullptr, inputs, 0, 0 };
        clap_audio_buffer_t output { out, nullptr, outputs, 0, 0 };
        clap_process_t block { -1, static_cast<uint32_t>(n), nullptr, &input, &output, 1, 1, &inEvents, &outEvents };
        if (plugin->process(plugin, &block) == CLAP_PROCESS_ERROR)
        {
            failed = true;
            return;
        }
        for (int ch = 0; ch < 2; ++ch)
            audio.copyFrom(ch, 0, scratch, outputs == 1 ? 0 : ch, 0, n);
    }

private:
    void deactivate()
    {
        if (processing)
            plugin->stop_processing(plugin);
        if (active)
            plugin->deactivate(plugin);
        processing = active = false;
    }
    float value(int i) const override
    {
        const auto& b = bindings[i];
        const auto requested = b.pending.load();
        return requested >= 0 ? requested : b.current.load();
    }
    void set(int i, float v) override
    {
        bindings[i].pending = v;
    }
    juce::String text(int i, float v) const override
    {
        char result[256] {};
        const auto& b = bindings[i];
        const auto native = b.plain(v);
        return ext->value_to_text(plugin, b.info.id, native, result, sizeof(result))
             ? juce::String::fromUTF8(result) : juce::String(native, 2);
    }
    void timerCallback() override
    {
        if (callback.exchange(false))
            plugin->on_main_thread(plugin);
        if (restart.exchange(false))
            juce::Logger::writeToLog("RigX: CLAP restart requested; reload this slot.");
        if (failed && ! reported)
        {
            reported = true;
            juce::Logger::writeToLog("RigX: CLAP processing failed; slot is passing dry audio.");
        }
    }
    std::shared_ptr<Module> module;
    const clap_plugin_t* plugin = nullptr;
    const clap_plugin_params_t* ext = nullptr;
    const clap_plugin_state_t* state = nullptr;
    std::deque<Binding> bindings;
    std::vector<clap_event_param_value_t> events;
    uint32_t inputs = 0, outputs = 0, eventCount = 0;
    double sampleRate = 0;
    int maxSize = 0;
    bool active = false, processing = false, reported = false;
    std::atomic<bool> callback {}, restart {}, failed {};
    juce::AudioBuffer<float> scratch;
    clap_host_params_t hostParams {
        [](const clap_host_t* h, clap_param_rescan_flags flags)
        {
            auto& self = *static_cast<ClapEffect*>(h->host_data);
            if (flags & CLAP_PARAM_RESCAN_ALL)
                self.restart = true;
            else if ((flags & CLAP_PARAM_RESCAN_VALUES) && self.ext)
                for (auto& b : self.bindings)
                {
                    double v = 0;
                    if (self.ext->get_value(self.plugin, b.info.id, &v))
                        b.current = b.normalise(v);
                }
        },
        [](const clap_host_t*, clap_id, clap_param_clear_flags) {},
        [](const clap_host_t*) {} // Active effects receive process() on every rendered block.
    };
    clap_host_t host {
        CLAP_VERSION, this, "RigX", "RigX", "https://www.porretto.com/rigx-guitar-plugin/", RIGX_VERSION_STRING,
        [](const clap_host_t* h, const char* key) -> const void*
        {
            return ! std::strcmp(key, CLAP_EXT_PARAMS) ? &static_cast<ClapEffect*>(h->host_data)->hostParams : nullptr;
        },
        [](const clap_host_t* h) { static_cast<ClapEffect*>(h->host_data)->restart = true; },
        [](const clap_host_t*) {},
        [](const clap_host_t* h) { static_cast<ClapEffect*>(h->host_data)->callback = true; }
    };
    clap_input_events_t inEvents {
        this,
        [](const clap_input_events_t* list) { return static_cast<ClapEffect*>(list->ctx)->eventCount; },
        [](const clap_input_events_t* list, uint32_t index) -> const clap_event_header_t*
        {
            auto& self = *static_cast<ClapEffect*>(list->ctx);
            return index < self.eventCount ? &self.events[index].header : nullptr;
        }
    };
    clap_output_events_t outEvents {
        this, [](const clap_output_events_t* list, const clap_event_header_t* event)
        {
            if (event->space_id != CLAP_CORE_EVENT_SPACE_ID || event->type != CLAP_EVENT_PARAM_VALUE
                || event->size < sizeof(clap_event_param_value_t))
                return false;
            const auto& v = *reinterpret_cast<const clap_event_param_value_t*>(event);
            for (auto& b : static_cast<ClapEffect*>(list->ctx)->bindings)
                if (b.info.id == v.param_id)
                {
                    b.current = b.normalise(v.value);
                    return true;
                }
            return false;
        }
    };
};
}

void scanClap(const juce::FileSearchPath& local, bool system, juce::KnownPluginList& known, juce::StringArray& errors,
              const std::function<bool(const juce::File&)>& reuse)
{
    auto paths = local;
    if (system)
    {
        auto env = juce::SystemStats::getEnvironmentVariable("CLAP_PATH", {});
       #if JUCE_WINDOWS
        for (const auto& key : { "COMMONPROGRAMFILES", "LOCALAPPDATA" })
            if (auto dir = juce::SystemStats::getEnvironmentVariable(key, {}); dir.isNotEmpty())
                paths.add(juce::File(dir).getChildFile(std::strcmp(key, "LOCALAPPDATA") == 0 ? "Programs\\Common\\CLAP" : "CLAP"));
       #else
        env = env.replaceCharacter(':', ';');
        paths.addPath(juce::FileSearchPath("~/.clap;/usr/local/lib/clap;/usr/lib/clap"));
       #endif
        paths.addPath(juce::FileSearchPath(env));
    }
    juce::Array<juce::File> files;
    paths.findChildFiles(files, juce::File::findFiles, true, "*.clap");
    for (const auto& file : files)
    {
        if (reuse(file)) continue;
        auto module = openModule(file.getFullPathName());
        auto* f = module->factory;
        if (! f)
        {
            errors.add("Invalid CLAP: " + file.getFullPathName());
            continue;
        }
        for (uint32_t i = 0; i < f->get_plugin_count(f); ++i)
        {
            const auto* descriptor = f->get_plugin_descriptor(f, i);
            if (! descriptor || ! descriptor->id || ! descriptor->name
                || ! clap_version_is_compatible(descriptor->clap_version))
            {
                errors.add("Unsupported CLAP descriptor: " + file.getFullPathName());
                continue;
            }
            juce::PluginDescription d;
            d.name = juce::String::fromUTF8(descriptor->name);
            d.descriptiveName = juce::String::fromUTF8(descriptor->id);
            d.pluginFormatName = "CLAP";
            d.fileOrIdentifier = file.getFullPathName();
            d.uniqueId = d.descriptiveName.hashCode();
            if (descriptor->vendor) d.manufacturerName = juce::String::fromUTF8(descriptor->vendor);
            if (descriptor->version) d.version = juce::String::fromUTF8(descriptor->version);
            known.addType(d);
        }
    }
}

std::unique_ptr<HostedEffect> createClap(const juce::PluginDescription& d, double rate, int size, juce::String& error)
{
    auto effect = std::make_unique<ClapEffect>(openModule(d.fileOrIdentifier));
    if (! effect->initialise(d.descriptiveName, rate, size))
    {
        error = "Cannot initialise mono/stereo CLAP effect " + d.name;
        return {};
    }
    return effect;
}
}
