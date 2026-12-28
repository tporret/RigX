#include "TunerPanel.h"

using namespace palette;
TunerPanel::TunerPanel(rigx::Tuner& t):tuner(t) {
    for(auto* menu:{&tuning,&reference}) addAndMakeVisible(menu);
    tuning.setName("Tuning preset");
    tuning.addItemList({"Standard","Drop D","Eb Standard","DADGAD"},1);
    tuning.setSelectedId(tuner.tuning+1,juce::dontSendNotification);
    tuning.onChange=[this]{ tuner.tuning=tuning.getSelectedId()-1; refresh(); };
    reference.setName("A4 reference");
    for(int hz=432;hz<=446;++hz) reference.addItem("A4   "+juce::String(hz)+" Hz",hz);
    reference.setSelectedId(tuner.reference,juce::dontSendNotification);
    reference.onChange=[this]{ tuner.reference=reference.getSelectedId(); refresh(); };
    addAndMakeVisible(mute);
    mute.setName("Mute output");
    mute.setTooltip("Mute the full output, including Jam, while the tuner is open");
    mute.onClick=[this]{ tuner.mute=!tuner.mute.load(); refresh(); };
    addAndMakeVisible(automatic);
    automatic.onClick=[this]{ tuner.selected=-1; refresh(); };
    for(int i=0;i<6;++i) {
        addAndMakeVisible(strings[i]);
        strings[i].setName("String "+juce::String(6-i));
        strings[i].onClick=[this,i]{ tuner.selected=i; refresh(); };
    }
    refresh();
}

juce::String TunerPanel::note(int midi) const {
    static const char* sharps[]{"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    static const char* flats[]{"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"};
    return juce::String((tuner.tuning==2?flats:sharps)[midi%12])+juce::String(midi/12-1);
}

void TunerPanel::refresh() {
    automatic.setToggleState(tuner.selected<0,juce::dontSendNotification);
    mute.setToggleState(tuner.mute.load(),juce::dontSendNotification);
    mute.setButtonText(tuner.mute.load()?"Output muted":"Mute output");
    for(int i=0;i<6;++i) {
        strings[i].setButtonText(juce::String(6-i)+"   "+note(tuner.strings[tuner.tuning][i]));
        strings[i].setToggleState(tuner.selected==i,juce::dontSendNotification);
    }
    pitch=tuner.describe(pitch.hz);
    repaint();
}

void TunerPanel::tick() {
    pitch=tuner.poll();
    needle+=.5f*(float(std::clamp(pitch.cents,-50.,50.))-needle);
    repaint();
}

void TunerPanel::resized() {
    plate=getLocalBounds().withSizeKeepingCentre(std::min(900,getWidth()-44),std::min(560,getHeight()-32));
    auto inner=plate.reduced(32,22);
    auto bar=inner.removeFromTop(32);
    mute.setBounds(bar.removeFromRight(145));
    bar.removeFromRight(12);
    reference.setBounds(bar.removeFromRight(135));
    bar.removeFromRight(12);
    tuning.setBounds(bar.removeFromRight(170));
    auto row=inner.removeFromBottom(39);
    int w=(row.getWidth()+8)/7;
    for(int i=0;i<7;++i) (i?strings[i-1]:automatic).setBounds(row.getX()+i*w,row.getY(),w-8,39);
    screen=inner.withTrimmedTop(18).withTrimmedBottom(51);
}

void TunerPanel::paint(juce::Graphics& g) {
    g.fillAll(base);
    auto box=plate.toFloat();
    g.setGradientFill(juce::ColourGradient(juce::Colour(0xff303741),0,box.getY(),panel,0,box.getBottom(),false));
    g.fillRoundedRectangle(box,12);
    g.setColour(rule.brighter(.25f));
    g.drawRoundedRectangle(box.reduced(.5f),12,1);
    for(int x:{plate.getX()+13,plate.getRight()-13}) for(int y:{plate.getY()+13,plate.getBottom()-13}) {
        g.setColour(base); g.fillEllipse(float(x-4),float(y-4),8,8);
        g.setColour(faint); g.drawLine(float(x-2),float(y+2),float(x+2),float(y-2),1);
    }
    auto label=[&](juce::String s,juce::Rectangle<int> r,juce::Colour c,float height) {
        g.setColour(c); g.setFont(ui::font(height,true,.045f));
        g.drawFittedText(s,r,juce::Justification::centred,1);
    };
    label("PRECISION TUNER",{plate.getX()+24,plate.getY()+22,185,32},text,15);
    g.setColour(juce::Colour(0xff0c1217)); g.fillRoundedRectangle(screen.toFloat(),8);
    g.setColour(faint); g.drawRoundedRectangle(screen.toFloat(),8,1);
    bool valid=pitch.hz>0, locked=valid && std::abs(pitch.cents)<=1;
    auto colour=locked?live:gold;
    int cx=screen.getCentreX(),top=screen.getY(),bottom=screen.getBottom();
    int span=screen.getWidth()/2-65;
    auto y=[&](float cents){ return top+54+int(cents*cents*.016f); };
    for(int i=-50;i<=50;++i) {
        int x=cx+span*i/50;
        int h=i%10==0?23:i%5==0?15:8;
        int ty=y(float(i));
        g.setColour(std::abs(i)<=1?live:i%5?rule:muted);
        g.fillRect(x-1,ty,2,h);
        if(i%10==0) label((i>0?juce::String("+"):juce::String())+juce::String(i),
                          {x-24,ty-26,48,20},i?muted:live,13);
    }
    if(valid) {
        int x=cx+int(span*needle/50);
        g.setColour(colour.withAlpha(.15f)); g.fillRoundedRectangle(float(x-7),float(y(needle)-4),14,43,6);
        g.setColour(colour); g.fillRoundedRectangle(float(x-2),float(y(needle)-4),4,43,2);
    }
    int mid=(top+100+bottom-47)/2;
    int target=tuner.selected<0?pitch.midi:tuner.strings[tuner.tuning][tuner.selected];
    label(target<0?"--":note(target),{cx-130,mid-62,260,124},valid?colour:muted,102);
    label("INPUT",{cx-325,mid-28,170,20},muted,11);
    label(valid?juce::String(pitch.hz,2)+" Hz":"-- Hz",{cx-325,mid-6,170,38},text,23);
    label("CENTS",{cx+155,mid-28,170,20},muted,11);
    label(valid?(pitch.cents>0?juce::String("+"):juce::String())+juce::String(pitch.cents,1):"--",
          {cx+155,mid-6,170,38},valid?colour:text,25);
    label(!valid?"PLAY ONE STRING":locked?"IN TUNE":pitch.cents<0?"FLAT   /   TUNE UP":"SHARP   /   TUNE DOWN",
          {cx-200,bottom-46,400,30},valid?colour:muted,14);
    label("AUTO DETECT    /    SELECT A STRING TO LOCK ITS TARGET",
          {cx-300,bottom+8,600,34},muted,11);
}
