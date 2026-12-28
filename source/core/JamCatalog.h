#pragma once
#include <array>
#include <algorithm>
#include <string>

namespace jamchords
{
enum Quality { major, minor, dominant, diminished, sus2, sus4, add9, maj7, min7, natural };
inline constexpr const char* suffix[]{"","m","7","dim","sus2","sus4","add9","maj7","m7"};
// Stable preset IDs. Absolute degrees use the major scale as reference.
enum Token { none,I,II,III,IV,V,VI,VII,flatVII,flatVI,one7,four7,five7,
             twoMinor7,oneMaj7,oneAdd,fourSus2,fiveSus4,oneOver3,fourMinor,
             two7,flatTwo7,oneMinor,flatIII,fiveMajor,oneMinor7,tokenCount };
struct Degree { int number; Quality quality=natural; int alteration=0; bool inverted=false; };
inline constexpr Degree degrees[] {
    {0},{1},{2},{3},{4},{5},{6},{7},{7,major,-1},{6,major,-1},
    {1,dominant},{4,dominant},{5,dominant},{2,min7},{1,maj7},{1,add9},
    {4,sus2},{5,sus4},{1,natural,0,true},{4,minor},{2,dominant},
    {2,dominant,-1},{1,minor},{3,major,-1},{5,major},{1,min7}
};
static_assert(std::size(degrees)==tokenCount);
constexpr int capacity=16;
struct Bar
{
    Token first,second,alternate;
    constexpr Bar(Token a=none,Token b=none,Token alt=none):first(a),second(b),alternate(alt){}
    constexpr int pack() const { return first+256*second+65536*alternate; }
    static constexpr Bar unpack(int x) { return {Token(x&255),Token((x>>8)&255),Token((x>>16)&255)}; }
    static constexpr bool valid(int x)
    {
        return x>0 && x<tokenCount*65536 && (x&255)>0 && (x&255)<tokenCount
            && ((x>>8)&255)<tokenCount && !(x>=65536 && (x&65280));
    }
};
struct Song { const char* style; int length; Bar bars[capacity]; };
inline constexpr Song songs[] {
    {"Pop/Rock",4,{I,V,VI,IV}}, {"Classic Rock",3,{I,IV,V}},
    {"Alt/Ballad",4,{VI,IV,I,V}},
    {"12-Bar Blues",12,{one7,one7,one7,one7,four7,four7,one7,one7,five7,four7,one7,five7}},
    {"Jazz",3,{II,fiveMajor,I}}, {"50s / Standard",4,{I,VI,II,fiveMajor}},
    {"Hard Rock / Modal",4,{I,flatVII,flatVI,flatVII}}, {"Minor Anthem",4,{oneMinor,flatVI,flatIII,flatVII}},
    {"Jazz turnaround",4,{twoMinor7,five7,oneMaj7,{five7,none,oneMaj7}}},
    {"Suspended",4,{oneAdd,fourSus2,{fiveSus4,fiveMajor},I}},
    {"Walking bass",4,{I,oneOver3,IV,{V,I}}},
    {"Borrowed iv",4,{I,IV,fourMinor,I}},
    {"Minor cadence",4,{oneMinor7,flatVI,{fourMinor,five7},oneMinor}},
    {"Double dominant",4,{I,two7,five7,{V,none,I}}},
    {"Tritone",3,{twoMinor7,flatTwo7,oneMaj7}}
};
constexpr int activeCard(const Song& chart,int current,double fraction)
{
    int bar=current%chart.length;
    int index=bar;
    for (int i=0;i<bar;++i) if (chart.bars[i].second || chart.bars[i].alternate) ++index;
    auto b=chart.bars[bar];
    return index+int((b.second && fraction>=0.5) || (b.alternate && (current/chart.length)%2));
}
constexpr bool validCatalog()
{
    for (auto d:degrees) if (d.number<0 || d.number>7 || d.quality>natural) return false;
    for (auto& s:songs)
    {
        if (s.length<1 || s.length>capacity) return false;
        for (int i=0;i<s.length;++i) if (!Bar::valid(s.bars[i].pack())) return false;
    }
    return true;
}
static_assert(validCatalog());
struct Chord { int root; Quality quality; std::string roman; int bass=-1; };
inline Chord resolve(Token id,int key,bool m)
{
    auto d=degrees[id];
    constexpr int offsets[][7]={{0,2,4,5,7,9,11},{0,2,3,5,7,8,10}};
    constexpr Quality qualities[][7]={{major,minor,minor,major,major,minor,diminished},
                                      {minor,diminished,major,minor,minor,major,major}};
    constexpr const char* numerals[][7]={{"I","II","III","IV","V","VI","VII"},
                                         {"i","ii","iii","iv","v","vi","vii"}};
    int i=d.number-1;
    int pitch=offsets[m && d.quality==natural][i]+d.alteration;
    auto q=d.quality==natural?qualities[m][i]:d.quality;
    int root=(key+pitch+12)%12;
    std::string name=pitch<offsets[0][i]?"b":"";
    name+=numerals[q==minor || q==min7 || q==diminished][i];
    if (q!=minor) name+=q==min7?"7":suffix[q];
    return {root,q,name,d.inverted?(root+(q==minor?3:4))%12:-1};
}
inline Chord chord(int song,int bar,int key,bool m)
{
    auto& s=songs[song];
    return resolve(s.bars[bar%s.length].first,key,m);
}
inline int tones(Quality q)
{
    constexpr int masks[]={145,137,1169,73,133,161,149,2193,1161};
    return masks[q];
}
inline std::array<Token,4> suggestions(int root,int key,bool m)
{
    int step=(root+12-key)%12;
    return {step==7?I:step==0?IV:V,step==2?five7:two7,
            step==5 || m?flatVII:fourMinor,step==7?flatTwo7:fiveSus4};
}
}
