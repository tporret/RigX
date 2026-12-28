#include <clap/clap.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <atomic>

namespace
{
const char* features[] { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, nullptr };
const clap_plugin_descriptor_t descriptor {
    CLAP_VERSION, "audio.rigx.probe", "RigXProbe", "RigX", "", "", "", "1", "", features
};
struct Probe
{
    bool active = false, running = false;
    std::atomic<double> gain { 2 };
    std::atomic<bool> inverted {};
    int pos = 0;
    float delay[2][7] {};
};
Probe& state(const clap_plugin_t* p) { return *static_cast<Probe*>(p->plugin_data); }
const clap_plugin_state_t patch {
    [](const clap_plugin_t* p, const clap_ostream_t* stream)
    {
        const uint8_t flags[] { 0, 0xff, uint8_t(state(p).inverted.load()) };
        const double gain = state(p).gain;
        return stream->write(stream, flags, 3) == 3 && stream->write(stream, &gain, 8) == 8;
    },
    [](const clap_plugin_t* p, const clap_istream_t* stream)
    {
        uint8_t flags[3] {};
        double gain = 0;
        if (stream->read(stream, flags, 3) != 3 || flags[0] || flags[1] != 0xff
            || stream->read(stream, &gain, 8) != 8)
            return false;
        state(p).inverted = flags[2] != 0;
        state(p).gain = gain;
        return true;
    }
};
const clap_plugin_audio_ports_t ports {
    [](const clap_plugin_t*, bool) { return 1u; },
    [](const clap_plugin_t*, uint32_t index, bool, clap_audio_port_info_t* info)
    {
        *info = { 0, "Stereo", CLAP_AUDIO_PORT_IS_MAIN, 2, CLAP_PORT_STEREO, CLAP_INVALID_ID };
        return index == 0;
    }
};
const clap_plugin_latency_t latency { [](const clap_plugin_t*) { return 7u; } };
const clap_plugin_params_t params {
    [](const clap_plugin_t*) { return 1u; },
    [](const clap_plugin_t*, uint32_t i, clap_param_info_t* info)
    {
        *info = { 42, CLAP_PARAM_IS_AUTOMATABLE, nullptr, "Gain", "", 0, 2, 2 };
        return i == 0;
    },
    [](const clap_plugin_t* p, clap_id id, double* v) { *v = state(p).gain; return id == 42; },
    [](const clap_plugin_t*, clap_id, double v, char* text, uint32_t n)
    {
        return std::snprintf(text, n, "%.2f", v) > 0;
    },
    [](const clap_plugin_t*, clap_id, const char*, double*) { return false; },
    [](const clap_plugin_t*, const clap_input_events_t*, const clap_output_events_t*) {}
};
const clap_plugin_t* create(const clap_plugin_factory_t*, const clap_host_t*, const char* id)
{
    if (std::strcmp(id, descriptor.id) != 0)
        return nullptr;
    return new clap_plugin_t {
        &descriptor, new Probe,
        [](const clap_plugin_t*) { return true; },
        [](const clap_plugin_t* p)
        {
            if (state(p).active || state(p).running) std::abort();
            delete &state(p);
            delete p;
        },
        [](const clap_plugin_t* p, double, uint32_t, uint32_t) { state(p).active = true; return true; },
        [](const clap_plugin_t* p) { if (state(p).running) std::abort(); state(p).active = false; },
        [](const clap_plugin_t* p) { state(p).running = true; return state(p).active; },
        [](const clap_plugin_t* p) { state(p).running = false; },
        [](const clap_plugin_t*) {},
        [](const clap_plugin_t* p, const clap_process_t* block) -> clap_process_status
        {
            auto& s = state(p);
            if (block->frames_count && block->audio_inputs->data32[0][0] == 0.8125f)
                s.inverted = true;
            const auto* events = block->in_events;
            for (uint32_t i = 0; i < events->size(events); ++i)
            {
                auto e = *reinterpret_cast<const clap_event_param_value_t*>(events->get(events, i));
                if (e.param_id != 42) return CLAP_PROCESS_ERROR;
                s.gain = e.value;
                if (e.value == 0.5)
                {
                    e.value = s.gain = 0.75;
                    block->out_events->try_push(block->out_events, &e.header);
                }
            }
            for (uint32_t i = 0; i < block->frames_count; ++i)
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    float x = block->audio_inputs->data32[ch][i] * static_cast<float>(s.gain.load());
                    if (s.inverted)
                        x = -x;
                    block->audio_outputs->data32[ch][i] = std::exchange(s.delay[ch][s.pos], x);
                }
                s.pos = (s.pos + 1) % 7;
            }
            return CLAP_PROCESS_CONTINUE;
        },
        [](const clap_plugin_t*, const char* key) -> const void*
        {
            if (! std::strcmp(key, CLAP_EXT_AUDIO_PORTS)) return &ports;
            if (! std::strcmp(key, CLAP_EXT_PARAMS)) return &params;
            if (! std::strcmp(key, CLAP_EXT_LATENCY)) return &latency;
            if (! std::strcmp(key, CLAP_EXT_STATE)) return &patch;
            return nullptr;
        },
        [](const clap_plugin_t*) {}
    };
}
const clap_plugin_factory_t factory {
    [](const clap_plugin_factory_t*) { return 1u; },
    [](const clap_plugin_factory_t*, uint32_t i) { return i == 0 ? &descriptor : nullptr; },
    create
};
}
extern "C" CLAP_EXPORT const clap_plugin_entry_t clap_entry {
    CLAP_VERSION, [](const char*) { return true; }, [] {},
    [](const char* id) -> const void* { return ! std::strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &factory : nullptr; }
};
