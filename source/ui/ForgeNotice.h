#pragma once
#include "../core/GraphEngine.h"
#include <bitset>

namespace ui {
enum class ForgeInput { preamp, amp, rig, other, unknown };

inline ForgeInput forgeInput(const rigx::Slot& slot)
{
    auto type=slot.gearType.toLowerCase().removeCharacters(" _-/+");
    if(type=="preamp" || type=="preamplifier" || type=="preamponly") return ForgeInput::preamp;
    if(type=="ampcab" || type=="fullrig" || type=="ampcabinet" || type=="fullstack") return ForgeInput::rig;
    if(type=="amp" || type=="amplifier" || type=="poweramp" || type=="head" || type=="amphead") return ForgeInput::amp;
    if(type=="pedal" || type=="outboard" || type=="cabinet") return ForgeInput::other;
    const auto name=slot.fileA.getFileNameWithoutExtension().toLowerCase();
    auto tokens=juce::StringArray::fromTokens(name," []()._+-/","");
    if(tokens.contains("cab") || tokens.contains("fullrig") || name.contains("full rig")) return ForgeInput::rig;
    if(name.contains("[amp]") || tokens.contains("poweramp")) return ForgeInput::amp;
    if(tokens.contains("preamp") || name.contains("[pre-amp]")) return ForgeInput::preamp;
    return ForgeInput::unknown;
}

struct ChainCheck
{
    size_t slot, source;
    juce::String message;
    bool missing=false;
    bool operator==(const ChainCheck&) const = default;
};

// Each edge is appended in signal order. Only ancestors of the destination
// can cause doubling, even when several branches share the same columns.
struct SignalRoutes
{
    using Plan=rigx::RoutingPlan;
    using Nodes=std::bitset<Plan::output+1>;
    std::array<Nodes,Plan::output+1> upstream{};
    explicit SignalRoutes(const Plan& plan)
    {
        for (auto e:plan.edges)
        {
            upstream[e.to] |= upstream[e.from];
            upstream[e.to].set(e.from);
        }
    }
    bool through(const Plan::Edge& e,size_t node) const
    {
        return node<=Plan::output && (e.from==node || e.to==node
            || upstream[node][e.to] || upstream[e.from][node]);
    }
};

inline std::vector<ChainCheck> chainChecks(const rigx::RoutingPlan& plan,std::span<const rigx::Slot> slots)
{
    using T=rigx::BuiltInType;
    SignalRoutes paths(plan);
    SignalRoutes::Nodes power,cabs,models;
    std::array<ForgeInput,rigx::RoutingPlan::limit> kinds{};
    std::vector<ChainCheck> checks;
    const auto count=std::min(slots.size(),plan.count);
    for (size_t i=0;i<count;++i)
    {
        auto& s=slots[i];
        if (s.unavailable.isObject())
        {
            checks.push_back({i,i,s.unavailable["plugin"].toString().isNotEmpty()
                ? "Missing plugin. Restore its folder and run Scan FX. Settings retained."
                : "Missing file. Restore it at its original path and reopen the rig.",true});
            continue;
        }
        if (s.bypassed) continue;
        if (s.type==T::powerAmp) power.set(i);
        if (s.type==T::dualIR) cabs.set(i);
        if ((s.type==T::nam || s.type==T::aidax || s.type==T::namPedal) && s.fileA!=juce::File())
        {
            models.set(i);
            kinds[i]=forgeInput(s);
        }
    }
    for (size_t i=0;i<count;++i)
    {
        if (!power[i] && !cabs[i]) continue;
        auto prior=paths.upstream[i] & (models | (power[i]?power:cabs));
        if (prior.none()) continue;
        // Report the closest relevant stage and avoid repeating the same
        // suggestion for every upstream block in a long chain.
        size_t uncertain=count;
        for (size_t j=count;j-- > 0;)
        {
            if (!prior[j]) continue;
            auto prefix="Slot "+juce::String(int(j+1));
            if (cabs[i])
            {
                if (cabs[j]) checks.push_back({i,j,prefix+" also runs a cabinet. Try bypassing one Baffle to compare."});
                else if (kinds[j]==ForgeInput::rig)
                    checks.push_back({i,j,prefix+" may include a cabinet. Compare with Baffle bypassed."});
                else continue;
            }
            else if (power[j])
                checks.push_back({i,j,prefix+" also runs FORGE. Compare with one power amp bypassed."});
            else if (kinds[j]==ForgeInput::preamp) continue;
            else if (kinds[j]==ForgeInput::unknown) { if (uncertain==count) uncertain=j; continue; }
            else if (kinds[j]==ForgeInput::rig)
                checks.push_back({i,j,prefix+" may include a power amp and cab. Check FORGE and Baffle for doubling."});
            else if (kinds[j]==ForgeInput::amp)
                checks.push_back({i,j,prefix+" may include a power amp. Try a preamp capture or bypass FORGE."});
            else checks.push_back({i,j,prefix+" is not a preamp capture. Check the input to FORGE."});
            uncertain=count;
            break;
        }
        if (uncertain<count)
            checks.push_back({i,uncertain,"Slot "+juce::String(int(uncertain+1))+" capture type unknown. Check for a preamp before FORGE."});
    }
    return checks;
}
}
