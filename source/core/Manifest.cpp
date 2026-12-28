#include "PluginHostManager.h"
#include <set>

namespace rigx
{
namespace
{
juce::String field(const juce::var& object, const juce::Identifier& key)
{
    const auto& v = object[key];
    return v.isString() ? v.toString().trim() : juce::String();
}
}

juce::Result Manifest::parse(const juce::String& json, Manifest& output)
{
    juce::var root;
    if (auto result = juce::JSON::parse(json, root); result.failed())
        return result;
    Manifest m;
    m.id = field(root, "pluginId");
    m.displayName = field(root, "display_name");
    m.category = field(root, "category");
    m.theme = field(root, "theme");
    const juce::StringArray categories { "Dynamics", "Drive", "Amp", "Cab", "Mod", "Delay", "Reverb", "EQ", "Utility" };
    const auto* controls = root["controls"].getArray();
    const auto* matches = root["match"].getArray();
    if (! root["schemaVersion"].isInt() || int(root["schemaVersion"]) != 1 || m.id.isEmpty()
        || m.displayName.isEmpty() || m.theme.isEmpty() || ! categories.contains(m.category)
        || ! controls || controls->isEmpty() || ! matches || matches->isEmpty())
        return juce::Result::fail("Invalid manifest header, match list or controls.");
    for (const auto& match : *matches)
    {
        if (! match.isString() || match.toString().trim().isEmpty())
            return juce::Result::fail("Expected a nonempty plugin name or identifier.");
        m.matches.add(match.toString().trim());
    }
    const juce::StringArray types { "knob", "toggle", "slider", "selector" };
    const juce::StringArray formats { "plugin", "percent", "decimal", "integer", "onOff" };
    std::set<int> indices;
    juce::StringArray ids;
    for (const auto& entry : *controls)
    {
        Control c;
        c.id = field(entry, "param_id");
        c.label = field(entry, "label");
        c.type = field(entry, "type");
        c.unit = field(entry, "unit");
        c.format = entry.hasProperty("format") ? field(entry, "format") : "plugin";
        if (entry.hasProperty("param_index"))
        {
            const auto& index = entry["param_index"];
            if (! index.isInt() || (c.index = int(index)) < 0 || ! indices.insert(c.index).second)
                return juce::Result::fail("Invalid or duplicate param_index.");
        }
        if ((entry.hasProperty("param_id") && (c.id.isEmpty() || ids.contains(c.id)))
            || (c.index < 0 && c.id.isEmpty()) || c.label.isEmpty() || ! types.contains(c.type)
            || ! formats.contains(c.format) || (entry.hasProperty("unit") && ! entry["unit"].isString()))
            return juce::Result::fail("Invalid control: " + c.label);
        ids.add(c.id);
        m.controls.push_back(c);
    }
    output = std::move(m);
    return juce::Result::ok();
}

Manifest Manifest::bind(const Manifest* curated, const juce::String& name, const std::vector<Parameter>& params)
{
    Manifest result;
    if (curated)
    {
        result = *curated;
        result.controls.clear();
        std::set<int> used;
        for (auto c : curated->controls)
        {
            if (c.id.isNotEmpty())
            {
                const auto found = std::find_if(params.begin(), params.end(),
                    [&](const auto& p) { return p.id == c.id || p.id == "sym:" + c.id; });
                if (found != params.end())
                    c.index = static_cast<int>(found - params.begin());
                else if (c.index < 0 || c.index >= static_cast<int>(params.size())
                         || ! params[c.index].name.equalsIgnoreCase(c.label))
                    continue;
            }
            if (c.index < 0 || c.index >= static_cast<int>(params.size()) || ! used.insert(c.index).second)
                continue;
            c.id = params[c.index].id;
            result.controls.push_back(c);
        }
        if (! result.controls.empty())
            return result;
    }
    result = {};
    result.displayName = name;
    result.theme = "generic";
    for (const auto& p : params)
    {
        const auto type = p.toggle || p.steps == 2 ? "toggle"
                        : p.steps > 2 && p.steps <= 128 ? "selector" : "slider";
        result.controls.push_back({ static_cast<int>(result.controls.size()), p.id, p.name, type, p.unit, "plugin" });
    }
    return result;
}

std::optional<float> HostedEffect::read(int index) const
{
    if (index < 0 || index >= static_cast<int>(params.size()))
        return std::nullopt;
    const auto v = value(index);
    if (! std::isfinite(v))
        return std::nullopt;
    return juce::jlimit(0.0f, 1.0f, v);
}

bool HostedEffect::write(int index, float v)
{
    if (index < 0 || index >= static_cast<int>(params.size()) || ! std::isfinite(v) || params[index].readOnly)
        return false;
    v = juce::jlimit(0.0f, 1.0f, v);
    const int steps = params[index].steps;
    if (steps > 1 && steps < juce::AudioProcessor::getDefaultNumParameterSteps())
    {
        const float intervals = static_cast<float>(steps - 1);
        v = std::round(v * intervals) / intervals;
    }
    set(index, v);
    return true;
}

juce::String HostedEffect::formatted(const Control& c) const
{
    const auto v = read(c.index);
    if (! v)
        return {};
    if (c.format == "onOff")
        return *v >= 0.5f ? "On" : "Off";
    if (c.format == "percent")
        return juce::String(juce::roundToInt(*v * 100.0f)) + "%";
    auto s = c.format == "decimal" ? juce::String(*v, 2)
           : c.format == "integer" ? juce::String(juce::roundToInt(*v)) : text(c.index, *v);
    const auto unit = c.unit.isEmpty() ? params[c.index].unit : c.unit;
    return unit.isEmpty() || s.endsWithIgnoreCase(unit) ? s : s + " " + unit;
}
}
