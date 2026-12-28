#pragma once
#include "PreAmpLooper.h"
#include "JamCatalog.h"

namespace rigx
{
struct FretMap
{
    // Strings are numbered high E to low E. All pitches use C = 0.
    static constexpr int tunings[4][6] {{4,11,7,2,9,4},{4,11,7,2,9,2},
                                         {3,10,6,1,8,3},{2,9,7,2,9,2}};
    static constexpr const char* names[] {"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
    static constexpr const char* intervals[] {"1","b2","2","b3","3","4","b5","5","b6","6","b7","7"};
    static constexpr const char* scales[] {"100101010010","101010010100","101011010101",
        "101101011010","101101010110","101011010110","100101110010"};
    static int pitch(int tuning,int string,int fret) { return (tunings[tuning][string]+fret)%12; }
    static int interval(int pitchClass,int key) { return (pitchClass+12-key)%12; }
    static bool contains(int scale,int degree) { return scales[scale][degree]=='1'; }
    static bool chord(int degree) { return degree==0 || degree==3 || degree==4 || degree==7; }
    static bool visible(int position,int key,int tuning,int fret)
    {
        if (!position) return true;
        constexpr int starts[] {0,3,5,7,10};
        const int start = interval(key,tunings[tuning][5])+starts[position-1];
        return fret>=start && fret<=start+4;
    }
};

class JamEngine
{
public:
    enum Setting { Bpm, Meter, CountIn, Key, Scale, Tuning, Style, Energy, Complexity, Volume,
                   Room, Intervals, Position, ChordView, Progression, Voicing, Targets, Count };
    struct Spec { const char* id; int initial, min, max; };
    static constexpr Spec specs[Count] {
        {"bpm",110,30,300},{"meter",0,0,3},{"countIn",0,0,1},{"key",9,0,11},
        {"scale",0,0,6},{"tuning",0,0,3},{"genre",0,0,5},{"energy",45,0,100},
        {"complexity",30,0,100},{"volume",60,0,100},{"room",12,0,100},
        {"intervals",0,0,1},{"position",0,0,5},
        {"chordView",0,0,1},{"progression",0,0,int(std::size(jamchords::songs))-1},{"voicing",0,0,6},{"targets",0,0,1} };
    std::array<std::atomic<int>,Count> settings {};
    std::array<std::atomic<int>,jamchords::capacity> chart {};
    std::atomic<uint64_t> pattern {0};
    std::atomic<bool> playing {false}, counting {false};
    std::atomic<int> step {-1};
    std::atomic<double> effectiveBpm {110}, barPhase {0};
    JamEngine();
    void selectStyle(int);
    void selectMeter(int);
    juce::var snapshot() const;
    static bool valid(const juce::var&);
    void restore(const juce::var&);
    void prepare(double);
    // Called once per graph chunk. The offset is -1 when no downbeat falls inside.
    void schedule(PreAmpLooper&,int samples) noexcept;
    void mixAfterGraph(juce::AudioBuffer<float>&,const PreAmpLooper&) noexcept;
private:
    enum Voice { Kick,Snare,Closed,Open,Ride,Crash,Perc,Click,Voices };
    struct Sound { float amplitude=0, decay=0, phase=0, increment=0, sweep=0; };
    std::array<Sound,Voices> sounds {};
    std::array<std::vector<float>,2> room;
    std::array<size_t,2> cursor {};
    std::array<int,2> filled {};
    juce::SmoothedValue<float> gain;
    double rate=0, phase=0, period=1, tempo=0;
    int previous=-1, clickBeat=-1, meter=0, genre=0, energy=0, complexity=0;
    unsigned bar=0, random=12345;
    float lastNoise=0;
    bool running=false, intro=false, following=false;
    uint64_t grid=0;
    void hit(Voice,float) noexcept;
    void trigger(int) noexcept;
    float synth() noexcept;
};
}
