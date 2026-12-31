#pragma once

#include <filesystem>
#include <memory>
#include <string>

namespace rigx
{
class Capture
{
public:
    virtual ~Capture() = default;
    virtual void render(float* input, float* output, int count) noexcept = 0;
    std::string gearType;
    float inputLevelDbu = 12.0f;
    double sampleRate = 0;
    int blockSize = 0;
    int latency = 0;
};

std::unique_ptr<Capture> loadCapture(const std::filesystem::path&, bool nam, double rate, int size);
}
