#pragma once
#include <atomic>
namespace rigx {
struct FractureDisplay {
    std::atomic<float> peaks[96]{}, voices[16]{};
    std::atomic<int> head{0}, transport{0};
    std::atomic<float> seconds{0};
};
}
