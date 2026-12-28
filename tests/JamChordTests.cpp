#include "../source/ui/JamChords.h"
#include <iostream>
using namespace jamchords;
#define CHECK(x) if (!(x)) { std::cerr << "Failed line " << __LINE__; return 1; }
int main()
{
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
}
