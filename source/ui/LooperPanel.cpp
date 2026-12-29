#include "LooperPanel.h"
#include "FaceplateArt.h"
using namespace palette;
using Action = rigx::PreAmpLooper::Action;
using State = rigx::PreAmpLooper::State;

void LooperPanel::level(PrecisionSlider& s, std::atomic<float>& v, juce::String name)
{
    addAndMakeVisible(s);
    s.setName(name);
    s.setTitle(name);
    s.getProperties().set("midiTarget","loop/"+name);
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    s.setRange(0,2);
    s.initial=1;
    s.directEdit=[this,&s,&v](double x) {
        remember();
        s.setValue(x,juce::dontSendNotification);
        v=float(s.getValue());
    };
    s.setColour(juce::Slider::rotarySliderFillColourId,mint);
    s.onDragStart = [this] { remember(); };
    s.onValueChange = [this,&s,&v]
    {
        if (!s.isMouseButtonDown()) remember();
        v = float(s.getValue());
    };
}

void LooperPanel::toggle(juce::TextButton& b, std::atomic<bool>& v)
{
    addAndMakeVisible(b);
    b.setColour(juce::TextButton::buttonOnColourId,gold);
    b.onClick = [this,&v] { remember(); v = !v.load(); sync(); };
}

LooperPanel::LooperPanel(Engine& engine, std::function<void()> edit)
    : loop(engine), remember(std::move(edit))
{
    for (size_t i=0; i<4; ++i)
    {
        auto& s = strips[i];
        auto& c = loop.channels[i];
        const auto prefix = "Track " + juce::String(int(i+1)) + " ";
        level(s.level,c.level,prefix + "Level");
        toggle(s.mute,c.mute);
        toggle(s.solo,c.solo);
        s.mute.setName(prefix+"Mute");
        auto target="track/"+juce::String(int(i))+"/";
        s.mute.getProperties().set("midiTarget",target+"mute");
        s.record.getProperties().set("midiTarget",target+"rec");
        s.play.getProperties().set("midiTarget",target+"play");
        s.dub.getProperties().set("midiTarget",target+"dub");
        s.clear.getProperties().set("midiTarget",target+"clear");
        s.solo.setName(prefix+"Solo");
        auto command = [&](juce::TextButton& b, Action a, juce::String name)
        {
            addAndMakeVisible(b);
            b.setName(prefix + name);
            b.setTooltip(name);
            b.setColour(juce::TextButton::buttonOnColourId,a==Action::PlayPause ? mint : alert);
            b.onClick = [this,i,a] { loop.send(i,a); };
        };
        command(s.record,Action::Record,"Record");
        command(s.play,Action::PlayPause,"Play / Pause");
        command(s.dub,Action::Overdub,"Overdub");
        command(s.undo,Action::Undo,"Undo last overdub");
        command(s.redo,Action::Redo,"Redo last overdub");
        command(s.clear,Action::Clear,"Clear");
    }
    level(dry,loop.dry,"Dry Monitor");
    level(mix,loop.mix,"Loop Mix");
    toggle(quantize,loop.quantize);
    quantize.setName("Input Quantize");
    quantize.setTooltip("Snap record and overdub to a bar when Jam is running in Drums First.");
    addAndMakeVisible(clearAll);
    clearAll.getProperties().set("midiTarget","clearAll");
    quantize.getProperties().set("midiTarget","bar");
    clearAll.onClick = [this] { loop.send(0,Action::ClearAll); };
    addAndMakeVisible(bars);
    bars.setName("Bars");
    bars.addItemList({"1 bar","2 bars","4 bars","8 bars"},1);
    bars.onChange = [this] { remember(); loop.bars = 1 << bars.getSelectedItemIndex(); };
    addAndMakeVisible(mode);
    mode.setName("SyncMode");
    mode.addItemList({"Looper First","Drums First"},1);
    mode.setTooltip("Choose the clock source for Jam.");
    mode.onChange = [this] { remember(); loop.syncMode = Engine::SyncMode(mode.getSelectedItemIndex()); };
    sync();
}

void LooperPanel::sync()
{
    const auto set = [](auto& b, bool on) { b.setToggleState(on,juce::dontSendNotification); };
    for (size_t i=0; i<4; ++i)
    {
        auto& s = strips[i];
        auto& c = loop.channels[i];
        const auto st = c.state.load();
        const bool rec = st == State::Recording, dub = st == State::Overdubbing;
        s.record.setButtonText(rec ? "End" : "Rec");
        s.record.setEnabled(rec || st == State::Empty);
        s.play.setButtonText(st==State::Playing || dub ? "Pause" : "Play");
        s.play.setEnabled(st != State::Empty);
        s.dub.setEnabled(st != State::Empty && !rec);
        set(s.record,rec);
        set(s.play,st==State::Playing || dub);
        set(s.dub,dub);
        set(s.mute,c.mute);
        set(s.solo,c.solo);
        s.undo.setEnabled(c.canUndo);
        s.redo.setEnabled(c.canRedo);
        s.clear.setEnabled(st != State::Empty);
        s.level.setValue(c.level.load(),juce::dontSendNotification);
    }
    dry.setValue(loop.dry.load(),juce::dontSendNotification);
    mix.setValue(loop.mix.load(),juce::dontSendNotification);
    set(quantize,loop.quantize);
    bars.setSelectedItemIndex(int(std::log2(loop.bars.load())),juce::dontSendNotification);
    mode.setSelectedItemIndex(int(loop.syncMode.load()),juce::dontSendNotification);
    repaint();
}

void LooperPanel::resized()
{
    auto box = getLocalBounds().reduced(5,4);
    if(getWidth()>=878) box.removeFromLeft(164);
    const int w = (box.getWidth()-8)/5;
    for (auto& cell : cells) cell = box.removeFromLeft(w).reduced(2,0);
    cells.back().setRight(getWidth()-7);
    auto row = [](juce::Rectangle<int> r, std::initializer_list<juce::Component*> buttons)
    {
        const int width = r.getWidth()/int(buttons.size());
        for (auto* b : buttons) b->setBounds(r.removeFromLeft(width).reduced(1,2));
    };
    for (size_t i=0; i<4; ++i)
    {
        auto& s = strips[i];
        auto r = cells[i].reduced(6,6);
        row(r.removeFromBottom(29),{&s.undo,&s.redo,&s.clear});
        row(r.removeFromBottom(29),{&s.mute,&s.solo});
        row(r.removeFromBottom(31),{&s.record,&s.play,&s.dub});
        r.removeFromTop(38);
        r.removeFromBottom(15);
        const int d = std::min(86,r.getHeight());
        s.level.setBounds(r.withSizeKeepingCentre(d,d));
    }
    auto m = cells.back().reduced(7,6);
    row(m.removeFromBottom(29),{&quantize,&clearAll});
    mode.setBounds(m.removeFromBottom(30).reduced(1,2));
    bars.setBounds(m.removeFromBottom(30).reduced(1,2));
    m.removeFromTop(41);
    m.removeFromBottom(17);
    row(m,{&dry,&mix});
}

void LooperPanel::paint(juce::Graphics& g)
{
    const auto& finish=*ui::finishFor(rigx::BuiltInType::looper);
    if(getWidth()>=878)
        ui::nameplate(g,finish,{7,4,156,getHeight()-8});
    for (size_t i=0; i<cells.size(); ++i)
    {
        auto r = cells[i];
        const bool master = i==4;
        const auto tint = master ? gold : mint;
        g.setGradientFill(juce::ColourGradient(control.interpolatedWith(tint,0.09f),0,0,base,0,float(getHeight()),false));
        g.fillRoundedRectangle(r.toFloat(),7);
        g.setColour(tint.withAlpha(0.3f));
        g.drawRoundedRectangle(r.toFloat().reduced(0.5f),7,1);
        r.reduce(7,6);
        auto display = r.removeFromTop(35);
        g.setColour(base);
        g.fillRoundedRectangle(display.toFloat(),4);
        display.reduce(6,2);
        g.setColour(tint);
        g.setFont(ui::caps(10));
        const auto db = [](float v) { return juce::Decibels::toString(juce::Decibels::gainToDecibels(v),1); };
        if (master)
        {
            if(getWidth()<878) {
                g.setFont(ui::caps(9));
                g.setColour(mint);
                g.drawFittedText("RELAY   /   PRE-AMP LOOPER",display.removeFromTop(13),juce::Justification::centred,1);
                g.setColour(tint);
            }
            g.setFont(ui::font(17,true));
            const auto tempo = loop.getEstimatedBpm();
            g.drawText((tempo>0 ? juce::String(tempo,1) : juce::String("--"))+" BPM",display,juce::Justification::centred);
            g.setFont(ui::caps(9));
            g.setColour(text);
            for (auto* s : {&dry,&mix})
            {
                const auto label = s==&dry ? "DRY" : "MIX";
                g.drawText(label,s->getBounds().withHeight(12).withY(s->getY()-7),juce::Justification::centred);
                g.drawText(db(float(s->getValue())),s->getBounds().withHeight(15).withY(s->getBottom()),juce::Justification::centred);
            }
            continue;
        }
        auto& c = loop.channels[i];
        auto line = display.removeFromTop(21);
        g.drawText("TRK 0"+juce::String(int(i+1)),line,juce::Justification::centredLeft);
        const auto st = c.state.load();
        const char* labels[] = {"EMPTY","REC","PLAY","PAUSE","DUB"};
        const auto ink = st==State::Recording || st==State::Overdubbing ? alert : st==State::Empty ? muted : mint;
        g.setColour(ink);
        g.drawText(c.armed ? "ARMED" : labels[int(st)],line,juce::Justification::centredRight);
        auto rail = display.withHeight(4).toFloat();
        g.setColour(rule);
        g.fillRoundedRectangle(rail,2);
        g.setColour(ink);
        g.fillRoundedRectangle(rail.withWidth(rail.getWidth()*c.progress.load()),2);
        g.setColour(text);
        g.drawText(db(c.level),r.withHeight(16).withY(strips[i].record.getY()-18),juce::Justification::centred);
    }
}
