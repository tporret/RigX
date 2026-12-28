#pragma once
#include "../core/JamCatalog.h"
#include <bit>
namespace jamchords
{
// Low E to high E. Repeated finger numbers indicate a barre.
struct Shape { std::array<int,6> fret,finger; };
inline Shape shape(const Chord& c,int voice,int tuning)
{
    const int r=c.root;
    constexpr int strings[][6]={{4,9,2,7,11,4},{2,9,2,7,11,4},{3,8,1,6,10,3},{2,9,2,7,9,2}};
    auto open=strings[tuning];
    if (voice==2)
    {
        int f=(r+12-open[0])%12, top=f+(open[0]==2?0:2);
        return {{f,top,top,-1,-1,-1},{f?1:0,top==f?(f?1:0):3,top==f?(f?1:0):4,0,0,0}};
    }
    if (!voice && !tuning && c.bass<0)
    {
        switch (r+12*c.quality)
        {
            case 0: return {{-1,3,2,0,1,0},{0,3,2,0,1,0}};
            case 2: return {{-1,-1,0,2,3,2},{0,0,0,1,3,2}};
            case 7: return {{3,2,0,0,0,3},{2,1,0,0,0,3}};
            case 14:return {{-1,-1,0,2,3,1},{0,0,0,2,3,1}};
            case 24:return {{-1,3,2,3,1,0},{0,3,2,4,1,0}};
            case 26:return {{-1,-1,0,2,1,2},{0,0,0,2,1,3}};
            case 31:return {{3,2,0,0,0,1},{3,2,0,0,0,1}};
            case 35:return {{-1,2,1,2,0,2},{0,2,1,3,0,4}};
        }
    }

    // Movable E and A forms in standard and uniform down-tuning.
    if ((voice==3 || voice==4) && (tuning==0 || tuning==2) && c.bass<0
        && (c.quality==major || c.quality==minor || c.quality==dominant))
    {
        int f=1+(r+11-open[voice-3])%12;
        bool m=c.quality==minor,seven=c.quality==dominant;
        if (voice==3) return {{f,f+2,seven?f:f+2,m?f:f+1,f,f},{1,3,seven?1:4,m?1:2,1,1}};
        if (m) return {{-1,f,f+2,f+2,f+1,f},{0,1,3,4,2,1}};
        return {{-1,f,f+2,seven?f:f+2,f+2,f},{0,1,2,seven?1:3,4,1}};
    }
    // Search four-fret windows. Prefer complete chords, then the requested
    // bass string, then more strings. Triads omit the fifth for extensions.
    const bool triad=voice>=5;
    int wanted=tones(c.quality);
    if (triad && std::popcount(unsigned(wanted))>3) wanted &= ~128;
    Shape candidate{},best{};
    int bestScore=-10000;
    for (int base=1;base<=(triad?14:11);++base)
    {
        auto visit=[&](auto&& self,int j,int mask,int count,int low)->void
        {
            if (j==6)
            {
                if (!(mask&1) || count<3) return;
                int score=1000*std::popcount(unsigned(mask))+20*count-base;
                if ((voice==3 && low==0) || (voice==4 && low==1)) score+=200;
                if (score<=bestScore) return;
                // A finger may barre across higher frets, never across an open string.
                int finger=0;
                for (int f=base;f<base+4;++f)
                {
                    int barre=0;
                    for (int k=0;k<6;++k)
                    {
                        int n=candidate.fret[k];
                        if (n<f) barre=0;
                        if (n==f)
                        {
                            if (!barre) barre=++finger;
                            candidate.finger[k]=barre;
                        }
                        if (n<=0) candidate.finger[k]=0;
                    }
                }
                if (finger<=4) { bestScore=score; best=candidate; }
                return;
            }
            const int start=voice==5?2:1;
            if (!triad || j<start || j>=start+3)
            {
                candidate.fret[j]=-1;
                self(self,j+1,mask,count,low);
                if (triad) return;
            }
            for (int f=voice==0?0:base;f<base+4;++f)
            {
                if (f && f<base) continue;
                int p=(open[j]+f)%12,bit=1<<((p+12-r)%12);
                if (!(wanted&bit) || (triad && (mask&bit))) continue;
                if (!count && (!triad || c.bass>=0) && p!=(c.bass<0?r:c.bass)) continue;
                candidate.fret[j]=f;
                self(self,j+1,mask|bit,count+1,count?low:j);
            }
        };
        visit(visit,0,0,0,-1);
    }
    if (bestScore<0 && triad) return shape(c,1,tuning);
    return best;
}
}
