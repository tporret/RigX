#include "PreAmpLooper.h"

namespace rigx
{
void PreAmpLooper::prepare(double hz)
{
    midiCount=0;
    if (rate == hz || hz <= 0) return;
    rate = hz;
    pending={};
    ramp = std::max(1, int(rate * 0.003));
    for (auto& t : tracks)
    {
        t = Track{};
        const auto capacity = size_t(rate * 60);
        for (auto& bank : t.bank) bank.resize(capacity);
        t.selected.resize((capacity + 63) / 64);
        t.gain.reset(ramp);
        t.gain.setCurrentAndTargetValue(0);
    }
    monitor.reset(ramp);
    wet.reset(ramp);
    monitor.setCurrentAndTargetValue(dry.load());
    wet.setCurrentAndTargetValue(mix.load());
    publish();
}

bool PreAmpLooper::send(size_t track, Action a) noexcept
{
    const auto h = head.load(std::memory_order_relaxed);
    if (track >= tracks.size() || h - tailIndex.load(std::memory_order_acquire) >= events.size())
        return false;
    events[h % events.size()] = { track, a };
    head.store(h + 1, std::memory_order_release);
    return true;
}

// Each bit chooses the current stereo frame. Toggle just the recorded region,
// including a partial pass crossing zero, without copying a loop on undo.
void PreAmpLooper::Track::flip(int begin, int end) noexcept
{
    while (begin < end)
    {
        const int count = std::min(64 - begin % 64, end - begin);
        selected[size_t(begin / 64)] ^= (~uint64_t(0) >> (64 - count)) << (begin % 64);
        begin += count;
    }
}

void PreAmpLooper::Track::command(Action a, int ramp) noexcept
{
    const auto transition = [this,ramp]
    {
        tail = last;
        fade = fadeLength = ramp;
    };
    if (a == Action::Clear || a == Action::Record)
    {
        transition();
        pos = size = written = start = 0;
        undone = false;
        state = a == Action::Record ? State::Recording : State::Empty;
        return;
    }
    if (state == State::Empty) return;
    if (a == Action::Undo || a == Action::Redo)
    {
        if (!written || state == State::Overdubbing || undone != (a == Action::Redo)) return;
        flip(start, std::min(size, start + written));
        flip(0, start + written - size);
        undone = !undone;
        transition();
        return;
    }
    const bool ending = state == State::Overdubbing;
    if (ending)
    {
        // Taper the end even when the user stops mid-pass.
        const int n = std::min(written, ramp);
        for (int j = 0; j < n; ++j)
        {
            const int k = (pos + size - 1 - j) % size;
            const int b = int((selected[size_t(k/64)] >> (k%64)) & 1);
            auto& now = bank[b][size_t(k)];
            const auto old = bank[1-b][size_t(k)];
            const float f = float(j) / float(n);
            now = { old.l + (now.l-old.l)*f, old.r + (now.r-old.r)*f };
        }
        state = a == Action::PlayPause ? State::Paused : State::Playing;
    }
    else if (state == State::Recording)
    {
        if (!size) return;
        pos = 0;
        state = State::Playing;
    }
    else if (a == Action::PlayPause)
        state = state == State::Paused ? State::Playing : State::Paused;
    if (a == Action::Overdub && !ending)
    {
        written = 0;
        start = pos;
        undone = false;
        state = State::Overdubbing;
    }
    transition();
}

PreAmpLooper::Frame PreAmpLooper::Track::tick(Frame in, int ramp) noexcept
{
    Frame out;
    if (state == State::Recording)
    {
        bank[0][size_t(size)] = in;
        if (size % 64 == 0) selected[size_t(size/64)] = 0;
        if (++size == int(bank[0].size())) command(Action::PlayPause, ramp);
    }
    else if (state == State::Playing || state == State::Overdubbing)
    {
        const auto k = size_t(pos);
        auto& bits = selected[k / 64];
        const int b = int((bits >> (k%64)) & 1);
        out = bank[b][k];
        if (state == State::Overdubbing)
        {
            const float f = std::min(1.f, float(written) / float(ramp));
            bank[1-b][k] = {out.l + in.l*f, out.r + in.r*f};
            bits ^= uint64_t(1) << (k%64);
            ++written;
        }
        if (++pos == size) pos = 0;
        if (state == State::Overdubbing && written == size)
            command(Action::Overdub, ramp);
    }
    if (fade > 0)
    {
        const float f = float(fade--) / float(fadeLength);
        out = {out.l + (tail.l-out.l)*f, out.r + (tail.r-out.r)*f};
    }
    last = out;
    if (pos == 0 && size && (state == State::Playing || state == State::Overdubbing))
    {
        tail = last;
        fade = fadeLength = std::min(ramp, size/3);
    }
    return out;
}

void PreAmpLooper::dispatch(size_t index,Action a) noexcept
{
    auto& t=tracks[index];
    if (a==Action::Record && t.state==State::Recording) a=Action::PlayPause;
    t.command(a,ramp);
}

void PreAmpLooper::process(juce::AudioBuffer<float>& buffer, const juce::AudioBuffer<float>* di) noexcept
{
    if (!rate || buffer.getNumChannels() < 2) return;
    // A cancelled drum transport must not start a previously armed take.
    if (!snap) pending={};
    auto cursor = tailIndex.load(std::memory_order_relaxed);
    const auto finish = head.load(std::memory_order_acquire);
    size_t m=0;
    while (cursor != finish || m<midiCount)
    {
        const auto e = cursor!=finish ? events[cursor++ % events.size()] : midiEvents[m++];
        if (e.action == Action::ClearAll || e.action == Action::ResetSession)
        {
            pending={};
            for (auto& t : tracks)
            {
                t.command(Action::Clear, ramp);
                if (e.action == Action::ResetSession)
                    t.last = t.tail = {};
            }
        }
        else if (snap && (e.action==Action::Record || e.action==Action::Overdub
                   || (e.action==Action::PlayPause && tracks[e.track].state==State::Recording)))
        {
            auto& p=pending[e.track];
            if (p==e.action) p.reset();
            else p=e.action;
        }
        else
        {
            pending[e.track].reset();
            dispatch(e.track,e.action);
        }
    }
    midiCount=0;
    tailIndex.store(cursor, std::memory_order_release);
    monitor.setTargetValue(dry.load());
    wet.setTargetValue(mix.load());
    bool solo = false;
    for (auto& c : channels) solo |= c.solo.load();
    for (size_t i=0; i<tracks.size(); ++i)
    {
        auto& c = channels[i];
        tracks[i].gain.setTargetValue(c.mute || (solo && !c.solo) ? 0.f : c.level.load());
    }
    auto* l = buffer.getWritePointer(0);
    auto* r = buffer.getWritePointer(1);
    // Capture the graph input even if a processor precedes this PRE slot.
    // The monitor follows the live slot signal so preceding effects stay audible.
    const auto* inL = di ? di->getReadPointer(0) : l;
    const auto* inR = di ? di->getReadPointer(1) : r;
    for (int j=0; j<buffer.getNumSamples(); ++j)
    {
        if (snap && j==boundary)
            for (size_t i=0;i<pending.size();++i)
                if (pending[i]) { dispatch(i,*pending[i]); pending[i].reset(); }
        const Frame input { inL[j], inR[j] };
        Frame sum;
        for (auto& t : tracks)
        {
            const auto v = t.tick(input, ramp);
            const float gain = t.gain.getNextValue();
            sum.l += v.l*gain;
            sum.r += v.r*gain;
        }
        const float d = monitor.getNextValue(), w = wet.getNextValue();
        l[j] = d*l[j] + w*sum.l;
        r[j] = d*r[j] + w*sum.r;
    }
    publish();
}

void PreAmpLooper::publish() noexcept
{
    for (size_t i=0; i<tracks.size(); ++i)
    {
        const auto& t = tracks[i];
        auto& c = channels[i];
        c.armed=pending[i].has_value();
        c.state = t.state;
        c.progress = t.state == State::Recording ? float(t.size)/float(t.bank[0].size())
                   : t.size ? float(t.pos)/float(t.size) : 0.f;
        c.canUndo = t.written && !t.undone && t.state != State::Overdubbing;
        c.canRedo = t.written && t.undone;
    }
    const int n = tracks[0].state == State::Recording ? 0 : tracks[0].size;
    double tempo = n ? 240.0 * rate * bars.load() / n : 0;
    while (tempo > 200) tempo *= 0.5;
    while (tempo > 0 && tempo < 60) tempo *= 2;
    length = n;
    bpm = tempo;
}

bool PreAmpLooper::isPlaying() const noexcept
{
    const auto s = channels[0].state.load();
    return isActive() && (s == State::Playing || s == State::Overdubbing);
}
}
