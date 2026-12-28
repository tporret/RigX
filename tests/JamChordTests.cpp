#include "../source/ui/JamChords.h"
#include <iostream>
using namespace jamchords;
#define CHECK(x) if (!(x)) { std::cerr << "Failed line " << __LINE__; return 1; }
int main()
{
    static_assert(activeCard(songs[9],2,0.499)==2 && activeCard(songs[9],2,0.5)==3);
    static_assert(activeCard(songs[8],3,0.9)==3 && activeCard(songs[8],7,0)==4);
    static_assert(!Bar::valid(255) && !Bar::valid(0) && !Bar::valid(0x010101));
    constexpr int pop[]={0,7,9,5}, anthem[]={0,8,3,10};
    for (int key:{0,2,7,9,4})
        for (int i=0;i<4;++i)
        {
            CHECK(chord(0,i,key,false).root==(key+pop[i])%12);
            CHECK(chord(7,i,key,true).root==(key+anthem[i])%12);
        }
    for (int key=0;key<12;++key)
    for (int song=0;song<8;++song)
    for (int i=0;i<songs[song].length;++i)
    for (bool m:{false,true})
    for (int v=0;v<4;++v)
    {
        auto c=chord(song,i,key,m);
        auto s=shape(c,std::min(2,v),v==3);
        int pitches=0;
        const int tuning[]={v==3?2:4,9,2,7,11,4};
        for (int j=0;j<6;++j)
        {
            int f=s.fret[j],n=s.finger[j];
            CHECK(f>=-1 && f<=14 && (f>0 ? n>=1 && n<=4 : n==0));
            if (f>=0) pitches|=1<<((tuning[j]+f+12-c.root)%12);
        }
        int expected=1|(1<<(v<2 && c.quality==diminished?6:7));
        if (v<2) expected|=1<<(c.quality==minor || c.quality==diminished?3:4);
        if (v<2 && c.quality==dominant) expected|=1<<10;
        // Open C7 omits the perfect fifth.
        if (!v && c.root==0 && c.quality==dominant) expected &= ~(1<<7);
        CHECK(pitches==expected);
    }

    constexpr int open[][6]={{4,9,2,7,11,4},{2,9,2,7,11,4},{3,8,1,6,10,3},{2,9,2,7,9,2}};
    for (int id=1;id<tokenCount;++id)
    for (int key=0;key<12;++key)
    for (bool m:{false,true})
    for (int t=0;t<4;++t)
    for (int v=0;v<7;++v)
    {
        auto c=resolve(Token(id),key,m);
        auto diagram=shape(c,v,t);
        int mask=0,first=99,last=0;
        for (int j=0;j<6;++j)
        {
            int f=diagram.fret[j],finger=diagram.finger[j];
            CHECK(f>=-1 && f<=17 && (f>0?finger>=1 && finger<=4:finger==0));
            if (v>=5 && (f>=0)!=(j>=(v==5?2:1) && j<=(v==5?4:3))) { std::cerr<<id<<" "<<key<<" "<<m<<" "<<t<<" "<<v; return 1; }
            if (f<0) continue;
            if (f>0) first=std::min(f,first);
            last=std::max(f,last);
            int p=(open[t][j]+f)%12;
            if (!mask && c.bass>=0 && v!=2) CHECK(p==c.bass);
            mask|=1<<((p+12-c.root)%12);
        }
        int wanted=v==2?129:tones(c.quality);
        if (last-first>3 || !(mask&1) || (mask&~wanted) || (wanted&~mask&~128))
        {
            std::cerr<<id<<" key "<<key<<" minor "<<m<<" tuning "<<t<<" voice "<<v<<" mask "<<mask;
            return 1;
        }
    }
}
