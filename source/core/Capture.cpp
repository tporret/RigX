#include "Capture.h"
#include <NAM/get_dsp.h>
#include <RTNeural/RTNeural.h>
#include <charconv>
#include <fstream>
#include <numbers>
#include <numeric>

namespace rigx
{
namespace
{
using Json = nlohmann::json;

void checkRate(double trained, double host)
{
    if (trained != host)
        throw std::invalid_argument("Capture requires " + std::to_string(trained)
                                    + " Hz; host is " + std::to_string(host) + " Hz.");
}

double aidaRate(const Json& data)
{
    const auto& meta = data.contains("metadata") && data.at("metadata").is_object()
                       ? data.at("metadata") : data;
    for (const auto* obj : { &data, &meta })
        for (const auto* key : { "sample_rate", "samplerate" })
            if (obj->contains(key))
            {
                const auto& value = obj->at(key);
                if (value.is_number())
                    return value.get<double>();
                const auto text = value.get<std::string>();
                int rate = 0;
                const auto end = text.data() + text.size();
                const auto parsed = std::from_chars(text.data(), end, rate);
                if (parsed.ec != std::errc() || parsed.ptr != end)
                    throw std::invalid_argument("Invalid AIDA-X sample rate.");
                return rate;
            }
    return 48000.0;
}

// Causal windowed-sinc interpolation. Coefficients and mirrored history are
// built once by the capture worker; the render path uses contiguous dot products.
class RateFilter
{
public:
    explicit RateFilter(double ratio)
        : radius(int(std::ceil(32 / std::min(1.0, ratio)))),
          length(2 * radius + 1), capacity(length + int(std::ceil(1 / ratio)) + 2),
          history(2 * capacity), table((phases + 1) * length)
    {
        constexpr double pi = std::numbers::pi;
        const double cutoff = 0.93 * std::min(1.0, ratio);
        for (int p = 0; p <= phases; ++p)
        {
            auto* row = table.data() + p * length;
            double sum = 0;
            for (int k = 0; k < length; ++k)
            {
                const double x = k - radius - double(p) / phases;
                const double a = pi * x / radius;
                const double window = std::abs(x) >= radius ? 0 : 0.42 + 0.5 * std::cos(a) + 0.08 * std::cos(2 * a);
                const double weight = window * (x == 0 ? cutoff : std::sin(pi * cutoff * x) / (pi * x));
                row[k] = float(weight);
                sum += weight;
            }
            for (int k = 0; k < length; ++k)
                row[k] /= float(sum);
        }
    }

    void push(float sample) noexcept
    {
        if (--head < 0)
            head = capacity - 1;
        history[head] = history[head + capacity] = sample;
    }

    float read(double lag) const noexcept
    {
        const int offset = int(lag);
        const int phase = int((lag - offset) * phases + 0.5);
        const auto* start = history.data() + head + offset;
        return std::inner_product(start, start + length, table.data() + phase * length, 0.f);
    }

    const int radius;
private:
    static constexpr int phases = 1024;
    const int length, capacity;
    int head = 0;
    std::vector<float> history, table;
};

struct RateBridge
{
    RateBridge(double host, double trained, int size)
        : ratio(trained / host), up(ratio), down(1 / ratio),
          input(int(std::ceil(size * ratio)) + 2), output(input.size()), frames(size), fractions(size)
    {
        const double delay = up.radius + (down.radius + 1) / ratio;
        latency = int(std::ceil(delay));
        padding = latency - delay;
    }

    void process(nam::DSP& model, const float* src, float* dst, int n) noexcept
    {
        int used = 0;
        for (int i = 0; i < n; ++i)
        {
            up.push(src[i]);
            // One shared fractional clock keeps both legs aligned across arbitrary blocks.
            const int ready = int(phase);
            phase -= ready;
            fractions[i] = phase;
            for (int j = ready - 1; j >= 0; --j)
                input[used++] = up.read((j + phase) / ratio + padding);
            frames[i] = used;
            phase += ratio;
        }
        auto* in = input.data();
        auto* out = output.data();
        if (used > 0)
            model.process(&in, &out, used);
        int cursor = 0;
        for (int i = 0; i < n; ++i)
        {
            while (cursor < frames[i])
                down.push(output[cursor++]);
            // The host instant is ahead of the newest model frame, not behind it.
            dst[i] = down.read(1 - fractions[i]);
        }
    }

    double ratio, phase = 1, padding = 0;
    int latency = 0;
    RateFilter up, down;
    std::vector<float> input, output;
    std::vector<int> frames;
    std::vector<double> fractions;
};

struct NamCapture final : Capture
{
    NamCapture(const Json& data, double rate, int size)
        : model(nam::get_dsp(data, nam::DspLoadOptions { false }))
    {
        if (! model || model->NumInputChannels() != 1 || model->NumOutputChannels() != 1)
            throw std::invalid_argument("Expected a mono NAM capture.");
        const double trained = model->GetExpectedSampleRate();
        if (! model->SupportsArbitrarySampleRate() && trained != rate)
        {
            if (! std::isfinite(trained) || trained <= 0 || ! std::isfinite(rate)
                || rate <= 0 || trained / rate < 1.0 / 128 || trained / rate > 128)
                throw std::invalid_argument("Invalid or unsupported NAM conversion ratio.");
            bridge = std::make_unique<RateBridge>(rate, trained, size);
            latency = bridge->latency;
        }
        if (model->HasInputLevel())
            inputLevelDbu = static_cast<float>(model->GetInputLevel());
        model->Reset(bridge ? trained : rate, bridge ? int(bridge->input.size()) : size);
    }
    void render(float* input, float* output, int count) noexcept override
    {
        if (bridge)
            bridge->process(*model, input, output, count);
        else
            model->process(&input, &output, count);
    }
    std::unique_ptr<nam::DSP> model;
    std::unique_ptr<RateBridge> bridge;
};

int width(const Json& shape)
{
    if (! shape.is_array() || shape.empty() || shape.size() > 3)
        throw std::invalid_argument("Invalid RTNeural shape.");
    const auto n = shape.back().get<int>();
    if (n < 1 || n > 4096)
        throw std::invalid_argument("Invalid RTNeural layer width.");
    return n;
}

void checkWeights(const Json& data, int rows, int columns)
{
    if (! data.is_array() || static_cast<int>(data.size()) != rows)
        throw std::invalid_argument("Invalid RTNeural weights.");
    for (const auto& row : data)
        if (columns > 0)
            checkWeights(row, columns, 0);
        else if (! row.is_number() || ! std::isfinite(row.get<float>()))
            throw std::invalid_argument("Invalid RTNeural coefficient.");
}

struct AidaCapture final : Capture
{
    AidaCapture(Json& data, double rate)
    {
        checkRate(aidaRate(data), rate);
        if (width(data.at("in_shape")) != 1 || ! data.at("layers").is_array() || data.at("layers").empty())
            throw std::invalid_argument("Expected a static single-input AIDA-X capture.");
        int previous = 1;
        for (auto& layer : data.at("layers"))
        {
            const auto type = layer.at("type").get<std::string>();
            const int n = width(layer.at("shape"));
            auto& w = layer.at("weights");
            if (type == "dense" || type == "time-distributed-dense")
            {
                checkWeights(w.at(0), previous, n);
                if (w.size() == 1)
                    w.push_back(std::vector<float>(n, 0.0f));
                checkWeights(w.at(1), n, 0);
                const auto activation = layer.value("activation", "");
                if (activation == "linear")
                    layer["activation"] = "";
                else if (! activation.empty() && ! RTNeural::json_parser::createActivation<float>(activation, n))
                    throw std::invalid_argument("Unsupported activation: " + activation);
            }
            else if (type == "lstm" || type == "gru")
            {
                const int columns = (type == "lstm" ? 4 : 3) * n;
                checkWeights(w.at(0), previous, columns);
                checkWeights(w.at(1), n, columns);
                if (type == "lstm")
                    checkWeights(w.at(2), columns, 0);
                else
                    checkWeights(w.at(2), 2, columns);
            }
            else
                throw std::invalid_argument("Unsupported AIDA-X layer: " + type);
            previous = n;
        }
        const int skip = data.value("in_skip", 0);
        if (previous != 1 || (skip != 0 && skip != 1))
            throw std::invalid_argument("Invalid AIDA-X output or residual.");
        residual = skip == 1;
        inGain = std::pow(10.0f, data.value("in_gain", 0.0f) / 20.0f);
        outGain = std::pow(10.0f, data.value("out_gain", 0.0f) / 20.0f);
        model = RTNeural::json_parser::parseJson<float>(data);
        if (! model)
            throw std::invalid_argument("RTNeural rejected the model.");
        model->reset();
    }
    void render(float* input, float* output, int count) noexcept override
    {
        for (int i = 0; i < count; ++i)
        {
            const float x = input[i] * inGain;
            output[i] = (model->forward(&x) + (residual ? x : 0.0f)) * outGain;
        }
    }
    std::unique_ptr<RTNeural::Model<float>> model;
    float inGain, outGain;
    bool residual;
};
}

std::unique_ptr<Capture> loadCapture(const std::filesystem::path& file, bool isNam, double rate, int size)
{
    std::ifstream stream(file, std::ios::binary);
    if (! stream)
        throw std::runtime_error("Cannot open capture.");
    auto data = Json::parse(stream);
    std::unique_ptr<Capture> capture;
    if (isNam)
    {
        if (! data.at("version").is_string() || ! data.at("architecture").is_string()
            || ! data.at("config").is_object() || ! data.at("weights").is_array())
            throw std::invalid_argument("Invalid NAM capture.");
        capture = std::make_unique<NamCapture>(data, rate, size);
    }
    else
        capture = std::make_unique<AidaCapture>(data, rate);
    const auto meta=data.find("metadata");
    for(const Json* obj : {meta!=data.end() && meta->is_object() ? &*meta : &data, &data}) {
        for(auto key : {"gear_type","gearType","capture_type"}) {
            const auto field=obj->find(key);
            if(field!=obj->end() && field->is_string() && !field->get_ref<const std::string&>().empty()) {
                capture->gearType=field->get<std::string>();
                break;
            }
        }
        if(!capture->gearType.empty()) break;
    }
    capture->sampleRate = rate;
    capture->blockSize = size;
    std::vector<float> input(size), output(size);
    capture->render(input.data(), output.data(), size);
    if (! std::isfinite(capture->inputLevelDbu)
        || ! std::all_of(output.begin(), output.end(), [](float x) { return std::isfinite(x); }))
        throw std::invalid_argument("Non-finite capture calibration or output.");
    return capture;
}
}
