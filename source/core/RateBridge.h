#pragma once
#include <algorithm>
#include <cmath>
#include <numbers>
#include <numeric>
#include <vector>

namespace rigx::detail {
// Causal windowed-sinc interpolation. Coefficients and mirrored history are
// built once by the capture worker; the render path uses contiguous dot products.
class RateFilter
{
public:
    // The reduced output rate is the exact number of fractional positions.
    // For unusual rates, interpolate a bounded bank instead of rounding lags.
    static int period(double from,double to) noexcept {
        if(from!=std::floor(from) || to!=std::floor(to) || from<1 || to<1 ||
           from>1.e7 || to>1.e7) return 0;
        return int(to)/std::gcd(int(from),int(to));
    }
    static double i0(double x) noexcept {
        double sum=1,term=1;
        for(int k=1;k<=24;++k) {
            term*=x*x/(4.*k*k);
            sum+=term;
            if(term<1.e-16*sum) break;
        }
        return sum;
    }
    RateFilter(double ratio,int period)
        : radius(int(std::ceil(64 / std::min(1.0, ratio)))),
          length(2 * radius + 1), capacity(length + int(std::ceil(1 / ratio)) + 2),
          exact(period>0 && period<=1024), phases(exact?period:1024),
          history(2 * capacity), table((phases + 1) * length)
    {
        constexpr double pi = std::numbers::pi;
        const double cutoff = 0.952 * std::min(1.0, ratio);
        const double scale=i0(9.6);
        for (int p = 0; p <= phases; ++p)
        {
            auto* row = table.data() + p * length;
            double sum = 0;
            for (int k = 0; k < length; ++k)
            {
                const double x = k - radius - double(p) / phases;
                const double a = x / radius;
                const double window = std::abs(x) >= radius ? 0 : i0(9.6*std::sqrt(1-a*a))/scale;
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
        const double position=(lag-offset)*phases;
        const auto* start=history.data()+head+offset;
        auto dot=[&](int p) noexcept {
            const float* row=table.data()+p*length;
            // Independent accumulators shorten the dependency chain.
            float a=0,b=0,c=0,d=0;
            int k=0;
            for(;k+3<length;k+=4) {
                a+=start[k]*row[k]; b+=start[k+1]*row[k+1];
                c+=start[k+2]*row[k+2]; d+=start[k+3]*row[k+3];
            }
            for(;k<length;++k) a+=start[k]*row[k];
            return (a+b)+(c+d);
        };
        if(exact) return dot(int(position+.5));
        const int p=std::min(phases-1,int(position));
        return std::lerp(dot(p),dot(p+1),float(position-p));
    }

    const int radius;
private:
    const int length, capacity;
    const bool exact;
    const int phases;
    int head = 0;
    std::vector<float> history, table;
};

struct RateBridge
{
    RateBridge(double host, double trained, int size)
        : ratio(trained / host), ticks(host), step(trained), clock(host),
          up(ratio,RateFilter::period(host,trained)), down(1 / ratio,RateFilter::period(trained,host)),
          input(int(std::ceil(size * ratio)) + 2), output(input.size()), frames(size), fractions(size)
    {
        const double delay = up.radius + (down.radius + 1) / ratio;
        latency = int(std::ceil(delay));
        padding = latency - delay;
    }

    template<class Model>
    void process(Model& model, const float* src, float* dst, int n) noexcept
    {
        int used = 0;
        for (int i = 0; i < n; ++i)
        {
            up.push(src[i]);
            // One shared fractional clock keeps both legs aligned across arbitrary blocks.
            // Integer-Hz clocks retain exact remainders even for long renders.
            const int ready = int(clock/ticks);
            clock -= ready*ticks;
            const double phase=clock/ticks;
            fractions[i] = phase;
            for (int j = ready - 1; j >= 0; --j)
                input[used++] = up.read((j + phase) / ratio + padding);
            frames[i] = used;
            clock += step;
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

    double ratio, ticks, step, clock, padding = 0;
    int latency = 0;
    RateFilter up, down;
    std::vector<float> input, output;
    std::vector<int> frames;
    std::vector<double> fractions;
};

}
