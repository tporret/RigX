#include "RateBridge.h"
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

using detail::RateBridge;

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
        hasInput=model->HasInputLevel();
        hasOutput=model->HasOutputLevel();
        hasLoudness=model->HasLoudness();
        if(hasOutput) outputLevelDbu=float(model->GetOutputLevel());
        if(hasLoudness) loudnessDb=float(model->GetLoudness());
        if(!std::isfinite(outputLevelDbu) || !std::isfinite(loudnessDb))
            throw std::invalid_argument("Non-finite NAM output metadata.");
        if (hasInput)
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

std::unique_ptr<Capture> loadCapture(const std::filesystem::path& file, bool isNam, double rate, int size, bool prepareRight)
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
    if(isNam && prepareRight) {
        auto right=std::make_unique<NamCapture>(data,rate,size);
        right->sampleRate=rate;
        right->blockSize=size;
        std::fill(input.begin(),input.end(),0.f);
        right->render(input.data(),output.data(),size);
        if(right->latency!=capture->latency || right->inputLevelDbu!=capture->inputLevelDbu ||
           !std::all_of(output.begin(),output.end(),[](float x){return std::isfinite(x);}))
            throw std::invalid_argument("Inconsistent NAM channel pair.");
        capture->foundry=right->foundry=true;
        capture->right=std::move(right);
    }
    return capture;
}
}
