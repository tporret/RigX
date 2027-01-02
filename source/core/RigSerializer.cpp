#include "AssetCatalog.h"
#include "RigSerializer.h"

namespace rigx
{
namespace {
struct FactoryValues {
    NativeSettings effects;
    GateSettings gate;
    CabinetSettings cab;
    ReverbIRSettings verb;
    ModelSettings model;
    RoutingSettings routing;
};
std::vector<Binding> collectBindings(GraphEngine& graph, std::size_t i, BuiltInType type,
                                     HostedEffect* fx, int width, FactoryValues* initial)
{
    std::vector<Binding> list;
    if (fx)
    {
        for (const auto& c : fx->descriptor().controls)
        {
            const auto& p = fx->parameters()[static_cast<std::size_t>(c.index)];
            Binding b;
            b.id = c.id.isEmpty() ? "#" + juce::String(c.index) : c.id;
            b.label = c.label;
            b.type = c.type;
            if (b.type == "selector")
            {
                if (p.steps > 1 && p.steps <= 512)
                    for (int j = 0; j < p.steps; ++j)
                    {
                        auto text = fx->choice(c.index, float(j) / float(p.steps - 1));
                        b.choices.add(text.isEmpty() ? juce::String(j + 1) : text);
                    }
                else
                    b.type = "slider";
            }
            b.read = [fx, c] { return fx->read(c.index).value_or(0.0f); };
            if (! p.readOnly)
                b.write = [fx, c](float v) { fx->write(c.index, v); };
            b.display = [fx, c] { return fx->formatted(c); };
            list.push_back(std::move(b));
        }
        return list;
    }
    auto knob = [&](juce::String label, std::atomic<float>& value, float lo, float hi, juce::String unit)
    {
        list.push_back({ label, label, "knob", {},
            [=, &value] { return juce::jlimit(0.f, 1.f, (value.load() - lo) / (hi - lo)); },
            [=, &value](float v) { value = lo + v * (hi - lo); },
            [unit, &value] { return juce::String(value.load(), 2) + unit; }, nullptr,
            [lo,hi](float x){return (x-lo)/(hi-lo);} });
    };
    auto toggle = [&](juce::String label, std::atomic<bool>& value)
    {
        list.push_back({ label, label, "toggle", {},
            [&value] { return value.load() ? 1.f : 0.f; },
            [&value](float v) { value = v >= 0.5f; },
            [&value] { return juce::String(value.load() ? "On" : "Off"); } });
    };
    if (type == BuiltInType::splitter || type == BuiltInType::mixer)
    {
        const auto group = (i - GraphEngine::splitPosition) / 2;
        auto& settings = initial ? initial->routing : graph.groups.at(group);
        if (! width)
            width = graph.routing().branches[group];
        if (type == BuiltInType::splitter && width == 2)
        {
            auto& mode = settings.split.mode;
            list.push_back({ "mode", "Split mode", "selector", { "Simple Y", "Left / Right", "Linkwitz-Riley" },
                [&mode] { return mode == SplitMode::simple ? 0.f : mode == SplitMode::leftRight ? .5f : 1.f; },
                [&mode](float v) { mode = v < .25f ? SplitMode::simple : v < .75f ? SplitMode::leftRight : SplitMode::crossover; },
                [&mode] { return juce::String(mode == SplitMode::simple ? "Full range" : mode == SplitMode::leftRight ? "Left / Right" : "Crossover"); } });
            knob("Frequency", settings.split.frequencyHz, 10, 20000, " Hz");
        }
        for (int path = 0; path < width; ++path)
        {
            auto& p = settings.paths[path];
            const auto prefix = juce::String::charToString('A' + path) + " ";
            if (type == BuiltInType::splitter)
            {
                toggle(prefix + "Mono", p.mono);
                continue;
            }
            knob(prefix + "Level", p.level, 0, 2, "x");
            knob(prefix + "Pan", p.pan, -1, 1, "");
            toggle(prefix + "Phase invert", p.invert);
            knob(prefix + "Blend", p.blend, 0, 1, "");
        }
        if (group)
            for (auto& c : list)
                c.id = "2:" + c.id;
    }
    if (type == BuiltInType::looper)
    {
        auto& l = graph.looper;
        for (size_t n=0; n<l.channels.size(); ++n)
        {
            auto prefix = "Track " + juce::String(int(n+1));
            knob(prefix + " Level", l.channels[n].level, 0, 2, "x");
            toggle(prefix + " Mute", l.channels[n].mute);
            toggle(prefix + " Solo", l.channels[n].solo);
        }
        knob("Dry Monitor", l.dry, 0, 2, "x");
        knob("Loop Mix", l.mix, 0, 2, "x");
        toggle("Input Quantize", l.quantize);
        list.push_back({ "Bars", "Bars", "selector", { "1","2","4","8" },
            [&l] { return std::log2(float(l.bars.load())) / 3.f; },
            [&l](float v) { l.bars = 1 << juce::roundToInt(v*3.f); },
            [&l] { return juce::String(l.bars.load()); } });
        using Mode = PreAmpLooper::SyncMode;
        list.push_back({ "SyncMode", "Sync", "selector", { "Looper First", "Drums First" },
            [&l] { return l.syncMode == Mode::LooperFirst ? 0.f : 1.f; },
            [&l](float v) { l.syncMode = v < 0.5f ? Mode::LooperFirst : Mode::DrumsFirst; },
            [&l] { return juce::String(l.syncMode == Mode::LooperFirst ? "Looper First" : "Drums First"); } });
        return list;
    }
    auto appendSpatial=[&](SpatialState& state) {
        for(size_t j=0;j<spatialCount;++j)
        {
            const auto& spec=spatialControls[j];
            if(spec.type!=type) continue;
            list.push_back({spec.id,spec.label,spec.toggle()?"toggle":spec.selector()?"selector":"knob",spec.options(),
                [&state,j] { return state.params[j].load(); },
                [&state,j](float v) { state.set(j,v); },
                [&state,j] { return spatialControls[j].text(state.params[j],state.wide()); },
                graph.spatialHost[i][j], [&state,j](float x) {
                    const auto& c=spatialControls[j];
                    return c.normalize(x,state.wide());
                }});
        }
    };
    if (nativeEffect(type))
    {
        auto& s = initial ? initial->effects : graph.effects[i];
        if (isSpatial(type))
        {
            auto& state=s.spatial;
            appendSpatial(state);
            // Latency changes require graph replacement on the message thread.
            if(type==BuiltInType::silence)
                list.push_back({"engine","Engine","selector",{"Spectral","HUSH Live"},
                    [&state]{return float(state.hush);},
                    [&graph,&state,i](float v) {
                        const bool live=v>=.5f;
                        if(live==state.hush) return;
                        state.hush=live;
                        if(graph.getSlots()[i].type!=BuiltInType::silence) return;
                        auto* old=graph.pedalMonitor(i);
                        const bool side=old && old->sideB;
                        std::vector<float> alternate;
                        if(old) alternate=std::move(old->alternate);
                        if(graph.selectBuiltIn(i,BuiltInType::silence).failed()) state.hush=!live;
                        if(auto* current=graph.pedalMonitor(i)) {
                            current->alternate=std::move(alternate);
                            current->sideB=side;
                        }
                    },
                    [&state]{return juce::String(state.hush?"HUSH Live":"Spectral");}});
            if(type==BuiltInType::transpose)
                list.push_back({"quality","Quality","selector",{"Live 1024","Detail 2048"},
                    [&state]{ return state.detail?1.f:0.f; },
                    [&graph,&state,i](float v) {
                        bool detail=v>=.5f;
                        if(state.detail==detail) return;
                        state.detail=detail;
                        if(graph.getSlots()[i].type==BuiltInType::transpose
                           && graph.selectBuiltIn(i,BuiltInType::transpose).failed())
                            state.detail=!detail;
                    },
                    [&state]{ return juce::String(state.detail?"2048 samples":"1024 samples"); }});
            return list;
        }
        if (type == BuiltInType::squeeze)
        {
            auto& c = s.squeeze;
            knob("Threshold", c.threshold, -60, 0, " dB");
            knob("Ratio", c.ratio, 1, 20, ":1");
            knob("Attack", c.attack, 0.1f, 100, " ms");
            knob("Release", c.release, 10, 1000, " ms");
            knob("Makeup", c.makeup, -12, 24, " dB");
            knob("Mix", c.mix, 0, 1, "");
        }
        else if (type == BuiltInType::lift)
        {
            knob("Level", s.lift.level, 0, 24, " dB");
            knob("Tilt", s.lift.tilt, -6, 6, " dB");
        }
        else if (type == BuiltInType::chainsaw)
        {
            knob("Dist", s.chainsaw.drive, 0, 1, "");
            knob("Low", s.chainsaw.low, -12, 16, " dB");
            knob("High/Color", s.chainsaw.colour, -12, 16, " dB");
            knob("Level", s.chainsaw.level, -36, 6, " dB");
        }
        else if (type == BuiltInType::blueChorus)
        {
            auto& c = s.blueChorus;
            knob("Rate", c.rate, 0.05f, 5, " Hz");
            knob("Depth", c.depth, 0, 1, "");
            knob("Mix", c.mix, 0, 1, "");
            toggle("Mode", c.stereo);
            list.back().display = [&c] { return juce::String(c.stereo ? "Stereo" : "Mono CE-2"); };
        }
        else if (type == BuiltInType::dimension)
        {
            auto& m = s.dimension.mode;
            list.push_back({ "Mode", "Mode", "buttons", { "1", "2", "3", "4" },
                [&m] { return float(m - 1) / 3; },
                [&m](float v) { m = 1 + juce::roundToInt(3 * v); },
                [&m] { return juce::String(m.load()); } });
            knob("Mix", s.dimension.mix, 0, 1, "");
        }
        else if (type == BuiltInType::jetFlange)
        {
            auto& f = s.jetFlange;
            knob("Manual", f.manual, 0.5f, 12, " ms");
            knob("Depth", f.depth, 0, 1, "");
            knob("Rate", f.rate, 0.05f, 5, " Hz");
            knob("Resonance", f.resonance, -0.9f, 0.9f, "");
        }
        else if (type == BuiltInType::warmPhase)
        {
            knob("Rate", s.warmPhase.rate, 0.05f, 6, " Hz");
            knob("Depth", s.warmPhase.depth, 0, 1, "");
            knob("Resonance", s.warmPhase.resonance, 0, 0.85f, "");
        }
        else if (type == BuiltInType::bucketDelay)
        {
            auto& d = s.bucketDelay;
            knob("Repeat Rate", d.time, 0, 1, "");
            list.back().display = [&d] { return juce::String(d.milliseconds(), 1) + " ms"; };
            list.back().normalise=[&d](float x){return (x-20)/(d.extended?580.f:280.f);};
            knob("Intensity", d.feedback, 0, 0.9f, "");
            knob("Echo", d.mix, 0, 1, "");
            toggle("Range", d.extended);
            list.back().display = [&d] { return juce::String(d.extended ? "600 ms" : "300 ms"); };
            appendSpatial(s.spatial);
        }
        else if (type == BuiltInType::contour)
        {
            const char* names[] { "Low", "Mid 1", "Mid 2", "High" };
            for (int j = 0; j < 4; ++j)
            {
                auto& b = s.contour.bands[j];
                const auto prefix = juce::String(names[j]) + " ";
                if (j == 0 || j == 3)
                    toggle(j == 0 ? "HPF" : "LPF", b.cut);
                const auto label = prefix + "Freq";
                list.push_back({ label, label, "knob", {},
                    [&b] { return std::log10(b.hz / 20.f) / 3; },
                    [&b](float v) { b.hz = 20 * std::pow(1000.f, v); },
                    [&b] { return juce::String(b.hz.load(), 1) + " Hz"; }, nullptr,
                    [](float x){return std::log10(x/20.f)/3;} });
                knob(prefix + "Gain", b.gain, -18, 18, " dB");
                knob(prefix + "Q", b.q, 0.3f, 8, "");
            }
            knob("Output", s.contour.output, -24, 12, " dB");
        }
        else
        {
            auto& d = s.dirt(type);
            knob(type == BuiltInType::velvet ? "Fuzz" : type == BuiltInType::riot ? "Gain" : "Drive",
                 d.drive, 0, 1, "");
            if (type == BuiltInType::velvet)
            {
                knob("Bias", d.bias, 0, 1, "");
                knob("Sag", d.sag, 0, 1, "");
            }
            knob("Tone", d.tone, 0, 1, "");
            knob("Level", d.level, -36, 6, " dB");
            auto& quality = d.fourX;
            list.push_back({ "Oversampling", "Oversampling", "selector", { "2x", "4x" },
                [&quality] { return quality ? 1.f : 0.f; },
                [&quality](float v) { quality = v >= 0.5f; },
                [&quality] { return juce::String(quality ? "4x" : "2x"); } });
        }
        return list;
    }
    if (type == BuiltInType::gate)
    {
        auto& g = initial ? initial->gate : graph.gates[i];
        knob("Threshold", g.thresholdDb, -100, 0, " dB");
        knob("Attack", g.attackMs, 0, 100, " ms");
        knob("Hold", g.holdMs, 0, 5000, " ms");
        knob("Release", g.releaseMs, 1, 1000, " ms");
        toggle("Input tap", g.inputTap);
        toggle("Stereo link", g.stereoLink);
        toggle("RMS", g.rms);
    }
    if (type == BuiltInType::namPedal)
    {
        auto& m= initial ? initial->model : graph.models[i];
        knob("Drive",m.drive,-24,24," dB");
        knob("Low",m.bass,-12,12," dB");
        knob("High",m.treble,-12,12," dB");
        knob("Mix",m.pedalMix,0,1,"");
        knob("Level",m.level,-24,24," dB");
    }
    if (type == BuiltInType::irReverb)
    {
        auto& v= initial ? initial->verb : graph.reverbs[i];
        knob("Input",v.input,-24,12," dB");
        knob("Pre-delay",v.delay,0,250," ms");
        knob("Decay",v.decay,0,1,"");
        knob("Low cut",v.lowCut,0,1000," Hz");
        knob("High cut",v.highCut,0,20000," Hz");
        knob("Mix",v.mix,0,1,"");
        knob("Level",v.level,-24,12," dB");
        appendSpatial(initial?initial->effects.spatial:graph.effects[i].spatial);
    }
    if (type == BuiltInType::dualIR)
    {
        auto& cab = initial ? initial->cab : graph.cabinets[i];
        knob("Blend", cab.blend, 0, 1, "");
        toggle("Invert A", cab.invertA);
        toggle("Invert B", cab.invertB);
        knob("Pre HP", cab.preHP, 0, 1000, " Hz");
        knob("Pre LP", cab.preLP, 0, 20000, " Hz");
        knob("Post HP", cab.postHP, 0, 1000, " Hz");
        knob("Post LP", cab.postLP, 0, 20000, " Hz");
        toggle("Baked cab", cab.captureIncludesCab);
    }
    if (type == BuiltInType::nam || type == BuiltInType::aidax)
    {
        auto& m = initial ? initial->model : graph.models[i];
        knob("Input", m.inputDb, -24, 24, " dB");
        knob("Output", m.outputDb, -24, 24, " dB");
        knob("Interface", m.interfaceDbu, -24, 36, " dBu");
        knob("Low", m.lowDb, -12, 12, " dB");
        knob("High", m.highDb, -12, 12, " dB");
        toggle("Gate", m.gateEnabled);
        if(type==BuiltInType::nam) {
            const juce::StringArray modes{"Mono Sum","Mono Left","Mono Right","Dual Mono"};
            auto& route=m.route;
            list.push_back({"channelMode","Channels","selector",modes,
                [&route]{ return float(route.load())/3.f; },
                [&route](float v){ route=static_cast<CaptureRoute>(juce::jlimit(0,3,juce::roundToInt(v*3))); },
                [&route,modes]{ return modes[int(route.load())]; }});
            auto selector=[&]<typename T>(const char* id,const char* label,std::atomic<T>& param,juce::StringArray names){
                const int last=names.size()-1;
                list.push_back({id,label,"selector",names,
                    [&param,last]{return float(param.load())/float(last);},
                    [&param,last](float v){param=static_cast<T>(juce::jlimit(0,last,juce::roundToInt(v*last)));},
                    [&param,names]{return names[int(param.load())];}});
            };
            selector("inputReference","Input Cal",m.inputRef,{"Metadata","Manual","Off","Legacy"});
            knob("Send Ref",m.manualDbu,-24,36," dBu");
            selector("outputReference","Output Mode",m.outputRef,{"Raw","Calibrated","Normalized"});
            toggle("DC Block",m.dcBlock);
        }
    }
    return list;
}
} // namespace

std::vector<Binding> RigSerializer::bindings(GraphEngine& graph,size_t i,BuiltInType type,HostedEffect* fx,int width)
{
    return collectBindings(graph,i,type,fx,width,nullptr);
}

std::vector<float> RigSerializer::defaults(GraphEngine& graph,size_t i,BuiltInType type,HostedEffect* fx)
{
    std::vector<float> values;
    if(fx) {
        for(const auto& c:fx->descriptor().controls)
            values.push_back(fx->parameters()[size_t(c.index)].defaultValue);
    } else if(type!=BuiltInType::looper) {
        FactoryValues initial;
        for(const auto& b:collectBindings(graph,i,type,nullptr,0,&initial))
            values.push_back(b.read());
    }
    return values;
}


namespace
{
const juce::StringArray kinds { "empty", "gate", "dualIR", "splitter", "mixer", "nam", "aidax", "hosted",
                                "squeeze", "lift", "verdant", "riot", "velvet", "contour",
                                "yellowDrive", "chainsaw", "blueChorus", "dimension", "jetFlange",
                                "warmPhase", "bucketDelay", "looper", "ambientFdnVerb", "microPitchDelay", "crystalsReverseDelay", "ceiling", "flux", "nebula", "transpose", "ethereal", "silence", "namPedal", "irReverb", "patina", "fracture", "bigSqueeze", "twin", "sculpt", "ember", "timber", "powerAmp", "halo" };

std::vector<Binding> routingControls(GraphEngine& graph, const RoutingPlan& plan)
{
    std::vector<Binding> controls;
    for (std::size_t g = 0; g < plan.branches.size(); ++g)
        if (const int width = plan.branches[g])
            for (const auto type : { BuiltInType::splitter, BuiltInType::mixer })
            {
                const auto id = (type == BuiltInType::splitter ? RoutingPlan::split : RoutingPlan::mix) + g * 2;
                for (auto& c : RigSerializer::bindings(graph, id, type, nullptr, width))
                    controls.push_back(std::move(c));
            }
    return controls;
}

void writePlan(juce::DynamicObject& obj, const RoutingPlan& plan)
{
    obj.setProperty("template", plan.layout);
    juce::Array<juce::var> lengths;
    for (auto n : plan.sizes)
        lengths.add(n);
    obj.setProperty("sections", lengths);
}

bool readPlan(const juce::var& data, bool legacy, RoutingPlan& plan)
{
    if (legacy)
        return RoutingPlan::make(RoutingPlan::dual, { 3, 3, 3, 3 }, plan).wasOk();
    const auto& id = data["template"];
    const auto* sections = data["sections"].getArray();
    if (! id.isInt() || ! sections || sections->size() != RoutingPlan::sectionCount(int(id)))
        return false;
    std::vector<int> sizes;
    for (const auto& length : *sections)
    {
        if (! length.isInt())
            return false;
        sizes.push_back(int(length));
    }
    return RoutingPlan::make(int(id), sizes, plan).wasOk();
}

bool normalised(const juce::var& v)
{
    return (v.isInt() || v.isDouble()) && double(v) >= 0 && double(v) <= 1;
}
}

BuiltInType RigSerializer::previewType(const juce::String& name)
{
    const int index=kinds.indexOf(name);
    return index<0 ? BuiltInType::empty : static_cast<BuiltInType>(index);
}

juce::var RigSerializer::snapshot(GraphEngine& graph)
{
    juce::var root(new juce::DynamicObject());
    root.getDynamicObject()->setProperty("schemaVersion", 3);
    root.getDynamicObject()->setProperty("midi",graph.midiLearn.snapshot());
    root.getDynamicObject()->setProperty("jam",graph.jam.snapshot());
    root.getDynamicObject()->setProperty("inputMode",graph.inputMode.load());
    root.getDynamicObject()->setProperty("masterCeiling",graph.masterEnabled());
    writePlan(*root.getDynamicObject(), graph.routing());
    juce::var routing(new juce::DynamicObject());
    for (const auto& c : routingControls(graph, graph.routing()))
        routing.getDynamicObject()->setProperty(c.id, double(c.read()));
    root.getDynamicObject()->setProperty("routing", routing);
    juce::Array<juce::var> slots;
    for (std::size_t i = 0; i < graph.routing().count; ++i)
    {
        const auto& s = *graph.getSlot(i);
        if (s.unavailable.isObject())
        {
            auto original=s.unavailable.clone();
            original.getDynamicObject()->setProperty("bypassed",bool(s.bypassed));
            slots.add(original);
            continue;
        }
        juce::var item(new juce::DynamicObject());
        auto& obj = *item.getDynamicObject();
        obj.setProperty("type", kinds[int(s.type)]);
        // Record capture provenance. A replacement model supplies its own references.
        if(s.type==BuiltInType::nam) {
            const auto& m=graph.models[i];
            const auto& slot=graph.modelSlots[i];
            if(slot.node) {
                obj.setProperty("captureLatency",slot.node->latencySamples());
                obj.setProperty("captureHostHz",slot.installedRate);
            }
            if(m.hasInput) obj.setProperty("input_level_dbu",double(m.captureDbu.load()));
            if(m.hasOutput) obj.setProperty("output_level_dbu",double(m.outputDbu.load()));
            if(m.hasLoudness) obj.setProperty("loudness",double(m.loudnessDb.load()));
        }
        if(s.type==BuiltInType::nam && graph.models[i].profileId.isNotEmpty())
            obj.setProperty("interfaceProfile",graph.models[i].profileId);
        obj.setProperty("bypassed", bool(s.bypassed));
        obj.setProperty("plugin", s.pluginId);
        obj.setProperty("a", s.fileA.getFullPathName());
        obj.setProperty("b", s.fileB.getFullPathName());
        juce::Array<juce::var> values;
        for (auto& b : bindings(graph, i, s.type, graph.hostedEffect(i)))
            if (b.write)
            {
                juce::var entry(new juce::DynamicObject());
                entry.getDynamicObject()->setProperty("id", b.id);
                entry.getDynamicObject()->setProperty("value", double(b.read()));
                values.add(entry);
            }
        obj.setProperty("parameters", values);
        slots.add(item);
    }
    root.getDynamicObject()->setProperty("slots", slots);
    return root;
}

juce::Result RigSerializer::capture(GraphEngine& graph,juce::var& data)
{
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread())
        return juce::Result::fail("Save rigs on the message thread.");
    data = snapshot(graph);
    data.getDynamicObject()->setProperty("sideB",graph.midiLearn.sideB);
    if(graph.midiLearn.alternate.isObject())
        data.getDynamicObject()->setProperty("alternate",graph.midiLearn.alternate);
    for (size_t i=0;i<graph.routing().count;++i)
        if (isSpatial(graph.getSlots()[i].type))
        {
            auto& slot=data["slots"][int(i)];
            // A phrase is transient. Recalling Record or Clear would replace live audio.
            if(graph.getSlots()[i].type==BuiltInType::fracture)
                for(auto& param:*slot["parameters"].getArray())
                    if(param["id"].toString()=="phrase") param.getDynamicObject()->setProperty("value",0.);
            // Capture is a live command. Never start sampling on file/DAW recall.
            if(graph.getSlots()[i].type==BuiltInType::silence)
                for(auto& param:*slot["parameters"].getArray())
                    if(param["id"].toString()=="learn") param.getDynamicObject()->setProperty("value",0.);
            const auto json=juce::JSON::toString(slot["parameters"],true);
            slot.getDynamicObject()->setProperty("stateBase64",juce::Base64::toBase64(json));
        }
    for (std::size_t i = 0; i < graph.routing().count; ++i)
        if (auto* fx = graph.hostedEffect(i))
        {
            juce::MemoryBlock state;
            if (auto r = fx->saveState(state); r.failed())
                return r;
            if (state.getSize() > 0)
                data["slots"][int(i)].getDynamicObject()->setProperty("stateBase64",
                    juce::Base64::toBase64(state.getData(), state.getSize()));
        }
    return juce::Result::ok();
}

juce::Result RigSerializer::save(const juce::File& file, GraphEngine& graph)
{
    juce::var data;
    if (auto result=capture(graph,data);result.failed()) return result;
    AssetCatalog(graph.pluginHost().libraryFolder).addReferences(data,file);
    juce::TemporaryFile temp(file);
    const auto json = juce::JSON::toString(data);
    if (! temp.getFile().replaceWithData(json.toRawUTF8(), json.getNumBytesAsUTF8())
        || ! temp.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not save " + file.getFullPathName());
    return juce::Result::ok();
}

juce::Result RigSerializer::restore(const juce::var& data, GraphEngine& graph,bool hostRecall)
{
    const auto& slots = data["slots"];
    RoutingPlan plan;
    const bool legacy = int(data["schemaVersion"]) == 2;
    if(data.hasProperty("midi") && !MidiLearnEngine::valid(data["midi"])) return juce::Result::fail("Invalid MIDI mappings");
    const auto inputMode = data.getProperty("inputMode", 0);
    if (!inputMode.isInt() || int(inputMode)<0 || int(inputMode)>2)
        return juce::Result::fail("Invalid input mode.");
    if (data.hasProperty("masterCeiling") && !data["masterCeiling"].isBool())
        return juce::Result::fail("Invalid master limiter setting");
    if (data.hasProperty("jam") && !JamEngine::valid(data["jam"]))
        return juce::Result::fail("Invalid Jam settings or drum pattern.");
    if (! juce::MessageManager::getInstance()->isThisTheMessageThread()
        || ! data["schemaVersion"].isInt() || (! legacy && int(data["schemaVersion"]) != 3)
        || ! readPlan(data, legacy, plan) || ! slots.isArray() || slots.size() != int(plan.count))
        return juce::Result::fail("Invalid rig version, routing template or slot count.");
    struct Prepared
    {
        BuiltInType type {};
        juce::File a, b;
        juce::PluginDescription plugin;
        std::unique_ptr<HostedEffect> effect;
        std::unique_ptr<SlotProcess> cabinet;
        std::future<std::unique_ptr<Capture>> loading;
        std::unique_ptr<Capture> model;
        bool missing=false;
        std::vector<Binding> controls;
        juce::var parameters;
        bool replace = false;
    };
    std::vector<Prepared> pending(plan.count);
    size_t loopSlot = GraphEngine::slotCount;
    const auto routing = routingControls(graph, plan);
    if (! legacy || data.hasProperty("routing"))
        for (const auto& c : routing)
            if (! (legacy && c.id.endsWith(" Mono")) && ! normalised(data["routing"][juce::Identifier(c.id)]))
                return juce::Result::fail("Invalid routing parameter: " + c.label);
    const auto plugins = graph.pluginHost().getKnownPlugins().getTypes();
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        auto& p = pending[i];
        const auto& item = slots[int(i)];
        const auto& s = graph.slots[i];
        const auto kind = kinds.indexOf(item["type"].toString());
        if (kind < 0 || kind == 3 || kind == 4 || ! item["bypassed"].isBool()
            || (!hostRecall && graph.modelSlots[i].loading.valid()))
            return juce::Result::fail("Invalid or busy slot " + juce::String(int(i + 1)));
        p.type = static_cast<BuiltInType>(kind);
        p.parameters=item["parameters"];
        if (isSpatial(p.type) && item.hasProperty("stateBase64"))
        {
            juce::MemoryOutputStream stream;
            const auto encoded=item["stateBase64"].toString();
            if (encoded.length()>16384 || !juce::Base64::convertFromBase64(stream,encoded)
                || juce::Base64::toBase64(stream.getData(),stream.getDataSize())!=encoded
                || juce::JSON::parse(stream.toUTF8(),p.parameters).failed())
                return juce::Result::fail("Invalid spatial patch");
        }
        if (!p.parameters.isArray()) return juce::Result::fail("Missing slot parameters");
        if (p.type == BuiltInType::looper)
        {
            if (plan.pathFor(i) != SignalPath::pre || loopSlot != GraphEngine::slotCount)
                return juce::Result::fail("A rig may contain only one Pre-Amp Looper, in PRE.");
            loopSlot = i;
        }
        p.replace = p.type != s.type || s.unavailable.isObject();
        auto* fx = graph.hostedEffect(i);
        if (p.type == BuiltInType::hosted)
        {
            const auto id = item["plugin"].toString();
            if (id.isEmpty()) return juce::Result::fail("Missing plugin identifier.");
            const bool hasState = item.hasProperty("stateBase64");
            if (hasState || ! fx || s.pluginId != id)
            {
                auto it = std::find_if(plugins.begin(), plugins.end(), [&](const auto& d)
                    { return d.createIdentifierString() == id; });
                if (it == plugins.end() || graph.pluginHost().unavailable(*it))
                {
                    p.missing=true;
                    continue;
                }
                p.plugin = *it;
                juce::String error;
                p.effect = graph.pluginHost().create(*it, graph.hostRate.load(), graph.hostBlockSize.load(), error);
                if (! p.effect)
                {
                    if (!hostRecall) return juce::Result::fail(error);
                    juce::Logger::writeToLog(error);
                    p.missing=true;
                    continue;
                }
                fx = p.effect.get();
                if (hasState)
                {
                    const auto encoded = item["stateBase64"].toString();
                    juce::MemoryOutputStream stream;
                    if (! item["stateBase64"].isString() || encoded.isEmpty() || encoded.length() % 4 != 0
                        || ! juce::Base64::convertFromBase64(stream, encoded)
                        || juce::Base64::toBase64(stream.getData(), stream.getDataSize()) != encoded)
                        return juce::Result::fail("Invalid Base64 patch for " + id);
                    if (auto r = fx->loadState(stream.getMemoryBlock()); r.failed())
                        return r;
                }
                p.replace = true;
            }
        }
        else
        {
            fx = nullptr;
            const bool nam=p.type==BuiltInType::nam || p.type==BuiltInType::namPedal;
            const bool model=nam || p.type==BuiltInType::aidax;
            if (model || p.type==BuiltInType::irReverb || p.type==BuiltInType::dualIR)
            {
                auto a = item["a"].toString(), b = item["b"].toString();
                if (p.type==BuiltInType::nam && a.startsWith("factory://"))
                {
                    auto resolved=AssetCatalog({}).resolve(a);
                    if (resolved==juce::File()) return juce::Result::fail("Invalid factory capture name.");
                    a=resolved.getFullPathName();
                }
                if (hostRecall && juce::File::isAbsolutePath(a) && (!juce::File(a).existsAsFile()
                    || (p.type==BuiltInType::dualIR && juce::File::isAbsolutePath(b) && !juce::File(b).existsAsFile())))
                {
                    p.missing=true;
                    continue;
                }
                if (! juce::File::isAbsolutePath(a) || ! (p.a = juce::File(a)).existsAsFile()
                    || (p.type == BuiltInType::dualIR && (! juce::File::isAbsolutePath(b)
                        || ! (p.b = juce::File(b)).existsAsFile()))
                    || (p.type == BuiltInType::aidax && (plan.pathFor(i) == SignalPath::post || ! p.a.hasFileExtension("aidax;json")))
                    || (nam && ! p.a.hasFileExtension("nam"))
                    || graph.hostRate.load() <= 0)
                    return juce::Result::fail("Missing or incompatible asset: " + a);
                p.replace |= p.a != s.fileA || p.b != s.fileB;
                if (model && graph.modelSlots[i].installedEpoch != graph.rateEpoch.load())
                    p.replace = true;
                if (hostRecall && p.replace && model)
                {
                    p.loading=graph.queueCapture(p.type,p.a,graph.hostRate.load());
                }
                if (p.replace && p.type == BuiltInType::dualIR)
                {
                    auto node=std::make_unique<IRLoaderNode>(graph.cabinets[i]);
                    if (auto r=node->load(p.a,p.b); r.failed()) return r;
                    p.cabinet=std::move(node);
                }
                if (p.replace && p.type==BuiltInType::irReverb)
                {
                    auto node=std::make_unique<IRReverbNode>(graph.reverbs[i],&graph.effects[i].spatial);
                    if (auto r=node->load(p.a); r.failed()) return r;
                    p.cabinet=std::move(node);
                }
            }
        }
        p.controls = bindings(graph, i, p.type, fx);
        // Extend a v0.5.0 patch before normal ID, duplicate and completeness checks.
        // Clone first so an undo snapshot or rig file stays untouched.
        if(p.type==BuiltInType::bigSqueeze && p.parameters.size()==int(squeezeExtras-bigSqueezeStart)) {
            p.parameters=p.parameters.clone();
            for(size_t j=squeezeExtras;j<=squeezeDelta;++j) {
                auto* entry=new juce::DynamicObject();
                entry->setProperty("id",spatialControls[j].id);
                entry->setProperty("value",spatialControls[j].normal());
                p.parameters.append(juce::var(entry));
            }
        }
        if(p.type==BuiltInType::nam) {
            // Missing controls must reset even on an already loaded slot.
            p.parameters=p.parameters.clone();
            auto migrate=[&](const char* id,double value) {
                const auto& entries=*p.parameters.getArray();
                for(const auto& entry:entries) if(entry["id"].toString()==id) return;
                auto* entry=new juce::DynamicObject();
                entry->setProperty("id",id);
                entry->setProperty("value",value);
                p.parameters.append(juce::var(entry));
            };
            migrate("channelMode",0.);
            migrate("inputReference",1.); // Legacy, including the old +12 dBu fallback
            migrate("Send Ref",.6);
            migrate("outputReference",0.);
            migrate("DC Block",0.);
        }
        if(p.type==BuiltInType::silence && p.parameters.size()==6) {
            p.parameters=p.parameters.clone();
            for(size_t j=6;j<p.controls.size();++j) {
                auto* entry=new juce::DynamicObject();
                entry->setProperty("id",p.controls[j].id);
                entry->setProperty("value",j==10?0.f:spatialControls[hushStart+j-6].normal());
                p.parameters.append(juce::var(entry));
            }
        }
        // Older rigs have no UNDERTOW controls. Explicitly reset the six
        // values even if the same slot already holds a ducked effect.
        if(auto start=duckIndex(p.type); start<spatialCount) {
            const auto* entries=p.parameters.getArray();
            if(std::none_of(entries->begin(),entries->end(),[](const auto& e){
                return e["id"].toString().startsWith("duck_");
            })) {
                p.parameters=p.parameters.clone();
                for(size_t j=start;j<start+6;++j) {
                    auto* entry=new juce::DynamicObject();
                    entry->setProperty("id",spatialControls[j].id);
                    entry->setProperty("value",spatialControls[j].normal());
                    p.parameters.append(juce::var(entry));
                }
            }
        }
        if (isSpatial(p.type) && p.parameters.size()!=int(p.controls.size()))
            return juce::Result::fail("Incomplete spatial patch");
        juce::StringArray ids;
        for (const auto& entry : *p.parameters.getArray())
        {
            const auto id = entry["id"].toString();
            const auto& v = entry["value"];
            // Older rigs can contain writable IDs from a previous or generic faceplate.
            if (fx && id.isNotEmpty() && std::none_of(p.controls.begin(), p.controls.end(),
                                                      [&](const auto& c) { return c.id == id; }))
            {
                const auto& params = fx->parameters();
                const auto found = std::find_if(params.begin(), params.end(),
                    [&](const auto& param) { return param.id == id && ! param.readOnly; });
                if (found != params.end())
                {
                    const int index = int(found - params.begin());
                    Binding b;
                    b.id = id;
                    b.read = [fx, index] { return fx->read(index).value_or(0.f); };
                    b.write = [fx, index](float value) { fx->write(index, value); };
                    p.controls.push_back(std::move(b));
                }
            }
            if (ids.contains(id) || ! normalised(v)
                || std::none_of(p.controls.begin(), p.controls.end(), [&](auto& c) { return c.write && c.id == id; }))
                return juce::Result::fail("Invalid preset parameter: " + id);
            ids.add(id);
        }
    }
    // Model preparation runs on the worker. DAW recall must be render-ready on
    // return, so only the message thread joins, before changing the live graph.
    if(hostRecall) {
        for(auto& p:pending) if(p.loading.valid()) {
            try { p.model=p.loading.get(); }
            catch(const std::exception& e) {
                juce::Logger::writeToLog(juce::String::fromUTF8(e.what()));
                p.missing=true;
            }
            if(p.model && p.model->sampleRate!=graph.hostRate.load())
                return juce::Result::fail("Audio rate changed during recall.");
        }
        for(auto& slot:graph.modelSlots) {
            if(slot.node && slot.installedEpoch==graph.rateEpoch.load())
                slot.result=juce::Result::ok();
            slot.loading={};
            slot.superseded=false;
        }
    }
    const bool relocating = std::any_of(graph.getSlots().begin(),graph.getSlots().end(),
        [](const auto& slot) { return slot.type == BuiltInType::looper; });
    if (auto r = graph.applyPlan(std::move(plan), GraphEngine::slotCount, true); r.failed())
        return r;
    // Retire a relocated singleton before installing it at a lower index.
    for (size_t i=0; i<pending.size(); ++i)
        if (i != loopSlot && graph.slots[i].type == BuiltInType::looper && !graph.clearSlot(i))
            return juce::Result::fail("Could not relocate Pre-Amp Looper.");
    for (std::size_t i = 0; i < pending.size(); ++i)
    {
        auto& p = pending[i];
        const auto& item = slots[int(i)];
        if (p.missing)
        {
            // A model-less node supplies only its prepared dry delay. Never
            // trust arbitrary allocation sizes or reuse frames at another rate.
            std::unique_ptr<ModelNode> dry;
            const auto saved=item["captureLatency"];
            const auto hz=item["captureHostHz"];
            if(p.type==BuiltInType::nam && saved.isInt() && int(saved)>0 && int(saved)<=32768
               && (hz.isDouble() || hz.isInt()) && double(hz)==graph.hostRate.load())
                dry=std::make_unique<ModelNode>(graph.models[i],graph.gates[i],graph.inputTap,int(saved));
            if (!graph.replaceSlot(i,std::move(dry))) return juce::Result::fail("Cannot retain missing block.");
            graph.slots[i].occupied=true;
            graph.slots[i].unavailable=item.clone();
            graph.setSlotBypassed(i,bool(item["bypassed"]));
            continue;
        }
        if(p.replace && p.type==BuiltInType::silence)
            for(const auto& entry:*p.parameters.getArray())
                if(entry["id"].toString()=="engine")
                    graph.effects[i].spatial.hush=float(entry["value"])>=.5f;
        // Build a recalled Transpose node once at its saved latency.
        if(p.replace && p.type==BuiltInType::transpose)
            for(const auto& entry:*p.parameters.getArray())
                if(entry["id"].toString()=="quality")
                    graph.effects[i].spatial.detail=float(entry["value"])>=.5f;
        if (p.model)
        {
            if(auto result=graph.installCapture(i,p.type,p.a,std::move(p.model)); result.failed())
                return result;
        }
        else if (p.cabinet)
        {
            if (! graph.replaceSlot(i, std::move(p.cabinet)))
                return juce::Result::fail("Cannot install cabinet.");
            graph.slots[i].type = p.type;
            graph.slots[i].fileA = p.a;
            graph.slots[i].fileB = p.b;
        }
        else if (p.replace)
        {
            auto result = p.type == BuiltInType::looper ? graph.installLooper(i,relocating)
                         : p.effect ? graph.installPlugin(i, p.plugin, std::move(p.effect))
                                   : graph.selectBuiltIn(i, p.type, p.a, p.b);
            if (result.failed())
                return result;
        }
        for (const auto& entry : *p.parameters.getArray())
            for (auto& c : p.controls)
                if (c.id == entry["id"].toString() && c.read() != float(entry["value"]))
                    c.write(float(entry["value"]));
        if(p.type==BuiltInType::nam) graph.models[i].profileId=item["interfaceProfile"].toString();
        graph.setSlotBypassed(i, bool(item["bypassed"]));
    }
    graph.inputMode = int(inputMode);
    graph.midiLearn.restore(data["midi"]);
    if(data.hasProperty("sideB")) {
        graph.midiLearn.sideB=bool(data["sideB"]);
        graph.midiLearn.alternate=data["alternate"];
    }
    graph.setMasterEnabled(bool(data.getProperty("masterCeiling",false)));
    if (data.hasProperty("jam")) graph.jam.restore(data["jam"]);
    if (legacy)
        graph.paths[0].mono = graph.paths[1].mono = false;
    if (data.hasProperty("routing"))
        for (const auto& c : routing)
            if (! legacy || ! c.id.endsWith(" Mono"))
                c.write(float(data["routing"][juce::Identifier(c.id)]));
    return juce::Result::ok();
}

static juce::String pathName(SignalPath path)
{
    switch (path)
    {
        case SignalPath::pre: return "Pre";
        case SignalPath::post: return "Post";
        case SignalPath::between: return "Between";
        case SignalPath::pathA: return "A";
        case SignalPath::pathB: return "B";
        default: return juce::String::charToString('C' + int(path) - int(SignalPath::pathC));
    }
}

juce::var RigSerializer::serialize(const GraphEngine& graph)
{
    auto* root = new juce::DynamicObject();
    root->setProperty("schemaVersion", 1);
    writePlan(*root, graph.routing());
    juce::Array<juce::var> serializedSlots;

    for (const auto& slot : graph.getSlots())
    {
        auto* item = new juce::DynamicObject();
        item->setProperty("occupied", slot.occupied);
        item->setProperty("path", pathName(slot.path));
        item->setProperty("bypassed", bool(slot.bypassed));
        serializedSlots.add(juce::var(item));
    }

    root->setProperty("slots", serializedSlots);
    return juce::var(root);
}

bool RigSerializer::deserialize(const juce::var& data, GraphEngine& graph)
{
    if (! data.isObject() || int(data.getProperty("schemaVersion", 0)) != 1)
        return false;

    const auto slots = data.getProperty("slots", {});
    RoutingPlan plan;
    if (! readPlan(data, ! data.hasProperty("template"), plan)
        || ! slots.isArray() || slots.size() != int(plan.count))
        return false;

    for (std::size_t index = 0; index < plan.count; ++index)
    {
        const auto item = slots[int(index)];
        if (! item.isObject() || item["path"].toString() != pathName(plan.pathFor(index)))
            return false;
    }

    if (graph.applyPlan(std::move(plan), GraphEngine::slotCount, false).failed())
        return false;
    for (std::size_t index = 0; index < graph.routing().count; ++index)
    {
        const auto& slot = slots[int(index)];
        if (bool(slot["occupied"]))
            graph.setSlot(index, graph.getSlot(index)->path);
        else if (! graph.clearSlot(index))
            return false;
        graph.setSlotBypassed(index, bool(slot["bypassed"]));
    }
    return true;
}
}
