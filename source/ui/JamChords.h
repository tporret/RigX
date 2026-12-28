#pragma once
#include <array>
#include <algorithm>

namespace jamchords
{
struct Song
{
    const char* style;
    int length;
    int degrees[12];
};
inline constexpr Song songs[] {
    {"Pop/Rock",4,{1,5,6,4}}, {"Classic Rock",3,{1,4,5}},
    {"Alt/Ballad",4,{6,4,1,5}}, {"12-Bar Blues",12,{1,1,1,1,4,4,1,1,5,4,1,5}},
    {"Jazz",3,{2,5,1}}, {"50s / Standard",4,{1,6,2,5}},
    {"Hard Rock / Modal",4,{1,7,6,7}}, {"Minor Anthem",4,{1,6,3,7}}
};
enum Quality { major, minor, dominant, diminished };
struct Chord { int root; Quality quality; const char* roman; };

inline Chord chord(int song,int bar,int key,bool minorKey)
{
    const int d=songs[song].degrees[bar%songs[song].length]-1;
    constexpr int offsets[][7]={{0,2,4,5,7,9,11},{0,2,3,5,7,8,10}};
    constexpr const char* numerals[][7]={{"I","ii","iii","IV","V","vi","vii dim"},
        {"i","ii dim","bIII","iv","v","bVI","bVII"}};
    const bool m=song>=6 || (minorKey && song!=3);
    const int root=(key+offsets[m][d])%12;
    if (song==3) return {root,dominant,d==0?"I7":d==3?"IV7":"V7"};
    if (m && d==4 && (song==4 || song==5)) return {root,major,"V"};
    const auto roman=numerals[m][d];
    if (d==(m?1:6)) return {root,diminished,roman};
    const bool minorChord=m ? (d==0 || d==3 || d==4) : (d==1 || d==2 || d==5);
    return {root,minorChord?minor:major,roman};
}

// Low E to high E. Repeated finger numbers indicate a barre.
struct Shape { std::array<int,6> fret,finger; };
inline Shape shape(Chord c,int voice,bool drop)
{
    const int r=c.root;
    if (voice==2)
    {
        const int f=(r+12-(drop?2:4))%12;
        const int top=f+(drop?0:2);
        return {{f,top,top,-1,-1,-1},{f?1:0,drop?(f?1:0):3,drop?(f?1:0):4,0,0,0}};
    }
    if (c.quality==diminished)
    {
        int f=(r+3)%12;
        return {{-1,f,f+1,f+2,f+1,-1},{0,f?1:0,2,4,3,0}};
    }
    if (!voice)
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
    const int e=(r+8)%12,a=(r+3)%12;
    const bool low=voice ? (e && (!a || e<a)) : e<a;
    const int f=low?e:a, b=f?1:0;
    const bool m=c.quality==minor, sev=c.quality==dominant;
    if (low) return {{f,f+2,sev?f:f+2,m?f:f+1,f,f},{b,3,sev?b:4,m?b:2,b,b}};
    if (m) return {{-1,f,f+2,f+2,f+1,f},{0,b,3,4,2,b}};
    return {{-1,f,f+2,sev?f:f+2,f+2,f},{0,b,2,sev?b:3,4,b}};
}
}
