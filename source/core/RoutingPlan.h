#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <vector>

namespace rigx
{
enum class SignalPath { pre, pathA, pathB, post, pathC, pathD, pathE, pathF, pathG, pathH, between };

struct RoutingPlan
{
    static constexpr std::size_t limit = 64, maxPaths = 8;
    static constexpr std::size_t split = limit, mix = split + 1, input = mix + 3, output = input + 1;
    static constexpr int serial = 1, dual = 2, cascade = 9, nested = 10;
    struct Position { int column = 0, row = 0; };
    struct Section
    {
        juce::String name;
        SignalPath path;
        std::size_t start, size;
    };
    struct Edge { std::size_t from, to; int out, in; };

    static int sectionCount(int layout);
    static juce::String name(int layout);
    static juce::Result make(int layout, const std::vector<int>& sizes, RoutingPlan&);
    static std::vector<int> balanced(int layout, int count);
    SignalPath pathFor(std::size_t slot) const;
    int layout = dual, columns = 0, rows = 0;
    std::size_t count = 0;
    std::vector<int> sizes;
    std::vector<Section> sections;
    std::vector<Edge> edges;
    std::array<Position, output + 1> positions {};
    std::array<int, 2> branches {};
};
}
