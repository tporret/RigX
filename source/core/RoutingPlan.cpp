#include "RoutingPlan.h"

namespace rigx
{
int RoutingPlan::sectionCount(int id)
{
    if (id == serial) return 1;
    if (id >= dual && id <= int(maxPaths)) return id + 2;
    if (id == cascade) return 7;
    if (id == nested) return 6;
    return 0;
}

juce::String RoutingPlan::name(int id)
{
    if (id == serial) return "Serial";
    if (id == cascade) return "Dual > Dual";
    if (id == nested) return "Nested dual";
    return juce::String(id) + " parallel paths";
}

std::vector<int> RoutingPlan::balanced(int id, int total)
{
    const int n = sectionCount(id);
    if (n == 0)
        return {};
    total = std::max(n, total);
    std::vector<int> sizes(std::size_t(n), total / n);
    for (int i = 0; i < total % n; ++i)
        ++sizes[std::size_t(i)];
    return sizes;
}

SignalPath RoutingPlan::pathFor(std::size_t slot) const
{
    for (const auto& section : sections)
        if (slot >= section.start && slot < section.start + section.size)
            return section.path;
    throw std::out_of_range("Invalid routing position");
}

juce::Result RoutingPlan::make(int id, const std::vector<int>& lengths, RoutingPlan& result)
{
    if (lengths.empty() || int(lengths.size()) != sectionCount(id))
        return juce::Result::fail("Invalid routing template or section count.");
    int total = 0;
    for (int n : lengths)
    {
        if (n < 1 || n > int(limit) - total)
            return juce::Result::fail("Use at least one slot per section and at most 64 effects.");
        total += n;
    }

    RoutingPlan plan;
    plan.layout = id;
    plan.sizes = lengths;
    plan.rows = id == nested ? 3 : id == cascade ? 2 : id;
    const int middle = plan.rows - 1;
    plan.positions[input] = { -1, middle };
    // Only append forward edges. Presets supply section lengths, never arbitrary cables.
    auto append = [&](std::size_t from, std::size_t to, int row, int out = 0, int in = 0)
    {
        plan.positions[to] = { std::max(plan.positions[to].column, plan.positions[from].column + 1), row };
        plan.edges.push_back({ from, to, out, in });
    };
    auto chain = [&](std::size_t from, juce::String label, SignalPath path, int row, int port = 0)
    {
        const auto size = std::size_t(lengths[plan.sections.size()]);
        plan.sections.push_back({ label, path, plan.count, size });
        for (std::size_t j = 0; j < size; ++j)
        {
            append(from, plan.count, row, j == 0 ? port : 0);
            from = plan.count++;
        }
        return from;
    };
    constexpr SignalPath lanes[] { SignalPath::pathA, SignalPath::pathB, SignalPath::pathC, SignalPath::pathD,
                                   SignalPath::pathE, SignalPath::pathF, SignalPath::pathG, SignalPath::pathH };
    auto parallel = [&](std::size_t from, std::size_t group, int width, int row)
    {
        const auto fork = split + group * 2;
        plan.branches[group] = width;
        append(from, fork, row);
        for (int p = 0; p < width; ++p)
        {
            const auto prefix = group == 0 ? "Path " : id == nested ? "Inner " : "Stage 2 ";
            const auto label = juce::String(prefix) + juce::String::charToString('A' + p);
            const auto last = chain(fork, label, lanes[p], row - width + 1 + 2 * p, p);
            append(last, fork + 1, row, 0, p);
        }
        return fork + 1;
    };
    auto tail = chain(input, id == serial ? "Serial" : "Pre", SignalPath::pre, middle);
    if (id == nested)
    {
        plan.branches[0] = 2;
        append(tail, split, middle);
        auto a = chain(split, "Path A", SignalPath::pathA, 0);
        auto b = chain(split, "Path B", SignalPath::pathB, 3, 1);
        b = parallel(b, 1, 2, 3);
        append(a, mix, middle);
        append(b, mix, middle, 0, 1);
        tail = mix;
    }
    else if (id != serial)
    {
        tail = parallel(tail, 0, id == cascade ? 2 : id, middle);
        if (id == cascade)
        {
            tail = chain(tail, "Between", SignalPath::between, middle);
            tail = parallel(tail, 1, 2, middle);
        }
    }
    if (id != serial)
        tail = chain(tail, "Post", SignalPath::post, middle);
    append(tail, output, middle);
    plan.columns = plan.positions[output].column;
    result = std::move(plan);
    return juce::Result::ok();
}
}
