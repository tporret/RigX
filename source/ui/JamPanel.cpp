#include "JamPanel.h"
#include "JamChords.h"

using namespace palette;
using Map=rigx::FretMap;
using Loop=rigx::PreAmpLooper;
namespace
{
const juce::Colour lanes[] {gold,juce::Colour(0xffe68e81),mint,blue};
void label(juce::Graphics& g,juce::Rectangle<int> r,const juce::String& s,juce::Colour colour=muted)
{
    g.setColour(colour);
    g.setFont(ui::caps(10));
    g.drawText(s,r,juce::Justification::centredLeft);
}
void lit(juce::TextButton& b,bool on) { b.setToggleState(on,juce::dontSendNotification); }
}

void JamPanel::Neck::paint(juce::Graphics& g)
{
    g.fillAll(base);
    const float w=float(getWidth())/25.f,h=float(getHeight()-20)/6.f;
    const int d=std::min({34,int(w)-4,int(h)-2,int(h*0.68f)+5});
    for (int f=0;f<=24;++f)
    {
        const float x=w*float(f);
        const bool show=Map::visible(position,key,tuning,f);
        const bool mark=f==0 || f%12==0 || f%12==3 || f%12==5 || f%12==7 || f%12==9;
        g.setColour(show ? (mark ? raised : panel) : base);
        g.fillRect(x,0.f,w,float(getHeight()-20));
        g.setColour(f==1 ? muted : rule);
        g.fillRect(x,0.f,f==1 ? 3.f : 1.f,6*h);
        g.setColour(mark ? text : muted);
        g.setFont(ui::font(11,mark));
        g.drawText(juce::String(f),int(x),getHeight()-19,int(w),18,juce::Justification::centred);
    }
    for (int s=0;s<6;++s)
    {
        const float y=h*(float(s)+0.5f);
        g.setColour(faint.withAlpha(0.58f));
        g.drawLine(0,y,float(getWidth()),y,0.7f+0.21f*float(s));
        for (int f=0;f<=24;++f)
        {
            const int p=Map::pitch(tuning,s,f),deg=Map::interval(p,mask?root:key);
            if ((mask ? !(mask & (1<<deg)) : !Map::contains(scale,deg)) || !Map::visible(position,key,tuning,f)) continue;
            const bool bright=mask || Map::chord(deg);
            auto dot=juce::Rectangle<int>(d,d).withCentre({int(w*(float(f)+0.5f)),int(y)});
            g.setColour(base);
            g.fillEllipse(dot.toFloat().expanded(1));
            g.setColour(deg==0 ? gold : bright ? text : rule);
            g.fillEllipse(dot.toFloat());
            g.setFont(ui::font(std::min(18.f,float(d)*0.56f),true));
            g.setColour(bright ? base : juce::Colour(0xffc1c9d4));
            g.drawText(intervals ? Map::intervals[deg] : Map::names[p],dot,juce::Justification::centred);
        }
    }
}

JamPanel::JamPanel(rigx::GraphEngine& g) : graph(g),jam(g.jam),loop(g.looper)
{
    setOpaque(true);
    addChildComponent(cards);
    addAndMakeVisible(scales);
    addAndMakeVisible(chords);
    scales.setConnectedEdges(juce::Button::ConnectedOnRight);
    chords.setConnectedEdges(juce::Button::ConnectedOnLeft);
    scales.onClick=[this]{ change(J::ChordView,0); };
    chords.onClick=[this]{ change(J::ChordView,1); };
    neck.setBufferedToImage(true);
    addAndMakeVisible(neck);
    auto combo=[this](juce::ComboBox& b,J::Setting id,const juce::StringArray& choices)
    {
        addAndMakeVisible(b);
        b.setName(J::specs[id].id);
        b.addItemList(choices,1);
        b.onChange=[this,&b,id] { change(id,b.getSelectedItemIndex()); };
    };
    combo(progression,J::Progression,{});
    combo(voicing,J::Voicing,{"Open","Barre","Power (5ths)","E-shape","A-shape","Triad 2-4","Triad 3-5"});
    voicing.setTooltip("Voicing: Open uses low movable shapes when needed.");
    addAndMakeVisible(targets);
    targets.onClick=[this]{ change(J::Targets,!jam.settings[J::Targets]); };
    cards.select=[this](int i){ change(J::Targets,1); focusCard(i); };
    addAndMakeVisible(swap);
    swap.setClickingTogglesState(true);
    swap.onClick=[this]{ swap.setButtonText(swap.getToggleState()?"Swap current":"Insert after"); focusCard(cards.current); };
    addAndMakeVisible(resetChart);
    resetChart.onClick=[this]{ beforeEdit(); for (auto& b:jam.chart) b=0; refresh(); };
    for (int i=0;i<4;++i)
    {
        addAndMakeVisible(options[i]);
        options[i].setName("Next chord "+juce::String(i+1));
        options[i].onClick=[this,i]{ editChart(i); };
    }
    combo(meter,J::Meter,{"4/4","3/4","6/8","12/8"});
    combo(key,J::Key,juce::StringArray(Map::names,12));
    combo(scale,J::Scale,{"Minor Pentatonic","Major Pentatonic","Major","Natural Minor","Dorian","Mixolydian","Blues"});
    combo(tuning,J::Tuning,{"Standard","Drop D","Eb","DADGAD"});
    combo(genre,J::Style,{"Classic Rock","Blues Shuffle","Funk","Metal Double-Kick","Lo-Fi / Chill","Acoustic"});
    combo(position,J::Position,{"Full Neck","Pos 1","Pos 2","Pos 3","Pos 4","Pos 5"});
    auto dial=[this](PrecisionSlider& s,J::Setting id)
    {
        addAndMakeVisible(s);
        const auto& spec=J::specs[id];
        s.setName(spec.id);
        s.setRange(spec.min,spec.max,1);
        s.initial=spec.initial;
        s.setSliderStyle(id==J::Bpm ? juce::Slider::IncDecButtons : juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(id==J::Bpm ? juce::Slider::TextBoxLeft : juce::Slider::TextBoxRight,
                          false,40,23);
        s.setColour(juce::Slider::trackColourId,id==J::Volume ? gold : mint);
        s.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        s.onDragStart=[this] { beforeEdit(); dragging=true; };
        s.onDragEnd=[this] { dragging=false; };
        s.onValueChange=[this,&s,id]
        {
            if (!dragging) beforeEdit();
            jam.settings[id]=int(s.getValue());
        };
    };
    dial(bpm,J::Bpm);
    dial(energy,J::Energy);
    dial(fills,J::Complexity);
    dial(volume,J::Volume);
    dial(room,J::Room);
    fills.setTooltip("Ghost notes from 32. Fills every eight bars from 55, every four from 80.");
    for (auto* b:{&tap,&play,&count,&expand,&labels,&add,&snap})
    {
        addAndMakeVisible(b);
        b->setName(b->getButtonText());
    }
    play.setColour(juce::TextButton::buttonOnColourId,mint);
    play.getProperties().set("midiTarget","jam");
    tap.getProperties().set("midiTarget","tap");
    snap.getProperties().set("midiTarget","bar");
    play.onClick=[this] { jam.playing=!jam.playing.load(); tick(); };
    tap.onClick=[this]
    {
        const auto now=juce::Time::getMillisecondCounterHiRes();
        const double interval=now-lastTap;
        if (lastTap>0 && interval>=200 && interval<=2000)
        {
            average=average==0 ? interval : (average+interval)*0.5;
            change(J::Bpm,juce::roundToInt(60000.0/average));
        }
        else average=0;
        lastTap=now;
    };
    count.onClick=[this] { change(J::CountIn,!jam.settings[J::CountIn]); };
    labels.onClick=[this] { change(J::Intervals,!jam.settings[J::Intervals]); };
    expand.onClick=[this]
    {
        expanded=!expanded;
        expand.setButtonText(expanded ? "Pattern -" : "Pattern +");
        lit(expand,expanded);
        resized();
        repaint();
    };
    for (size_t i=0;i<pads.size();++i)
    {
        auto& b=pads[i];
        addChildComponent(b);
        b.setName("Step "+juce::String(int(i)));
        b.setColour(juce::TextButton::buttonOnColourId,lanes[i/16]);
        b.setButtonText(juce::String());
        b.onClick=[this,i] { beforeEdit(); jam.pattern.fetch_xor(uint64_t(1)<<i); refresh(); };
    }
    add.onClick=[this]{ insert(); };
    addAndMakeVisible(syncMode);
    syncMode.addItemList({"Looper First","Drums First"},1);
    syncMode.onChange=[this]{ beforeEdit(); loop.syncMode=Loop::SyncMode(syncMode.getSelectedItemIndex()); };
    snap.onClick=[this]{ beforeEdit(); loop.quantize=!loop.quantize; tick(); };
    snap.setTooltip("Arm recording and overdub on the next bar in Drums First.");
    for (size_t i=0;i<4;++i)
    {
        auto& t=tracks[i];
        auto action=[this,i](juce::TextButton& b,Loop::Action a)
        {
            addAndMakeVisible(b);
            b.setName("Jam "+juce::String(int(i+1))+" "+b.getButtonText());
            b.onClick=[this,i,a] { loop.send(i,a); };
        };
        auto target="track/"+juce::String(int(i))+"/";
        t.mute.getProperties().set("midiTarget",target+"mute");
        t.rec.getProperties().set("midiTarget",target+"rec");
        t.play.getProperties().set("midiTarget",target+"play");
        t.dub.getProperties().set("midiTarget",target+"dub");
        t.clear.getProperties().set("midiTarget",target+"clear");
        action(t.rec,Loop::Action::Record);
        action(t.play,Loop::Action::PlayPause);
        action(t.dub,Loop::Action::Overdub);
        action(t.clear,Loop::Action::Clear);
        t.clear.setTooltip("Clear this track");
        t.rec.setColour(juce::TextButton::buttonOnColourId,alert);
        t.play.setColour(juce::TextButton::buttonOnColourId,mint);
        addAndMakeVisible(t.mute);
        t.mute.setTooltip("Mute");
        t.mute.onClick=[this,i] { beforeEdit(); auto& m=loop.channels[i].mute; m=!m.load(); tick(); };
    }
    refresh();
    // The editor only calls tick() while Jam is visible.
    startTimerHz(20);
}

void JamPanel::change(J::Setting id,int v)
{
    if (v==jam.settings[id] || v<J::specs[id].min || v>J::specs[id].max) return;
    beforeEdit();
    if (id==J::Progression) { for (auto& b:jam.chart) b=0; cards.current=0; }
    if (id==J::Style) jam.selectStyle(v);
    else if (id==J::Meter) jam.selectMeter(v);
    else jam.settings[id]=v;
    refresh();
}

void JamPanel::refresh()
{
    auto& s=jam.settings;
    const auto menu=[&](juce::ComboBox& b,J::Setting id){ b.setSelectedItemIndex(s[id],juce::dontSendNotification); };
    menu(meter,J::Meter); menu(key,J::Key); menu(scale,J::Scale); menu(tuning,J::Tuning);
    menu(genre,J::Style); menu(position,J::Position);
    auto value=[&](juce::Slider& d,J::Setting id){ d.setValue(s[id],juce::dontSendNotification); };
    value(bpm,J::Bpm); value(energy,J::Energy); value(fills,J::Complexity);
    value(volume,J::Volume); value(room,J::Room);
    lit(count,s[J::CountIn]!=0);
    lit(labels,s[J::Intervals]!=0);
    labels.setButtonText(s[J::Intervals] ? "Intervals" : "Note names");
    neck.key=s[J::Key]; neck.scale=s[J::Scale]; neck.tuning=s[J::Tuning];
    neck.position=s[J::Position]; neck.intervals=s[J::Intervals]!=0;
    neck.repaint();
    const bool show=s[J::ChordView]!=0;
    lit(scales,!show);
    lit(chords,show);
    neck.setVisible(!show);
    cards.setVisible(show);
    progression.setVisible(show);
    voicing.setVisible(show);
    targets.setVisible(!show);
    lit(targets,s[J::Targets]!=0);
    swap.setVisible(show);
    resetChart.setVisible(show);
    resetChart.setEnabled(jam.chart[0]!=0);
    for (auto& b:options) b.setVisible(show);
    position.setEnabled(!show);
    labels.setEnabled(!show);
    cards.key=neck.key;
    cards.tuning=neck.tuning;
    cards.song=s[J::Progression];
    cards.voice=s[J::Voicing];
    const bool minorScale=Map::contains(neck.scale,3);
    if (!progression.getNumItems() || cards.minorKey!=minorScale)
    {
        cards.minorKey=minorScale;
        progression.clear(juce::dontSendNotification);
        for (int i=0;i<int(std::size(jamchords::songs));++i)
        {
            juce::StringArray names;
            auto& song=jamchords::songs[i];
            for (int j=0;j<song.length;++j)
            {
                auto b=song.bars[j];
                if (j && b.first==song.bars[j-1].first && !b.second && !b.alternate) continue;
                juce::String name=jamchords::resolve(b.first,0,minorScale).roman.c_str();
                if (b.second || b.alternate)
                    name+=juce::String(b.second?" + ":" / ")+jamchords::resolve(b.second?b.second:b.alternate,0,minorScale).roman.c_str();
                names.add(name);
            }
            progression.addItem(names.joinIntoString(" - ")+"   "+jamchords::songs[i].style,i+1);
        }
    }
    menu(progression,J::Progression);
    menu(voicing,J::Voicing);
    auto previous=cards.chart;
    cards.chart=jamchords::songs[cards.song];
    if (jam.chart[0])
    {
        cards.chart.length=0;
        for (auto& b:jam.chart)
            if (int x=b.load()) cards.chart.bars[cards.chart.length++]=jamchords::Bar::unpack(x);
    }
    if (previous.style!=cards.chart.style || previous.length!=cards.chart.length) lastLive=-1;
    cards.entries.clear();
    for (int i=0;i<cards.chart.length;++i)
    {
        auto b=cards.chart.bars[i];
        for (auto id:{b.first,b.second,b.alternate})
            if (id) cards.entries.push_back({i,id,jamchords::shape(jamchords::resolve(id,cards.key,minorScale),cards.voice,cards.tuning),{}});
    }
    focusCard(std::clamp(cards.current,0,int(cards.entries.size())-1));
    cards.repaint();
    const auto mask=jam.pattern.load();
    for (size_t i=0;i<64;++i)
    {
        const bool on=(mask & (uint64_t(1)<<i))!=0;
        lit(pads[i],on);
        pads[i].setButtonText(on ? juce::String::charToString(0x25cf) : juce::String());
    }
    tick();
    repaint();
}

void JamPanel::mirrorState()
{
    using S=Loop::State;
    bool found=false;
    for (auto& slot:graph.getSlots()) found|=slot.type==rigx::BuiltInType::looper;
    if (active!=loop.isActive() || installed!=found)
    {
        active=loop.isActive();
        installed=found;
        resized();
    }
    if (!active) return;
    syncMode.setSelectedItemIndex(int(loop.syncMode.load()),juce::dontSendNotification);
    lit(snap,loop.quantize);
    for (size_t i=0;i<4;++i)
    {
        auto& t=tracks[i];
        auto& c=loop.channels[i];
        auto st=c.state.load();
        const bool rec=st==S::Recording, dub=st==S::Overdubbing, playing=st==S::Playing || dub;
        lit(t.rec,rec); lit(t.play,playing); lit(t.dub,dub); lit(t.mute,c.mute);
        t.rec.setEnabled(rec || st==S::Empty);
        t.rec.setButtonText(rec ? "End" : "Rec");
        t.play.setEnabled(st!=S::Empty);
        t.play.setButtonText(playing ? "Pause" : "Play");
        t.dub.setEnabled(!rec && st!=S::Empty);
        t.clear.setEnabled(st!=S::Empty || c.armed);
    }
}

void JamPanel::tick()
{
    mirrorState();
    lit(play,jam.playing);
    play.setButtonText(!jam.playing ? "Play" : jam.counting ? "Count..." : "Stop");
    const bool follows=loop.isPlaying() && loop.syncMode==Loop::SyncMode::LooperFirst;
    updateBar();
    bpm.setEnabled(!follows);

    tap.setEnabled(!follows);
    if (!bpm.isMouseButtonDown() && !bpm.hasKeyboardFocus(true))
        bpm.setValue(follows ? loop.getEstimatedBpm() : double(jam.settings[J::Bpm]),juce::dontSendNotification);
    if (lastStep!=jam.step)
    {
        lastStep=jam.step;
        repaint(drums);
        if (expanded) repaint(pattern);
    }
    if (active) repaint(mirror);
}

void JamPanel::resized()
{
    auto area=getLocalBounds().reduced(12,6);
    header=area.removeFromTop(62);
    area.removeFromTop(6);
    drums=area.removeFromTop(68);
    pattern=area.removeFromTop(expanded ? 98 : 0);
    area.removeFromTop(6);
    mirror=area.removeFromBottom(active ? 86 : 54);
    area.removeFromBottom(6);
    book=area;
    auto row=header.reduced(12,0).withTrimmedTop(23).withHeight(29);
    auto place=[&](juce::Component& c,int width)
    {
        c.setBounds(row.removeFromLeft(width).reduced(3,0));
    };
    place(play,82); place(bpm,108); place(tap,60); place(meter,84); place(count,100);
    row.removeFromLeft(juce::jmax(10,row.getWidth()-595));
    place(key,78); place(scale,row.getWidth()-136); place(tuning,136);
    row=drums.reduced(12,0).withTrimmedTop(25).withHeight(29);
    place(genre,184);
    const int width=(row.getWidth()-116)/4;
    for (auto* d:{&energy,&fills,&volume,&room}) place(*d,width);
    place(expand,116);
    auto grid=pattern.withTrimmedLeft(94).withTrimmedRight(14).withTrimmedBottom(8);
    for (int i=0;i<64;++i)
    {
        auto& pad=pads[size_t(i)];
        pad.setVisible(expanded);
        if (expanded)
        {
            const int x=i%16,y=i/16;
            const int a=grid.getWidth()*x/16,b=grid.getWidth()*(x+1)/16;
            pad.setBounds(grid.getX()+a+2,grid.getY()+y*22,b-a-(x%4==3 ? 8 : 4),19);
        }
    }
    auto title=book.reduced(12,4).removeFromTop(25);
    position.setBounds(title.removeFromRight(126));
    title.removeFromRight(6);
    labels.setBounds(title.removeFromRight(112));
    title.removeFromRight(8);
    chords.setBounds(title.removeFromRight(80));
    scales.setBounds(title.removeFromRight(78));
    targets.setBounds(title.removeFromRight(98));
    auto inside=book.reduced(10,4).withTrimmedTop(31);
    // Limit string spacing independently of the space available for chord cards.
    const int spacing=juce::jlimit(32,54,inside.getWidth()/36);
    neck.setBounds(inside.withSizeKeepingCentre(inside.getWidth(),
                                               std::min(inside.getHeight(),6*spacing+20)));
    auto menus=inside.removeFromTop(25);
    resetChart.setBounds(menus.removeFromRight(65));
    for (int i=3;i>=0;--i) options[i].setBounds(menus.removeFromRight(62).reduced(1,0));
    swap.setBounds(menus.removeFromRight(112));
    progression.setBounds(menus.removeFromLeft(std::min(310,menus.getWidth()-200)));
    menus.removeFromLeft(75);
    voicing.setBounds(menus.removeFromLeft(125));
    cards.setBounds(inside.withTrimmedTop(4));
    auto m=mirror.reduced(12,7);
    add.setVisible(!active);
    add.setButtonText(installed ? "Enable" : "Quick insert");
    add.setBounds(m.removeFromRight(active ? 0 : 130).withSizeKeepingCentre(130,28));
    syncMode.setVisible(active);
    snap.setVisible(active);
    clock=m.removeFromRight(160);
    auto box=clock;
    syncMode.setBounds(box.removeFromBottom(25));
    snap.setBounds(box.removeFromBottom(24).removeFromRight(85));
    const int trackWidth=m.getWidth()/4;
    for (auto& t:tracks)
    {
        t.box=m.removeFromLeft(trackWidth).reduced(3,0);
        auto line=t.box.removeFromBottom(26);
        const int small=(line.getWidth()-10)/5;
        for (auto* b:{&t.rec,&t.play,&t.dub,&t.mute,&t.clear})
        {
            b->setVisible(active);
            const int w=b==&t.play ? small+15 : b==&t.mute ? small-5 : small;
            b->setBounds(line.removeFromLeft(w).reduced(1,0));
        }
    }
}

void JamPanel::paint(juce::Graphics& g)
{
    g.fillAll(base);
    for (auto area:{header,drums.withHeight(drums.getHeight()+pattern.getHeight()),book,mirror})
    {
        g.setColour(panel);
        g.fillRoundedRectangle(area.toFloat(),7);
        g.setColour(rule);
        g.drawRoundedRectangle(area.toFloat().reduced(0.5f),7,1);
    }
    auto over=[&](juce::Component& c,const char* title)
    {
        label(g,c.getBounds().translated(2,-19).withHeight(16),title);
    };
    over(play,"TRANSPORT"); over(bpm,"BPM"); over(meter,"METER"); over(key,"KEY");
    over(scale,"SCALE"); over(tuning,"TUNING"); over(genre,"GROOVE"); over(energy,"ENERGY");
    over(fills,"COMPLEXITY / FILLS"); over(volume,"DRUM VOLUME"); over(room,"ROOM SEND");
    auto rail=expand.getBounds().translated(0,-13).withHeight(5);
    for (int i=0;i<16;++i)
    {
        g.setColour(lastStep==i ? mint : i%4==0 ? faint : rule);
        g.fillRect(rail.getX()+i*7,rail.getY(),5,5);
    }
    if (expanded)
    {
        const char* names[] {"KICK","SNARE","HAT","PERC"};
        for (int i=0;i<4;++i)
            label(g,{pattern.getX()+17,pattern.getY()+i*22,70,19},names[i],lanes[i]);
        if (lastStep>=0)
        {
            g.setColour(text);
            g.fillRect(pads[size_t(lastStep)].getBounds().translated(0,-4).withHeight(2));
        }
    }
    auto title=book.reduced(16,4).removeFromTop(25);
    label(g,title.removeFromLeft(150),"FRETBOARD",text);
    if (cards.isVisible())
    {
        label(g,voicing.getBounds().translated(-65,0).withWidth(64),"VOICING");

    }
    else if (title.getX()+330<targets.getX())
    for (auto name:{"ROOT","CHORD TONE","SCALE TONE"})
    {
        auto cell=title.removeFromLeft(110);
        auto col=name[0]=='R' ? gold : name[0]=='C' ? text : faint;
        g.setColour(col);
        g.fillEllipse(cell.removeFromLeft(10).withSizeKeepingCentre(9,9).toFloat());
        label(g,cell.withTrimmedLeft(6),name);
    }
    if (!active)
    {
        label(g,mirror.withTrimmedLeft(17),"PRE-AMP LOOPER",mint);
        g.setFont(ui::font(14));
        g.setColour(text);
        g.drawText(installed ? "Pre-Amp Looper is bypassed" : "Add Pre-Amp Looper to a PRE slot",
                   mirror.withTrimmedLeft(168),juce::Justification::centredLeft);
        return;
    }
    for (size_t i=0;i<4;++i)
    {
        auto& c=loop.channels[i];
        auto r=tracks[i].box.reduced(4,3);
        const auto state=c.state.load();
        const auto colour=c.armed ? gold : state==Loop::State::Recording ? alert : mint;
        label(g,r.removeFromTop(20),"TRK 0"+juce::String(int(i+1)),colour);
        const char* states[]{"EMPTY","REC","PLAY","PAUSE","DUB"};
        g.setColour(c.mute ? muted : colour);
        g.drawText(c.armed ? "ARMED" : states[int(state)],tracks[i].box.reduced(4,3).withHeight(20),juce::Justification::centredRight);
        auto progress=r.withSizeKeepingCentre(r.getWidth(),5).toFloat();
        g.setColour(rule);
        g.fillRoundedRectangle(progress,2);
        g.setColour(colour);
        g.fillRoundedRectangle(progress.withWidth(progress.getWidth()*c.progress.load()),2);
    }
    label(g,clock.withHeight(19),"LOOPER CLOCK",gold);
    const auto tempo=loop.getEstimatedBpm();
    label(g,clock.withY(snap.getY()).withHeight(24),(tempo>0 ? juce::String(tempo,1) : "--")+" BPM",text);
}


void JamPanel::Cards::paint(juce::Graphics& g)
{
    const int n=int(entries.size());
    if (!n) return;
    // Pick the grid that gives each diagram the most room at its natural proportions.
    int rows=1;
    auto fit=[&](int r)
    {
        return std::min((getWidth()/((n+r-1)/r)-4)/166.f,(getHeight()/r-4)/194.f);
    };
    for (int r=2;r<=4;++r)
            if (fit(r)>fit(rows)) rows=r;
    const int columns=(n+rows-1)/rows;
    const float zoom=std::max(0.1f,fit(rows));
    for (int i=0;i<n;++i)
    {
        auto& entry=entries[i];
        auto c=jamchords::resolve(entry.id,key,minorKey);
        auto shape=entry.diagram;
        const int col=i%columns,row=i/columns;
        auto card=Rect::leftTopRightBottom(col*getWidth()/columns,row*getHeight()/rows,
            (col+1)*getWidth()/columns,(row+1)*getHeight()/rows).reduced(2);
        entry.bounds=card;
        g.setColour(base);
        g.fillRoundedRectangle(card.toFloat(),6);
        g.setColour(i==current?gold:rule);
        g.drawRoundedRectangle(card.toFloat().reduced(1),6,i==current?2.f:1.f);
        // Scale the vector artwork together, keeping borders and gutters constant.
        juce::Graphics::ScopedSaveState saved(g);
        g.reduceClipRegion(card);
        const int width=std::min(166,juce::roundToInt(card.getWidth()/zoom));
        const int height=std::min(194,juce::roundToInt(card.getHeight()/zoom));
        g.addTransform(juce::AffineTransform::scale(zoom).translated(
            card.getCentreX()-width*zoom*0.5f,card.getCentreY()-height*zoom*0.5f));
        card=Rect(width,height);
        auto centred=[&](Rect r,juce::String s,int size,juce::Colour colour)
        {
            g.setColour(colour);
            g.setFont(ui::font(float(size),true));
            g.drawText(s,r,juce::Justification::centred);
        };

        const auto symbol=juce::String(Map::names[c.root])+(voice==2?"5":jamchords::suffix[c.quality])
            +(voice!=2 && c.bass>=0?juce::String("/")+Map::names[c.bass]:juce::String());
        const int dx=std::min(25,(card.getWidth()-12)/6);
        const int dy=std::min(32,(card.getHeight()-48)/4);
        if (dy<1) continue;
        int first=std::max(1,*std::max_element(shape.fret.begin(),shape.fret.end())-3);
        const int x=card.getCentreX()-5*dx/2+4,y=card.getCentreY()-2*dy+19;
        auto heading=Rect(card.getX(),y-42,card.getWidth(),23);
        auto b=chart.bars[entry.bar];
        bool latter=i && entries[i-1].bar==entry.bar;
        auto tag=b.alternate?(latter?"B":"A"):b.second?(latter?".2":".1"):"";
        centred(heading.removeFromLeft(card.getWidth()/2),juce::String(entry.bar+1)+tag+" "+c.roman.c_str(),12,muted);
        centred(heading,symbol,16,text);
        g.setColour(faint);
        for (int j=0;j<=4;++j)
            g.fillRect(x,y+j*dy,5*dx+1,j==0 && first==1?3:1);
        centred({0,y,x-std::min(10,dx/2),dy},juce::String(first),10,muted);
        for (int j=0;j<6;++j)
        {
            const int xx=x+j*dx,f=shape.fret[j];
            g.setColour(faint);
            g.fillRect(xx,y,1,4*dy);
            const bool root=f>=0 && Map::pitch(tuning,5-j,f)==c.root;
            if (f<=0)
                centred({xx-dx/2,y-18,dx,16},f?"X":"O",11,root?gold:muted);
            else
            {
                const int d=std::min({20,dx-1,dy-1});
                Rect dot(xx-d/2,y+(f-first)*dy+(dy-d)/2,d,d);
                g.setColour(root?gold:text);
                g.fillEllipse(dot.toFloat());
                centred(dot,juce::String(shape.finger[j]),std::min(14,d),base);
            }
        }
    }
}

void JamPanel::updateBar()
{
    const bool useLoop=loop.isPlaying() && (!jam.playing || loop.syncMode==Loop::SyncMode::LooperFirst);
    int current=-1;
    double fraction=0;
    if (useLoop)
    {
        lastPhase=-1;
        double bars=loop.getPlayheadNormalized()*loop.bars.load();
        current=int(bars);
        fraction=bars-current;
    }
    else if (jam.playing && !jam.counting)
    {
        const double phase=jam.barPhase.load();
        if (lastPhase<0) barIndex=0;
        else if (lastPhase-phase>0.5) ++barIndex;
        lastPhase=phase;
        fraction=phase;
        current=barIndex;
    }
    else lastPhase=-1;

    if (current<0 || cards.entries.empty()) { lastLive=-1; return; }
    int i=jamchords::activeCard(cards.chart,current,fraction);
    if (lastLive!=i) { lastLive=i; focusCard(i); }
}

void JamPanel::focusCard(int index)
{
    if (cards.entries.empty()) return;
    cards.current=index;
    auto c=jamchords::resolve(cards.entries[index].id,cards.key,cards.minorKey);
    neck.root=c.root;
    neck.mask=jam.settings[J::Targets]?(cards.voice==2?129:jamchords::tones(c.quality)):0;
    choices=jamchords::suggestions(c.root,cards.key,cards.minorKey);
    for (int i=0;i<4;++i)
    {
        auto next=jamchords::resolve(choices[i],cards.key,cards.minorKey);
        options[i].setButtonText(juce::String(Map::names[next.root])+jamchords::suffix[next.quality]);
        options[i].setEnabled(swap.getToggleState() || cards.chart.length<jamchords::capacity);
    }
    cards.repaint();
    neck.repaint();
}

void JamPanel::editChart(int option)
{
    auto chart=cards.chart;
    int index=cards.current;
    int bar=cards.entries[index].bar;
    auto& b=chart.bars[bar];
    if (swap.getToggleState())
    {
        bool latter=index && cards.entries[index-1].bar==bar;
        (latter?(b.second?b.second:b.alternate):b.first)=choices[option];
    }
    else
    {
        if (chart.length>=jamchords::capacity) return;
        for (int i=chart.length++;i>bar+1;--i) chart.bars[i]=chart.bars[i-1];
        chart.bars[bar+1]=choices[option];
        while (index<int(cards.entries.size()) && cards.entries[index].bar==bar) ++index;
    }
    beforeEdit();
    for (int i=0;i<chart.length;++i) jam.chart[i]=chart.bars[i].pack();
    cards.current=index;
    refresh();
}
