#pragma once
#include "CustomLookAndFeel.h"

namespace ui
{
// Display names only. Saved block IDs, plug-in identifiers and automation stay unchanged.
enum class Print { wave, clip, repeats, orbit, peaks, reels, valves, prism, steps };
struct Finish
{
    rigx::BuiltInType type;
    const char* name;
    const char* function;
    juce::uint32 start, end;
    Print motif;
    juce::Colour colour() const { return juce::Colour(start); }
    juce::Colour shadow() const { return juce::Colour(end); }
};

inline constexpr Finish finishes[] {
    {rigx::BuiltInType::halo, "HALO", "Vintage modulation", 0xff54deca,0xff123e47, Print::wave},
    {rigx::BuiltInType::powerAmp, "FORGE", "Tube power amp", 0xffdf8947,0xff462117, Print::wave},
    {rigx::BuiltInType::timber, "TIMBER", "Acoustic guitar", 0xffbc7838,0xff40241c, Print::wave},
    {rigx::BuiltInType::ember, "EMBER", "Multiband saturation", 0xffcc5522,0xff46182a, Print::wave},
    {rigx::BuiltInType::sculpt, "SCULPT", "Dynamic EQ", 0xff326c95,0xff11213c, Print::peaks},
    {rigx::BuiltInType::twin, "TWIN", "Guitar doubler", 0xff137c72,0xff17263f, Print::orbit},
    {rigx::BuiltInType::bigSqueeze, "Big Squeeze", "3-band compressor", 0xff247886,0xff122139, Print::peaks},
    {rigx::BuiltInType::fracture, "FRACTURE", "Granular looper", 0xff216986,0xff21183e, Print::prism},
    {rigx::BuiltInType::patina, "PATINA", "Stereo tape & effects", 0xffd47739,0xff492636, Print::reels},
    {rigx::BuiltInType::gate, "Latch", "Noise gate", 0xff008c89,0xff13304d, Print::steps},
    {rigx::BuiltInType::squeeze, "Squeeze", "Compressor", 0xff3975d6,0xff292354, Print::peaks},
    {rigx::BuiltInType::lift, "Lift", "Tilt boost", 0xffc26b24,0xff58251e, Print::prism},
    {rigx::BuiltInType::verdant, "Verdant", "Overdrive", 0xff109560,0xff073933, Print::clip},
    {rigx::BuiltInType::yellowDrive, "Honeycomb", "Overdrive", 0xffdb9509,0xff8f3609, Print::clip},
    {rigx::BuiltInType::riot, "Riot", "Distortion", 0xffdf3845,0xff611336, Print::clip},
    {rigx::BuiltInType::velvet, "Velvet", "Fuzz", 0xffbc419e,0xff43134e, Print::clip},
    {rigx::BuiltInType::chainsaw, "Chainsaw", "Heavy distortion", 0xffdb5421,0xff322236, Print::steps},
    {rigx::BuiltInType::contour, "Contour", "Parametric EQ", 0xff1b8fac,0xff203773, Print::peaks},
    {rigx::BuiltInType::blueChorus, "Lagoon", "Stereo chorus", 0xff00adb9,0xff19309c, Print::wave},
    {rigx::BuiltInType::dimension, "Dimension", "Spatial chorus", 0xff8965cd,0xff38206c, Print::orbit},
    {rigx::BuiltInType::jetFlange, "Mach One", "Flanger", 0xffdc4986,0xff482585, Print::wave},
    {rigx::BuiltInType::warmPhase, "Sunspin", "Phaser", 0xffef7834,0xff941851, Print::orbit},
    {rigx::BuiltInType::bucketDelay, "Patina", "Analog delay", 0xff159983,0xff17405a, Print::repeats},
    {rigx::BuiltInType::ambientFdnVerb, "Afterglow", "Ambient reverb", 0xffb94b93,0xff272476, Print::prism},
    {rigx::BuiltInType::microPitchDelay, "Parallax", "Detune delay", 0xff347dee,0xff562588, Print::orbit},
    {rigx::BuiltInType::crystalsReverseDelay, "Prism", "Reverse pitch delay", 0xff119cbd,0xff662b9f, Print::prism},
    {rigx::BuiltInType::ceiling, "Ceiling", "True peak limiter", 0xffc25b2c,0xff5e202d, Print::peaks},
    {rigx::BuiltInType::flux, "Flux", "Resonant filter", 0xff79a521,0xff005656, Print::wave},
    {rigx::BuiltInType::nebula, "Nebula", "Granular delay", 0xff9a42cf,0xff22337c, Print::peaks},
    {rigx::BuiltInType::transpose, "Transpose", "Polyphonic pitch", 0xff137fbc,0xff203666, Print::steps},
    {rigx::BuiltInType::ethereal, "Ethereal", "Spectral freeze", 0xff9b5de5,0xff34225f, Print::wave},
    {rigx::BuiltInType::silence, "Silence", "Spectral / HUSH Live", 0xff13868a,0xff183347, Print::peaks},
    {rigx::BuiltInType::looper, "Relay", "Pre-amp looper", 0xff009f86,0xff16415c, Print::reels},
    {rigx::BuiltInType::nam, "Foundry", "NAM capture", 0xffc47b40,0xff572831, Print::valves},
    {rigx::BuiltInType::aidax, "Kiln", "AIDA-X capture", 0xffc64553,0xff4d2256, Print::valves},
    {rigx::BuiltInType::namPedal, "NAM Pedal", "Pedal capture", 0xffe98435,0xff732633, Print::valves},
    {rigx::BuiltInType::irReverb, "IR Reverb", "Convolution reverb", 0xff278dcc,0xff272058, Print::wave},
    {rigx::BuiltInType::dualIR, "Baffle", "Dual IR cabinet", 0xff98714a,0xff383140, Print::reels},
    {rigx::BuiltInType::splitter, "Fork", "Signal splitter", 0xff2973aa,0xff193353, Print::prism},
    {rigx::BuiltInType::mixer, "Alloy", "Path mixer", 0xff986536,0xff472a31, Print::wave}
};

inline const Finish* finishFor(rigx::BuiltInType type)
{
    for(auto& f:finishes) if(f.type==type) return &f;
    return nullptr;
}

inline void screenPrint(juce::Graphics& g,const Finish& f,float x,float y)
{
    const auto white=juce::Colours::white;
    g.setColour(white.withAlpha(.94f));
    constexpr float pi=juce::MathConstants<float>::pi;
    switch(f.motif)
    {
        case Print::orbit:
            for(int i=-2;i<=2;++i)
                g.drawEllipse(x-16+i*8,y-12,32,24,1.3f);
            break;
        case Print::reels:
            for(int s:{-1,1}) {
                float cx=x+s*16;
                g.drawEllipse(cx-11,y-11,22,22,1.6f);
                g.fillEllipse(cx-3,y-3,6,6);
            }
            g.drawHorizontalLine(int(y+10),x-16,x+16);
            break;
        case Print::valves:
            for(int i=-1;i<=1;++i) {
                float cx=x+18*i;
                g.drawRoundedRectangle(cx-6,y-12,12,21,5,1.5f);
                g.drawLine(cx-3,y-5,cx,y+4,1.2f);
                g.drawLine(cx+3,y-5,cx,y+4,1.2f);
                for(int s:{-1,1}) g.drawLine(cx+3*s,y+9,cx+3*s,y+13,1.5f);
            }
            break;
        case Print::prism:
            for(int i=-2;i<=2;++i) {
                juce::Path p;
                p.addTriangle(x+i*8-15,y+11,x+i*8,y-12,x+i*8+15,y+11);
                g.strokePath(p,juce::PathStrokeType(1.25f));
            }
            break;
        case Print::peaks:
        case Print::repeats:
            for(int i=-10;i<=10;++i) {
                float a=f.motif==Print::peaks?std::abs(std::cos(.48f*i))*(1-.06f*std::abs(i))
                                              :std::exp(-.075f*(i+10))*std::abs(std::cos(.78f*(i+10)));
                g.fillRoundedRectangle(x+3.5f*i-1,y-1-12*a,2,2+24*a,1);
            }
            break;
        default:
            for(int line=0;line<(f.motif==Print::wave?4:1);++line) {
                juce::Path path;
                for(int i=0;i<=96;++i) {
                    float t=i/96.f, v=std::sin(4*pi*t+line*.58f);
                    if(f.motif==Print::clip) v=std::tanh(4*v);
                    if(f.motif==Print::steps) v=std::floor(4*t)*.6f-.9f;
                    float px=x-36+t*72,py=y-10*v+(line-1)*2;
                    if(i) path.lineTo(px,py); else path.startNewSubPath(px,py);
                }
                g.setColour(white.withAlpha(1.f-.19f*line));
                g.strokePath(path,juce::PathStrokeType(1.5f));
            }
    }
}

// Reserve the bottom of the enamel plate for live instruments when needed.
inline juce::Rectangle<int> nameplate(juce::Graphics& g,const Finish& f,juce::Rectangle<int> r,int meter=0)
{
    auto box=r.toFloat();
    juce::ColourGradient enamel(f.colour(),box.getX(),box.getY(),f.shadow(),box.getRight(),box.getBottom(),false);
    enamel.addColour(.55,f.colour().interpolatedWith(f.shadow(),.54f));
    g.setGradientFill(enamel);
    g.fillRoundedRectangle(box,6);
    g.setColour(juce::Colours::white.withAlpha(.26f));
    g.drawRoundedRectangle(box.reduced(.5f),6,1);
    juce::Graphics::ScopedSaveState save(g);
    g.reduceClipRegion(r.reduced(2));
    for(int i=0;i<6;++i) {
        g.setColour(juce::Colours::white.withAlpha(.055f));
        float ringRadius=box.getWidth()*(.45f+i*.085f);
        g.drawEllipse(box.getRight()-ringRadius,box.getY()-ringRadius,ringRadius*2,ringRadius*2,1);
    }
    auto panel=r.withSizeKeepingCentre(r.getWidth(),std::min(r.getHeight(),meter?meter+64:110));
    auto display=panel.removeFromBottom(meter).reduced(6,4);
    const int mid=panel.getCentreY()+(meter?0:17);
    if(!meter) screenPrint(g,f,float(panel.getCentreX()),float(mid-38));
    g.setColour(juce::Colours::white);
    g.setFont(font(meter?19.f:23.f,true,.045f));
    g.drawFittedText(juce::String(f.name).toUpperCase(),panel.withY(mid-20).withHeight(27).reduced(6,0),
                     juce::Justification::centred,1,.72f);
    g.setColour(juce::Colours::white.withAlpha(.9f));
    g.setFont(caps(10));
    g.drawFittedText(juce::String(f.function).toUpperCase(),panel.withY(mid+7).withHeight(15).reduced(6,0),
                     juce::Justification::centred,1,.75f);
    return display;
}
}
