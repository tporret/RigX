#include "BlockFaceplateView.h"
#include "CalibrationPanel.h"
#include "LooperPanel.h"
#include "FaceplateArt.h"
#include "CustomLookAndFeel.h"

using namespace palette;

namespace
{
constexpr int headerHeight = 44, captionHeight = 20,
              groupPad = 8;

struct Place { juce::String section, label; };

// Presentation only: sorts a block's bindings into titled sections and drops repeated prefixes.
Place place(rigx::BuiltInType type, const juce::String& label)
{
    using T = rigx::BuiltInType;
    const auto head = label.upToFirstOccurrenceOf(" ", false, false);
    const auto rest = label.fromFirstOccurrenceOf(" ", false, false);
    const auto any = [&](std::initializer_list<const char*> names)
    {
        return std::any_of(names.begin(), names.end(), [&](const char* name) { return label == name; });
    };
    switch (type)
    {
        case T::mixer:
            return { "Path " + head, rest == "Phase invert" ? "Phase" : rest };
        case T::splitter:
            if (rest == "Mono")
                return { "Mono sum", "Path " + head };
            return { "Split", label == "Split mode" ? "Mode" : label };
        case T::contour:
            if (label == "Output") return { "Output", "Level" };
            if (label == "HPF") return { "Low", label };
            if (label == "LPF") return { "High", label };
            return { label.upToLastOccurrenceOf(" ", false, false), label.fromLastOccurrenceOf(" ", false, false) };
        case T::namPedal:
            return {any({"Low","High"})?"Tone":label=="Drive"?"Input":"Output",label};
        case T::irReverb:
            return {any({"Low cut","High cut"})?"Filter":any({"Mix","Level"})?"Output":"Space",label};
        case T::dualIR:
            if (head == "Pre" || head == "Post")
                return { head + " filter", rest };
            return { label == "Baked cab" ? "Capture" : "IR blend", label };
        case T::gate:
            return { any({ "Input tap", "Stereo link", "RMS" }) ? "Detector" : "Envelope", label };
        case T::nam:
        case T::aidax:
            if (label == "Gate")
                return { "Gate", "Enable" };
            return { any({ "Low", "High" }) ? "Tone" : "Gain", label };
        case T::bigSqueeze:
            if(head=="Low" || head=="Mid" || head=="High") return {head,rest};
            return {any({"Mix","Output"})?"Master":"Crossover",label};
        case T::squeeze:
            return { any({ "Threshold", "Ratio" }) ? "Compression"
                     : any({ "Attack", "Release" }) ? "Timing" : "Output", label };
        case T::lift:
            return { "Boost", label };
        case T::blueChorus:
            return { any({ "Rate", "Depth" }) ? "Modulation" : "Output", label };
        case T::fracture:
            return {any({"Mode","Size","Density","Position","Scatter"})?"Grains":
                    any({"Pitch","Width","Wobble","Feedback"})?"Motion":
                    any({"Filter","Reverb","Mix"})?"Space":
                    any({"Hold","Reverse","Bloom"})?"Performance":
                    any({"Sync","Tempo","Division"})?"Clock":"Phrase loop",label};
        case T::patina:
            return {any({"Character","Gain","Tone","Blend"})?"Character":
                    any({"Motion","Rate","Depth","Width"})?"Motion":
                    any({"Space","Time","Decay","Send"})?"Space":
                    any({"Texture","Wear","Flutter","Amount"})?"Texture":
                    any({"Tempo","Sync","Tap","Gesture","Capture"})?"Performance":"Master",label};
        case T::silence:
            return {any({"Learn","Mode"})?"Noise profile":label=="Mix"?"Output":"Suppression",label};
        case T::ethereal:
            return {any({"Freeze","Smear","Spectral Shift"})?"Atmosphere":
                    any({"Low Cut","High Cut"})?"Spectrum":"Output",label};
        case T::transpose:
            return {any({"Coarse","Fine"})?"Pitch":label=="Quality"?"Engine":"Blend",label};
        case T::ceiling: return {"Peak control",label};
        case T::flux:
            return {any({"Mode","Cutoff","Resonance"})?"Filter":any({"Drive Type","Drive"})?"Colour":
                    any({"Envelope","Attack","Release"})?"Follower":"Motion",label};
        case T::nebula:
            return {any({"Mix","Grain Size","Density","Window"})?"Cloud":
                    any({"Pitch","Jitter","Direction","Pan Spread"})?"Voices":"Capture",label};
        case T::ambientFdnVerb:
            return { any({"Mix","Pre-Delay","Decay","Freeze"})?"Space":
                     any({"Mod Rate","Mod Depth","Diffusion"})?"Motion":"Colour",label };
        case T::microPitchDelay:
            return { any({"Mix","Pitch A","Pitch B","Semitones"})?"Voices":
                     any({"Delay A","Delay B"})?"Time":"Field",label };
        case T::crystalsReverseDelay:
            return { any({"Mix","Grain Size","Pitch A","Pitch B"})?"Grains":"Texture",label };
        case T::bucketDelay:
            return { any({ "Repeat Rate", "Range" }) ? "Time" : "Repeats", label };
        case T::verdant:
        case T::riot:
        case T::velvet:
        case T::yellowDrive:
            return { label == "Oversampling" ? "Quality" : "Circuit", label };
        case T::chainsaw:
            return { "Circuit", label };
        case T::dimension:
        case T::jetFlange:
        case T::warmPhase:
            return { "Modulation", label };
        default:
            return { {}, label };
    }
}
}

struct BlockFaceplateView::NativeWindow final : juce::DocumentWindow
{
    NativeWindow(BlockFaceplateView& owner, juce::AudioProcessorEditor& editor)
        : DocumentWindow(owner.title, palette::base, closeButton), drawer(owner)
    {
        setUsingNativeTitleBar(true);
        setContentNonOwned(&editor, true);
        setResizable(editor.isResizable(), false);
        centreAroundComponent(drawer.getTopLevelComponent(), getWidth(), getHeight());
        setVisible(true);
    }

    void closeButtonPressed() override { drawer.closeNative(); }
    BlockFaceplateView& drawer;
};

struct BlockFaceplateView::Dial final : juce::Component
{
    Dial(BlockFaceplateView& owner, rigx::Binding binding, const juce::String& shownAs, juce::Colour colour)
        : panel(owner), param(std::move(binding)), caption(shownAs.toUpperCase())
    {
        setName(param.label);
        setEnabled(bool(param.write));
        if (param.type == "toggle")
        {
            addAndMakeVisible(button);
            button.setName(param.label);
            button.setTitle(param.label);
            button.setClickingTogglesState(true);
            button.setColour(juce::TextButton::buttonOnColourId, colour);
            ui::setLook(button, ui::Look::toggle);
            button.onClick = [this] { change(button.getToggleState() ? 1.f : 0.f); };
            cell = 76;
            if(param.id=="learn" && !panel.bound) {
                button.setTooltip("Mute strings, latch Learn, then switch it off to keep the profile.");
                button.setColour(juce::TextButton::buttonOnColourId,gold);
            }
            if(param.id=="freeze" && !panel.bound && panel.graph.getSlots()[panel.index].type==rigx::BuiltInType::ethereal)
            {
                momentary=&panel.graph.effects[panel.index].spatial.momentary;
                button.setTooltip("Latch or release the spectrum");
                addAndMakeVisible(hold);
                hold.setName("Momentary Freeze");
                hold.setTooltip("Freeze while pressed");
                hold.onStateChange=[this]{ momentary->store(hold.isDown()); };
                cell=104;
            }
        }
        else if (param.type == "buttons")
        {
            for (int i = 0; i < param.choices.size(); ++i)
            {
                auto* key = keys.add(new juce::TextButton(param.choices[i]));
                key->setName(param.label + " " + param.choices[i]);
                key->setColour(juce::TextButton::buttonOnColourId, colour);
                key->onClick = [this, i] { change(float(i) / float(keys.size() - 1)); };
                addAndMakeVisible(key);
            }
            cell = std::max(80, 36 * keys.size() + 8);
        }
        else if (param.type == "selector")
        {
            addAndMakeVisible(menu);
            menu.setName(param.label);
            menu.setTitle(param.label);
            menu.addItemList(param.choices, 1);
            menu.onChange = [this] { change(float(menu.getSelectedItemIndex()) / float(param.choices.size() - 1)); };
            cell = 132;
        }
        else
        {
            const bool knob = panel.bound || param.type == "knob";
            addAndMakeVisible(slider);
            slider.setName(param.label);
            if(param.write && panel.graph.getSlot(panel.index))
                getProperties().set("midiTarget",rigx::MidiLearnEngine::parameter(panel.graph,panel.index,param.id));
            slider.setTitle(param.label);
            slider.setRange(0, 1, param.id=="coarse" && !panel.bound ? 1./48 : 0.);
            if(!panel.bound && (param.id=="coarse" || param.id=="fine"))
                slider.setDoubleClickReturnValue(true,.5);
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider.setSliderStyle(knob ? juce::Slider::RotaryHorizontalVerticalDrag
                                       : juce::Slider::LinearHorizontal);
            slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
            slider.setColour(juce::Slider::trackColourId, colour);
            slider.setRepaintsOnMouseActivity(true);
            slider.onDragStart = [this] {
                editing=false;
                if(param.automation) { dragging=true; param.automation->beginChangeGesture(); }
            };
            slider.onValueChange = [this] { change(float(slider.getValue())); };
            slider.onDragEnd = [this] {
                editing=false;
                if(dragging) { dragging=false; param.automation->endChangeGesture(); }
            };
            cell = knob ? 104 : 150;
            slider.setTooltip(param.label);
        }
        sync();
    }

    ~Dial() override { if(momentary) momentary->store(false); }
    std::atomic<bool>* momentary=nullptr;
    juce::TextButton hold{"Hold"};
    bool dragging=false;
    void change(float v)
    {
        if (! param.write || panel.graph.hostedEffect(panel.index) != panel.bound)
            return;
        if (! editing)
            panel.beforeEdit();
        editing = slider.isMouseButtonDown();
        if(!panel.bound && param.id=="Interface") panel.graph.models[panel.index].profileId.clear();
        // Treat the Learn latch and the switch to profile mode as one undo edit.
        if(!panel.bound && param.id=="learn" && v>=.5f) {
            auto& s=panel.graph.effects[panel.index].spatial;
            if(auto* mode=panel.graph.spatialHost[panel.index][71]) {
                mode->beginChangeGesture();
                mode->setValueNotifyingHost(1);
                mode->endChangeGesture();
            } else s.set(71,1);
        }
        if (auto* host=param.automation)
        {
            if (!dragging) host->beginChangeGesture();
            host->setValueNotifyingHost(v);
            if (!dragging) host->endChangeGesture();
        }
        else param.write(v);
        sync();
    }

    void sync()
    {
        const auto v = param.read();
        if (param.type == "toggle")
            button.setToggleState(v >= 0.5f, juce::dontSendNotification);
        else if (param.type == "buttons")
            for (int i = 0; i < keys.size(); ++i)
                keys[i]->setToggleState(i == juce::roundToInt(v * float(keys.size() - 1)), juce::dontSendNotification);
        else if (param.type == "selector")
            menu.setSelectedItemIndex(juce::roundToInt(v * float(param.choices.size() - 1)), juce::dontSendNotification);
        else if (! editing)
            slider.setValue(v, juce::dontSendNotification);
        const auto s = param.display();
        if (s != value)
        {
            value = s;
            repaint();
        }
    }

    void resized() override
    {
        const auto area = getLocalBounds().withTrimmedTop(16).withTrimmedBottom(18);
        const int size = std::min({ 98, area.getWidth() - 4, area.getHeight() });
        slider.setBounds(slider.isRotary() ? area.withSizeKeepingCentre(size, size)
                                           : area.withSizeKeepingCentre(getWidth() - 14, 24));
        button.setBounds(area.withSizeKeepingCentre(40, 24).translated(0,momentary?-14:0));
        if(momentary) hold.setBounds(area.withSizeKeepingCentre(66,22).translated(0,14));
        menu.setBounds(area.withSizeKeepingCentre(getWidth() - 12, 26));
        for (int i = 0; i < keys.size(); ++i)
        {
            const int width = (getWidth() - 8) / keys.size();
            keys[i]->setBounds(4 + i * width + 2, area.getCentreY() - 13, width - 4, 26);
        }
    }

    void paint(juce::Graphics& g) override
    {
        g.setFont(ui::caps(10.5f));
        g.setColour(isEnabled() ? text : muted);
        g.drawFittedText(caption, getLocalBounds().removeFromTop(16).reduced(3,0), juce::Justification::centred, 1, 0.75f);
        if (value.isEmpty() || menu.isVisible()) return;
        const auto readout = getLocalBounds().removeFromBottom(18).reduced(6,0);
        g.setColour(base);
        g.fillRoundedRectangle(readout.toFloat(), 3);
        g.setFont(ui::font(12.5f, true));
        g.setColour(isEnabled() ? panel.swatch.interpolatedWith(text, 0.74f) : muted);
        g.drawFittedText(value, readout, juce::Justification::centred, 1, 0.8f);
    }

    BlockFaceplateView& panel;
    rigx::Binding param;
    juce::String caption, value;
    juce::Slider slider;
    juce::TextButton button { "I/O" };
    juce::OwnedArray<juce::TextButton> keys;
    juce::ComboBox menu;
    int cell = 80;
    bool editing = false;
};

struct BlockFaceplateView::Group
{
    juce::String name;
    std::vector<Dial*> dials;
    juce::Rectangle<int> area;
};

struct BlockFaceplateView::Strip final : juce::Component
{
    explicit Strip(BlockFaceplateView& o) : owner(o) {}

    juce::Rectangle<int> plate, plaque;
    void moved() override
    {
        if(!plaque.isEmpty()) repaint(plaque);
    }
    void paint(juce::Graphics& g) override
    {
        if (owner.controls.empty()) return;
        const auto p = plate.toFloat();
        const auto enamel = owner.swatch;
        const auto ink = enamel.interpolatedWith(text, 0.65f);
        g.setColour(base);
        g.fillRoundedRectangle(p.translated(0, 3), 9);
        g.setGradientFill(juce::ColourGradient(control.interpolatedWith(enamel, 0.35f), 0, p.getY(),
                                               base.interpolatedWith(enamel, 0.12f), 0, p.getBottom(), false));
        g.fillRoundedRectangle(p, 8);
        g.setColour(ink.withAlpha(0.36f));
        g.drawRoundedRectangle(p.reduced(0.5f), 8, 1);
        for (int x : {plate.getX()+10, plate.getRight()-10})
            for (int y : {plate.getY()+10, plate.getBottom()-10})
            {
                g.setColour(base);
                g.fillEllipse(float(x-3), float(y-3), 6, 6);
                g.setColour(muted);
                g.drawLine(float(x-1),float(y+1),float(x+1),float(y-1),1);
            }
        const auto* selected=owner.graph.getSlot(owner.index);
        const auto* style=ui::finishFor(owner.panelType);
        juce::Rectangle<int> instrument;
        if(style && !plaque.isEmpty()) {
            using T=rigx::BuiltInType;
            const bool meter=owner.panelType==T::bigSqueeze || owner.panelType==T::fracture || owner.panelType==T::silence || owner.panelType==T::transpose || owner.panelType==T::ethereal;
            // Keep the legend and live meters beside the visible controls when scrolling.
            int h=juce::jlimit(116,juce::jmax(116,plaque.getHeight()),owner.viewport.getHeight()-28);
            auto visible=plaque.withHeight(h).withY(juce::jlimit(plaque.getY(),std::max(plaque.getY(),plaque.getBottom()-h),
                                                              owner.viewport.getViewPositionY()+13));
            instrument=ui::nameplate(g,*style,visible,meter?68:0);
        }
        if(!plaque.isEmpty() && selected && selected->type==rigx::BuiltInType::bigSqueeze)
        {
            auto& state=owner.graph.effects[owner.index].spatial;
            auto screen=instrument;
            g.setColour(juce::Colour(0xff091729));
            g.fillRoundedRectangle(screen.toFloat(),6);
            screen.reduce(5,3);
            constexpr const char* names[]={"LOW","MID","HIGH"};
            g.setFont(ui::caps(9));
            for(int i=0;i<3;++i) {
                auto row=screen.removeFromTop(18);
                float db=state.bandReduction[i].load();
                g.setColour(juce::Colours::white);
                g.drawText(names[i],row.removeFromLeft(29),juce::Justification::centredLeft);
                g.drawText(juce::String(-db,1)+" dB",row.removeFromRight(46),juce::Justification::centredRight);
                auto bar=row.reduced(1,6).toFloat();
                g.setColour(rule);
                g.fillRoundedRectangle(bar,2);
                g.setColour(i==0?gold:i==1?mint:juce::Colour(0xff96bcff));
                g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*std::min(1.f,db/18)),2);
            }
        }
        else if(!plaque.isEmpty() && selected && selected->type==rigx::BuiltInType::fracture)
        {
            auto& d=owner.graph.effects[owner.index].spatial.fracture;
            auto screen=instrument;
            g.setColour(juce::Colour(0xff09112a));
            g.fillRoundedRectangle(screen.toFloat(),6);
            screen.reduce(6,3);
            auto status=screen.removeFromBottom(16);
            auto area=screen.toFloat().reduced(1,2);
            auto x=[&](float pos) { return area.getX()+area.getWidth()*pos; };
            g.setColour(juce::Colour(0xff29546a));
            g.drawHorizontalLine(screen.getCentreY(),area.getX(),area.getRight());
            g.setColour(juce::Colour(0xff50e5ef));
            for(int i=0;i<96;++i) {
                float h=.5f*area.getHeight()*std::min(1.f,std::sqrt(d.peaks[i].load()));
                g.drawVerticalLine(int(x(i/96.f)),area.getCentreY()-h,area.getCentreY()+h);
            }
            g.setColour(juce::Colour(0xffc392ff));
            for(auto& voice:d.voices) {
                float pos=voice.load();
                if(pos>=0) g.fillEllipse(x(pos)-2,area.getCentreY()-2,4,4);
            }
            g.setColour(juce::Colours::white);
            g.drawVerticalLine(int(x(d.head.load()/96.f)),area.getY(),area.getBottom());
            constexpr const char* labels[]={"STOP","REC","PLAY","DUB"};
            g.setFont(ui::caps(10));
            g.drawText(labels[d.transport.load()],status,juce::Justification::centredLeft);
            g.drawText(juce::String(d.seconds.load(),1)+" s",status,juce::Justification::centredRight);
        }
        else if(!plaque.isEmpty() && selected && selected->type==rigx::BuiltInType::silence)
        {
            auto& s=owner.graph.effects[owner.index].spatial;
            auto screen=instrument;
            g.setColour(juce::Colour(0xff0b161b));
            g.fillRoundedRectangle(screen.toFloat(),6);
            g.setColour(enamel.brighter());
            g.drawRoundedRectangle(screen.toFloat().reduced(.5f),6,1);
            screen.reduce(8,2);
            auto meter=[&](juce::String label,float db,float fraction,juce::Colour colour) {
                auto line=screen.removeFromTop(21);
                g.setColour(muted);
                g.setFont(ui::caps(9));
                g.drawText(label,line,juce::Justification::centredLeft);
                g.setColour(colour);
                g.drawText(juce::String(db,1)+" dB",line,juce::Justification::centredRight);
                auto bar=screen.removeFromTop(5).toFloat();
                g.setColour(rule);
                g.fillRoundedRectangle(bar,2);
                g.setColour(colour);
                g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*juce::jlimit(0.f,1.f,fraction)),2);
            };
            float floor=s.noiseDb.load(), reduction=s.suppressionDb.load();
            meter("Floor",floor,(floor+100)/100,mint);
            meter("Reduction",reduction,reduction/36,gold);
        }
        else if(!plaque.isEmpty() && selected && selected->type==rigx::BuiltInType::ethereal)
        {
            auto& state=owner.graph.effects[owner.index].spatial;
            const bool active=state.held.load() && !selected->bypassed;
            auto display=instrument;
            g.setGradientFill(juce::ColourGradient(juce::Colour(0xff100e24),0,float(display.getY()),
                juce::Colour(0xff312855),0,float(display.getBottom()),false));
            g.fillRoundedRectangle(display.toFloat(),6);
            auto light=display.removeFromBottom(22);
            for(int j=0;j<6;++j) {
                juce::Path ridge;
                for(int x=0;x<120;++x) {
                    float xx=float(display.getCentreX()-60+x);
                    float yy=float(display.getCentreY()+j*3-8)+std::sin(x*.052f+j*.34f)*9*std::sin(x*.026f);
                    if(x) ridge.lineTo(xx,yy); else ridge.startNewSubPath(xx,yy);
                }
                g.setColour((active?mint:blue).withAlpha(.25f+j*.12f));
                g.strokePath(ridge,juce::PathStrokeType(1.3f));
            }
            ui::led(g,{float(light.getX()+32),float(light.getCentreY())},mint,active?1.f:0.f);
            g.setColour(active?mint:muted);
            g.setFont(ui::caps(10));
            g.drawText(active?"FREEZE":"LIVE",light,juce::Justification::centred);
        }
        else if(!plaque.isEmpty() && selected && selected->type==rigx::BuiltInType::transpose)
        {
            const auto& s=owner.graph.effects[owner.index].spatial;
            float fine=2.f*s.params[56]-1.f;
            int coarse=juce::roundToInt(48.f*s.params[55])-24;
            auto screen=instrument;
            g.setColour(base.darker());
            g.fillRoundedRectangle(screen.toFloat(),6);
            g.setColour(enamel.brighter());
            g.drawRoundedRectangle(screen.toFloat().reduced(.5f),6,1);
            auto dial=screen.removeFromTop(32);
            g.setColour(mint);
            g.setFont(ui::font(31,true));
            g.drawText((coarse>0?juce::String("+"):juce::String())+juce::String(coarse),
                       dial,juce::Justification::centred);
            auto ticks=screen.removeFromTop(12);
            for(int j=-10;j<=10;++j) {
                int x=ticks.getCentreX()+j*6;
                g.setColour(j==juce::roundToInt(fine*10)?gold:muted);
                g.fillRect(x-1,ticks.getY(),2,j%5?4:8);
            }
            g.setFont(ui::caps(10));
            g.setColour(gold);
            g.drawText(juce::String(fine*100,1)+" CENTS",screen,juce::Justification::centred);
        }
        else if (!style && !plaque.isEmpty())
        {
            g.setGradientFill(juce::ColourGradient(enamel.darker(0.19f), 0, float(plaque.getY()),
                                                   enamel.darker(0.95f), 0, float(plaque.getBottom()), false));
            g.fillRoundedRectangle(plaque.toFloat(), 5);
            const int mid = plaque.getCentreY();
            g.setColour(juce::Colours::white);
            g.setFont(ui::font(24, true, 0.035f));
            g.drawFittedText(owner.title.toUpperCase(), plaque.withY(mid-15).withHeight(30).reduced(5,0),
                             juce::Justification::centred, 1);
            g.setFont(ui::caps(9));
            g.drawText(owner.category, plaque.withY(mid+17).withHeight(16), juce::Justification::centred);
            juce::Path mark;
            const bool drive = owner.category == "DISTORTION" || owner.category == "OVERDRIVE";
            const bool echo = owner.category == "DELAY";
            const float peaks = drive ? 2.f : 2.f + float(unsigned(owner.title.hashCode()) % 5u);
            for (int j=0; j<=80; ++j)
            {
                const float t = float(j)/80;
                const float wave = std::sin(t*juce::MathConstants<float>::twoPi*peaks);
                const float shape = drive ? std::tanh(4.f*wave)
                                  : echo ? wave*std::exp(-2.f*t)
                                  : wave*std::sin(t*juce::MathConstants<float>::pi);
                const float y = float(mid-33) - 9*shape;
                const float x = float(plaque.getCentreX()-40+j);
                if (j==0) mark.startNewSubPath(x,y); else mark.lineTo(x,y);
            }
            g.strokePath(mark, juce::PathStrokeType(1.6f));
        }
        if (owner.bound) return;
        const auto font = ui::caps(9);
        g.setFont(font);
        for (const auto& group : owner.groups)
        {
            const auto row = group.area.withHeight(captionHeight).reduced(groupPad, 0);
            const auto name = group.name.toUpperCase();
            const int width = name.isEmpty() ? 0 : ui::width(font, name) + 12;
            const int gap = (row.getWidth() - width) / 2, y = row.getCentreY();
            g.setColour(ink);
            g.drawText(name, row, juce::Justification::centred, false);
            g.setColour(ink.withAlpha(0.35f));
            if (gap > 4)
            {
                g.fillRect(row.getX(), y, gap, 1);
                g.fillRect(row.getRight() - gap, y, gap, 1);
            }
        }
    }

    BlockFaceplateView& owner;
};

BlockFaceplateView::BlockFaceplateView(rigx::GraphEngine& g) : graph(g), strip(std::make_unique<Strip>(*this))
{
    calibration=std::make_unique<CalibrationPanel>(graph);
    calibration->beforeEdit=[this]{ if(beforeEdit) beforeEdit(); };
    addChildComponent(*calibration);
    addAndMakeVisible(viewport);
    for (auto* b:{&previous,&next,&browse}) addChildComponent(b);
    addChildComponent(captures);
    auto choose=[this](int offset)
    {
        int n=files.size();
        if (loadAsset && n) loadAsset(index,panelType,files[(captures.getSelectedItemIndex()+offset+n)%n]);
    };
    previous.onClick=[choose]{choose(-1);};
    next.onClick=[choose]{choose(1);};
    captures.onChange=[choose]{choose(0);};
    browse.onClick=[this]{ if (loadAsset) loadAsset(index,panelType,{}); };
    for (auto* button : { &power, &native, &clear })
    {
        addAndMakeVisible(button);
        ui::setLook(*button, button == &power ? ui::Look::power : ui::Look::ghost);
    }
    power.setTooltip("Bypass or enable this block");
    clear.setTooltip("Remove this block from the slot");
    power.onClick = [this]
    {
        if (toggleBypass)
            toggleBypass();
        sync();
    };
    clear.onClick = [this] { clearSlot(); };
    native.onClick = [this]
    {
        if (! bound || graph.hostedEffect(index) != bound)
            return;
        if (window)
        {
            window->toFront(true);
            return;
        }
        if (auto* editor = bound->createEditor())
        {
            window = std::make_unique<NativeWindow>(*this, *editor);
            native.setButtonText("Show Native UI");
        }
        else
            error("Plugin editor unavailable.");
    };
}

BlockFaceplateView::~BlockFaceplateView() { detach(); }

void BlockFaceplateView::closeNative()
{
    window.reset();
    if (bound && graph.hostedEffect(index) == bound)
        bound->closeEditor();
    native.setButtonText("Open Native UI");
}

void BlockFaceplateView::detach()
{
    closeNative();
    viewport.setViewedComponent(nullptr, false);
    calibration->detach();
    loopPanel.reset();
    bound = nullptr;
    groups.clear();
    controls.clear();
}

void BlockFaceplateView::showSlot(std::size_t i, const juce::String& name)
{
    using T = rigx::BuiltInType;
    detach();
    index = i;
    bound = graph.hostedEffect(i);
    const auto* slot = graph.getSlot(i);
    const auto type = slot ? slot->type : i % 2 == 0 ? T::splitter : T::mixer;
    panelType=type;
    const bool pedal=type==T::namPedal || type==T::irReverb;
    for (auto* b:{&previous,&next,&browse}) b->setVisible(pedal);
    captures.setVisible(pedal);
    captures.clear(juce::dontSendNotification);
    files.clear();
    if (pedal && slot && slot->fileA.existsAsFile())
    {
        files=slot->fileA.getParentDirectory().findChildFiles(juce::File::findFiles,false,
                                                             type==T::namPedal?"*.nam":"*.wav");
        files.sort();
        for (int j=0;j<files.size();++j) captures.addItem(files[j].getFileNameWithoutExtension(),j+1);
        captures.setSelectedItemIndex(files.indexOf(slot->fileA),juce::dontSendNotification);
        previous.setEnabled(files.size()>1);
        next.setEnabled(files.size()>1);
    }
    const auto* effect = rigx::nativeEffect(type);
    const bool loaded = slot && slot->occupied;
    if(loaded && type==T::nam && !slot->unavailable.isObject()) calibration->attach(i);
    const auto theme = bound ? bound->descriptor().theme : rigx::isSpatial(type) ? juce::String("reverb_slate") : juce::String();

    badge = slot ? juce::String(int(i + 1)).paddedLeft('0', 2) : juce::String("RT");
    const bool named = loaded && name.isNotEmpty();
    title = ! slot ? name.substring(0, 1) + name.substring(1).toLowerCase()
          : named ? name : juce::String(loaded ? "Unloaded block" : "Empty slot");
    category = ! slot ? juce::String("ROUTING")
             : named ? juce::String(ui::categories[ui::group(graph, i)].name).toUpperCase() : juce::String();
    accent = slot ? ui::tint(slot->path) : gold;
    lane.clear();
    for (const auto& section : graph.routing().sections)
        if (slot && i >= section.start && i < section.start + section.size)
            lane = section.name.toUpperCase();
    swatch = named ? ui::finish(title, theme, effect && ! bound ? juce::Colour(effect->colour) : juce::Colour())
                   : ! slot ? gold : juce::Colour();

    if(auto* style=ui::finishFor(type)) {
        swatch=style->colour();
        if(title!=style->name && slot && named)
            title=juce::String(style->name)+"  /  "+title;
    }
    if (pedal) title=type==T::namPedal?"NAM Pedal":"IR Reverb";
    native.setVisible(bound && bound->hasEditor());
    clear.setVisible(loaded);
    power.setVisible(loaded);
    power.getProperties().set("midiTarget","bypass/"+juce::String(int(i)));
    if (type == T::looper)
    {
        loopPanel = std::make_unique<LooperPanel>(graph.looper, [this] { if (beforeEdit) beforeEdit(); });
        viewport.setViewedComponent(loopPanel.get(), false);
        resized();
        sync();
        repaint();
        return;
    }
    for (auto& binding : rigx::RigSerializer::bindings(graph, i, type, bound))
    {
        const auto spot = place(type, binding.label);
        // Routing controls are per path, so they take that path's colour.
        const int path = ! slot && binding.label.substring(1, 2) == " " ? int(binding.label[0]) - 'A' : -1;
        auto colour = juce::isPositiveAndBelow(path, int(rigx::RoutingPlan::maxPaths))
                                ? ui::tint(rigx::SignalPath(path < 2 ? path + 1 : path + 2))
                                : swatch.interpolatedWith(text, 0.42f);
        if(type==rigx::BuiltInType::bigSqueeze) {
            if(spot.section=="Low") colour=gold;
            if(spot.section=="Mid") colour=mint;
            if(spot.section=="High") colour=juce::Colour(0xff96bcff);
        }
        if(type==rigx::BuiltInType::fracture)
            colour=spot.section=="Motion" || spot.section=="Performance" || spot.section=="Phrase loop"
                ?juce::Colour(0xffbc9cff):juce::Colour(0xff59e4ef);
        if(type==rigx::BuiltInType::patina) {
            if(spot.section=="Character") colour=juce::Colour(0xffffa359);
            if(spot.section=="Motion") colour=juce::Colour(0xff69dbac);
            if(spot.section=="Space") colour=juce::Colour(0xff75c4ff);
            if(spot.section=="Texture") colour=juce::Colour(0xffd89bf7);
        }
        auto group = std::find_if(groups.begin(), groups.end(), [&](const Group& g) { return g.name == spot.section; });
        if (group == groups.end())
            group = groups.insert(group, { spot.section, {}, {} });
        controls.push_back(std::make_unique<Dial>(*this, std::move(binding), spot.label, colour));
        group->dials.push_back(controls.back().get());
        strip->addAndMakeVisible(*controls.back());
    }
    viewport.setViewedComponent(strip.get(), false);
    resized();
    sync();
    repaint();

    const auto key = juce::String(int(i)) + title;
    if (key != shown && isShowing() && ui::motion())
    {
        viewport.setAlpha(0);
        juce::Desktop::getInstance().getAnimator().animateComponent(&viewport, viewport.getBounds(), 1, 130, false, 1, 1);
    }
    shown = key;
}

void BlockFaceplateView::sync()
{
    if (const auto* slot = graph.getSlot(index); slot && power.isVisible())
    {
        if(slot->type==rigx::BuiltInType::ethereal || slot->type==rigx::BuiltInType::silence) {
            repaint(0,0,getWidth(),headerHeight);
            if(!strip->plaque.isEmpty()) strip->repaint(strip->plaque);
        }
        if((slot->type==rigx::BuiltInType::bigSqueeze || slot->type==rigx::BuiltInType::transpose || slot->type==rigx::BuiltInType::fracture) && !strip->plaque.isEmpty()) strip->repaint(strip->plaque);
        if(slot->type==rigx::BuiltInType::ceiling || slot->type==rigx::BuiltInType::transpose) repaint(0,0,getWidth(),headerHeight);
        power.setToggleState(! slot->bypassed, juce::dontSendNotification);
        power.setButtonText(slot->bypassed ? "Bypassed" : "Active");
        strip->setAlpha(slot->bypassed ? 0.45f : 1.f);
    }
    else
        strip->setAlpha(1);
    if (loopPanel)
    {
        loopPanel->setEnabled(power.getToggleState());
        loopPanel->sync();
    }
    calibration->sync();
    if (graph.hostedEffect(index) == bound && viewport.getViewedComponent() == strip.get())
        for (auto& c : controls)
            c->sync();
}

void BlockFaceplateView::resized()
{
    auto r = getLocalBounds().withTrimmedTop(1);
    auto bar = r.removeFromTop(headerHeight).reduced(ui::margin, 8);
    for (auto* button : { &clear, &native, &power })
        if (button->isVisible())
        {
            button->setBounds(bar.removeFromRight(button == &clear ? 74 : button == &native ? 122 : 100));
            bar.removeFromRight(6);
        }
    if (captures.isVisible())
    {
        browse.setBounds(bar.removeFromRight(74));
        bar.removeFromRight(4);
        next.setBounds(bar.removeFromRight(30));
        captures.setBounds(bar.removeFromRight(juce::jlimit(60,350,bar.getWidth()-195)).reduced(3,0));
        previous.setBounds(bar.removeFromRight(30));
    }
    if(calibration->isVisible()) calibration->setBounds(r.removeFromTop(60));
    viewport.setBounds(r.reduced(8, 4));
    if (loopPanel)
    {
        const int w = viewport.getWidth(), h = viewport.getHeight();
        loopPanel->setSize(std::max(714,w - (h < 226 ? 9 : 0)),std::max(226,h - (w < 714 ? 9 : 0)));
        return;
    }

    const int room = viewport.getWidth(), available = viewport.getHeight();
    strip->plaque = {};
    if (controls.empty() || room < 1 || available < 1)
    {
        strip->setSize(room, available);
        return;
    }

    // Hosted parameters wrap independently. Keep native circuit sections together.
    const int count = int(controls.size());
    int cell = 108;
    for (const auto& dial : controls)
        cell = std::max(cell, dial->cell);
    const int gutter = viewport.getScrollBarThickness();
    const int rail = ui::finishFor(panelType) ? 164 : 0;
    const int usable = std::max(1, room - 48 - gutter - rail);
    const int columns = std::max(1, usable / cell);
    // At compact widths keep adjacent circuit groups together where possible.
    const auto cellWidth=[&](const Dial& dial) {
        return rail && room<910 && dial.cell==104 && dial.slider.isVisible() ? 84 : dial.cell;
    };
    int rows = 1, widest = 0;
    if (bound)
    {
        rows = (count + columns - 1) / columns;
        widest = std::min(count, columns) * cell;
    }
    else
    {
        int x = 0;
        for (auto& group : groups)
        {
            int w = 2 * groupPad;
            for (auto* dial : group.dials) w += cellWidth(*dial);
            if (x && x + w > usable) { x = 0; ++rows; }
            group.area = {x, rows - 1, w, 0};
            x += w;
            widest = std::max(widest, x);
        }
    }
    const int heading = bound ? 0 : captionHeight;
    const int pitch = juce::jlimit((rail && rows>1 ? 96 : 102) + heading, 152 + heading, (available - 24) / rows);
    const int height = rows * pitch + 24;
    const int width = room - (height > available ? gutter : 0);
    const int label = rail ? rail : (width >= widest + 212 && rows == 1 ? 164 : 0);
    const int span = widest + label + 48;
    strip->setSize(std::max(width, span), std::max(height, available - (span > width ? gutter : 0)));
    const int left = (strip->getWidth() - span) / 2;
    const int top = (strip->getHeight() - height) / 2;
    strip->plate = {left + 3, top + 2, span - 6, height - 6};
    if (label) strip->plaque = {left + 22, top + 13, label - 12, height - 28};
    const int origin = left + 24 + label;
    if (bound)
    {
        for (int i = 0; i < count; ++i)
        {
            const int row = i / columns;
            const int offset = (widest - std::min(columns, count - row * columns) * cell) / 2;
            controls[size_t(i)]->setBounds(origin + offset + (i % columns) * cell,
                                            top + 15 + row * pitch, cell, pitch - 8);
        }
    }
    else
    {
        std::vector<int> widths(size_t(rows), 0);
        for (auto& group : groups) widths[size_t(group.area.getY())] = group.area.getRight();
        for (auto& group : groups)
        {
            const int row = group.area.getY();
            group.area.setPosition(origin + (widest - widths[size_t(row)]) / 2 + group.area.getX(),
                                   top + 10 + row * pitch);
            group.area.setHeight(pitch);
            int x = group.area.getX() + groupPad;
            for (auto* dial : group.dials)
            {
                dial->setBounds(x, group.area.getY() + heading, cellWidth(*dial), pitch - heading - 5);
                x += cellWidth(*dial);
            }
        }
    }
    strip->repaint();
}

void BlockFaceplateView::paint(juce::Graphics& g)
{
    g.fillAll(panel);
    g.setColour(rule);
    g.fillRect(0, 0, getWidth(), 1);
    g.setColour(rule.withAlpha(0.6f));
    g.fillRect(0, headerHeight, getWidth(), 1);

    int limit = captures.isVisible()?previous.getX()-8:getWidth()-ui::margin;
    for (const auto* button : { &power, &native, &clear })
        if (button->isVisible())
            limit = std::min(limit, button->getX() - 12);
    auto row = juce::Rectangle<int>(ui::margin, 1, std::max(0, limit - ui::margin), headerHeight - 1);

    const auto tag = row.removeFromLeft(34).withSizeKeepingCentre(34, 22).toFloat();
    g.setColour(accent.withAlpha(0.14f));
    g.fillRoundedRectangle(tag, 3);
    g.setColour(accent);
    g.setFont(ui::caps(11));
    g.drawText(badge, tag, juce::Justification::centred, false);
    row.removeFromLeft(10);
    if (! swatch.isTransparent())
    {
        const auto dot = row.removeFromLeft(18).withSizeKeepingCentre(10, 10).translated(-4, 0).toFloat();
        g.setColour(swatch);
        g.fillRoundedRectangle(dot, 2);
        g.setColour(juce::Colours::white.withAlpha(0.25f));
        g.drawRoundedRectangle(dot, 2, 1);
    }
    const auto heading = ui::font(16, true);
    g.setFont(heading);
    g.setColour(text);
    g.drawText(title, row.removeFromLeft(std::min(row.getWidth(), ui::width(heading, title) + 14)),
               juce::Justification::centredLeft, true);

    const auto small = ui::caps(9);
    g.setFont(small);
    const auto chip = [&](const juce::String& label, juce::Colour ink)
    {
        const int width = ui::width(small, label) + 16;
        if (label.isEmpty() || width + 6 > row.getWidth())
            return;
        const auto box = row.removeFromLeft(width).withSizeKeepingCentre(width, 18).toFloat().reduced(0.5f);
        row.removeFromLeft(6);
        g.setColour(ink.withAlpha(0.45f));
        g.drawRoundedRectangle(box, 3, 1);
        g.setColour(ink);
        g.drawText(label, box, juce::Justification::centred, false);
    };
    chip(category, muted);
    chip(lane, accent);
    if(const auto* slot=graph.getSlot(index);slot && slot->type==rigx::BuiltInType::silence && !slot->bypassed)
    {
        auto& s=graph.effects[index].spatial;
        int mode=s.noiseStatus.load();
        chip(mode==1?"LEARNING":mode==2?"PROFILED":"ADAPTIVE",mode==1?gold:mint);
        if(strip->plaque.isEmpty()) {
            chip("FLOOR "+juce::String(s.noiseDb.load(),1)+" dB",muted);
            chip("GR "+juce::String(s.suppressionDb.load(),1)+" dB",gold);
        }
    }
    if(const auto* slot=graph.getSlot(index);slot && slot->type==rigx::BuiltInType::ethereal && !slot->bypassed)
    {
        auto& state=graph.effects[index].spatial;
        if(state.held.load()) chip("FREEZE",mint);
        else if(state.params[59]>=.5f || state.momentary.load()) chip("ARMED",gold);
        else chip("LIVE",muted);
    }
    if(const auto* slot=graph.getSlot(index);slot && slot->type==rigx::BuiltInType::transpose)
    {
        auto& state=graph.effects[index].spatial;
        float shift=std::round(48.f*state.params[55]-24.f)+2.f*state.params[56]-1.f;
        chip((shift>0?"+":juce::String())+juce::String(shift,2)+" ST",mint);
        chip(state.detail?"2048 SMP":"1024 SMP",blue);
    }
    if(const auto* slot=graph.getSlot(index);slot && slot->type==rigx::BuiltInType::ceiling)
        chip("GR "+juce::String(slot->bypassed?0.f:graph.effects[index].spatial.reduction.load(),1)+" dB",gold);

    if (controls.empty() && viewport.getViewedComponent() == strip.get())
    {
        const auto area = viewport.getBounds();
        if (const auto* slot=graph.getSlot(index);slot && slot->unavailable.isObject())
        {
            auto id=slot->unavailable["plugin"].toString();
            if (id.isEmpty()) id=slot->unavailable["a"].toString();
            g.setColour(gold);
            g.setFont(ui::font(14,true));
            g.drawText("Missing: "+id,area.reduced(12,0).translated(0,-12),juce::Justification::centred,true);
            g.setColour(text);
            g.setFont(ui::font(13));
            g.drawText("Audio passes through. Settings retained. Restore the file and run Scan FX.",
                       area.translated(0,12),juce::Justification::centred,true);
            return;
        }
        const bool empty = ! power.isVisible() && category.isEmpty(), lost = power.isVisible() && category.isEmpty();
        g.setFont(ui::caps(10));
        g.setColour(muted);
        g.drawText(empty ? "EMPTY SLOT" : lost ? "BLOCK NOT RESTORED" : "NO EXPOSED CONTROLS", area.withSizeKeepingCentre(area.getWidth(), 16).translated(0, -10),
                   juce::Justification::centred, false);
        g.setFont(ui::font(13));
        g.setColour(faint);
        g.drawText(empty ? "Drag a block from the library onto this slot, or double-click a library block."
                   : lost ? "The session stored this slot without its block. Load a block here, or remove it."
                          : "This block has no parameters to edit here.",
                   area.withSizeKeepingCentre(area.getWidth(), 18).translated(0, 10), juce::Justification::centred, true);
    }
}
