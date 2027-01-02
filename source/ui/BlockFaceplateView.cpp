#include "BlockFaceplateView.h"
#include "CalibrationPanel.h"
#include "PedalPresets.h"
#include "PedalSpectrum.h"
#include "LooperPanel.h"
#include "FaceplateArt.h"
#include "CustomLookAndFeel.h"
#include "PrecisionSlider.h"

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
        case T::sculpt: return { "SCULPT", head.getIntValue()>0?rest:label };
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
            if(label=="DC Block") return {"Output",label};
            if(label=="Input Cal" || label=="Send Ref" || label=="Output Mode") return {"Calibration",label};
            if(label=="Channels") return {"Routing",label};
            if (label == "Gate")
                return { "Gate", "Enable" };
            return { any({ "Low", "High" }) ? "Tone" : "Gain", label };
        case T::twin:
            return { any({"Width","Tone","Mix"}) ? "Stereo" : "Performance", label };
        case T::powerAmp:
            return {any({"Tube","Wiring","Inverter"})?"Circuit":any({"Drive","Bias","Sag"})?"Power":
                    any({"NFB","Presence","Depth"})?"Feedback":"Secondary",label};
        case T::timber:
            return {any({"Profile","Body","Boom"})?"Guitar":any({"De-Quack","Squeak","Air"})?"Strings":"Microphones",label};
        case T::ember:
            if(head=="Low" || head=="Mid" || head=="High") return {head,rest};
            return {"Master",label};
        case T::bigSqueeze:
            if(head=="Low" || head=="Mid" || head=="High") return {head,rest};
            return {any({"Mix","Output","Delta"})?"Master":"Crossover",label};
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
        case T::halo:
            return { any({"Effect","Vibe Mode","Crossover","Pan Law"}) ? "Voice" :
                     any({"Rate","Wave","Clock","Division","Tap"}) ? "Pulse" :
                     any({"Depth","Mix"}) ? "Level" : "Pedal", label };
        case T::patina:
            return {any({"Character","Gain","Tone","Blend"})?"Character":
                    any({"Motion","Rate","Depth","Width"})?"Motion":
                    any({"Space","Time","Decay","Send"})?"Space":
                    any({"Texture","Wear","Flutter","Amount"})?"Texture":
                    any({"Tempo","Sync","Tap","Gesture","Capture"})?"Performance":"Master",label};
        case T::silence:
            if(label=="Engine") return {"Engine",label};
            if(any({"Gate","Pick","Sustain","Delta"})) return {"HUSH Live",label};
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

namespace {
template<class Widget>
struct ResetControl final : Widget {
    using Widget::Widget;
    std::function<void()> reset;
    bool consumed=false;
    void mouseDown(const juce::MouseEvent& e) override {
        consumed=e.mods.isCtrlDown() && e.mods.isLeftButtonDown();
        if(consumed) reset(); else Widget::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(!consumed) Widget::mouseDrag(e);
    }
    void mouseUp(const juce::MouseEvent& e) override {
        if(!consumed) Widget::mouseUp(e);
        consumed=false;
    }
};
}

struct BlockFaceplateView::Dial final : juce::Component
{
    Dial(BlockFaceplateView& owner, rigx::Binding binding, const juce::String& shownAs, juce::Colour colour)
        : panel(owner), param(std::move(binding)), caption(shownAs.toUpperCase())
    {
        button.reset=menu.reset=[this]{ change(factory); };
        setName(param.label);
        setEnabled(bool(param.write));
        if (param.type == "toggle")
        {
            addAndMakeVisible(button);
            if(param.id=="DC Block") button.setTooltip("Remove DC after the capture with a 5 Hz high-pass. Off preserves the original signal.");
            button.setName(param.label);
            button.setTitle(param.label);
            button.setClickingTogglesState(true);
            button.setColour(juce::TextButton::buttonOnColourId, colour);
            ui::setLook(button, ui::Look::toggle);
            button.onClick = [this] { change(button.getToggleState() ? 1.f : 0.f); };
            cell = 76;
            if(panel.panelType==rigx::BuiltInType::bigSqueeze) {
                if(param.id.endsWith("_solo")) button.setTooltip("Hear only the soloed bands. Multiple solos can be combined.");
                if(param.id.endsWith("_bypass")) button.setTooltip("Pass this band without dynamics or makeup gain.");
                if(param.id.endsWith("_upward")) button.setTooltip("Lift quiet notes below threshold. Use Ratio above 1:1. Maximum boost 12 dB.");
                if(param.id=="delta") button.setTooltip("Hear the difference between dry and processed bands. Silence means no change.");
            }
            if(panel.panelType==rigx::BuiltInType::silence && param.id=="delta")
                button.setTooltip("HUSH Live: hear only the removed signal. Back off if you hear too much guitar.");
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
                auto* key = new ResetControl<juce::TextButton>(param.choices[i]);
                keys.add(key);
                key->reset=[this]{ change(factory); };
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
            if(param.id=="inputReference")
                menu.setTooltip("Metadata uses the capture input level when present. Manual uses Send Ref. Off disables correction. Legacy recalls older rigs.");
            if(param.id=="outputReference")
                menu.setTooltip("Raw preserves the model level. Calibrated matches the interface reference. Normalized targets -18 dB using stored loudness.");
            if(param.id=="channelMode")
                menu.setTooltip("Mono Sum averages L/R. Left or Right drives both outputs. Dual Mono uses independent capture states.");
            if(panel.panelType==rigx::BuiltInType::silence && param.id=="engine")
                menu.setTooltip("Spectral adds 1024 samples. HUSH Live adds none. Switching clears the learned profile.");
            menu.setTitle(param.label);
            menu.addItemList(param.choices, 1);
            menu.onChange = [this] { change(float(menu.getSelectedItemIndex()) / float(param.choices.size() - 1)); };
            cell = panel.panelType==rigx::BuiltInType::halo && param.id=="mode" ? 190 : 132;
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
            slider.resetValue=[this]{ editing=false; change(factory); };
            slider.enterNumber=[this] {
                editor.setText(panel.bound ? juce::String(param.read()*100,5) :
                    value.initialSectionContainingOnly("0123456789.-+"),false);
                editor.setVisible(true);
                editor.toFront(true);
                editor.grabKeyboardFocus();
                editor.selectAll();
            };
            addChildComponent(editor);
            editor.setName(param.label+" value");
            editor.setJustification(juce::Justification::centred);
            editor.setInputRestrictions(16,"0123456789+.-");
            editor.onEscapeKey=[this]{
                editor.setVisible(false);
                if (slider.isShowing()) slider.grabKeyboardFocus();
            };
            editor.onFocusLost=[this]{ if(editor.isVisible()) commitNumber(); };
            editor.onReturnKey=[this]{
                commitNumber();
                if (slider.isShowing()) slider.grabKeyboardFocus();
            };
            slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
            slider.setSliderStyle(knob ? juce::Slider::RotaryHorizontalVerticalDrag
                                       : juce::Slider::LinearHorizontal);
            slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
            slider.setColour(juce::Slider::trackColourId, colour);
            slider.setRepaintsOnMouseActivity(true);
            slider.onDragStart = [this] {
                moving=true;
                editing=false;
                if(param.automation) { dragging=true; param.automation->beginChangeGesture(); }
            };
            slider.onValueChange = [this] { change(float(slider.getValue())); };
            slider.onDragEnd = [this] {
                moving=false;
                editing=false;
                if(dragging) { dragging=false; param.automation->endChangeGesture(); }
            };
            cell = knob ? 104 : 150;
            setRepaintsOnMouseActivity(true);
            slider.setTooltip(param.label+"  |  Shift-drag: fine  |  Ctrl-click: reset  |  Click value or double-click: "+
                              (panel.bound?"enter 0-100%":"enter value"));
        }
        sync();
    }

    float factory=0;
    juce::TextEditor editor;
    juce::Rectangle<int> readoutBounds() const
    {
        return getLocalBounds().removeFromBottom(18).reduced(5,0);
    }
    bool overValue(juce::Point<int> point) const
    {
        return isEnabled() && slider.isVisible() && !editor.isVisible()
            && value.isNotEmpty() && readoutBounds().contains(point);
    }
    void mouseMove(const juce::MouseEvent& e) override
    {
        setMouseCursor(overValue(e.getPosition())?juce::MouseCursor::IBeamCursor:juce::MouseCursor::NormalCursor);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (!e.mods.isLeftButtonDown() || e.mods.isPopupMenu() || !overValue(e.getPosition())) return;
        if (e.mods.isCtrlDown()) slider.resetValue();
        else slider.enterNumber();
    }
    void commitNumber() {
        auto number=editor.getText().trim();
        editor.setVisible(false);
        if(number.isEmpty()) return;
        const auto x=PrecisionSlider::parse(number);
        if(!x) return;
        float v=panel.bound ? *x*.01f : param.fromNumber(*x);
        if(!std::isfinite(v)) return;
        editing=false;
        change(juce::jlimit(0.f,1.f,v));
    }
    ~Dial() override {
        editor.onFocusLost=nullptr;
        if(dragging && param.automation) param.automation->endChangeGesture();
        if(momentary) momentary->store(false);
    }
    std::atomic<bool>* momentary=nullptr;
    juce::TextButton hold{"Hold"};
    bool dragging=false, moving=false;
    void change(float v, bool batch=false)
    {
        if (! param.write || panel.graph.hostedEffect(panel.index) != panel.bound)
            return;
        if (!batch && !editing && panel.beforeEdit)
            panel.beforeEdit();
        editing = moving;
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
        if(!panel.bound && panel.panelType==rigx::BuiltInType::silence && param.id=="engine") {
            panel.resized();
            panel.viewport.repaint();
            panel.repaint();
        }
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
            if (panel.panelType==rigx::BuiltInType::halo && param.id=="mode" && value.isNotEmpty())
                panel.resized(); // Also follows preset recalls and host automation.
            value = s;
            if (slider.isVisible()) slider.setDescription(s);
            repaint();
        }
    }

    void resized() override
    {
        const auto area = getLocalBounds().withTrimmedTop(16).withTrimmedBottom(18);
        const int size = std::min({ 98, area.getWidth() - 4, area.getHeight() });
        editor.setBounds(area.withSizeKeepingCentre(getWidth()-6,26));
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
        const auto readout = readoutBounds();
        const bool active=moving || editor.isVisible() || slider.isMouseOverOrDragging()
            || (isMouseOver() && overValue(getMouseXYRelative()));
        const auto light=slider.isVisible()?slider.findColour(juce::Slider::trackColourId):panel.swatch;
        const auto glass=readout.toFloat().reduced(.5f);
        g.setColour(juce::Colours::white.withAlpha(.12f));
        g.fillRoundedRectangle(glass.translated(0,.7f),3);
        g.setColour(base);
        g.fillRoundedRectangle(glass,3);
        g.setColour(active?light.brighter(.35f):juce::Colours::black.withAlpha(.55f));
        g.drawRoundedRectangle(glass,3,1);
        g.setColour(juce::Colours::white.withAlpha(.05f));
        g.fillRoundedRectangle(glass.reduced(2,1).withHeight(6),2);
        g.setFont(ui::font(13.f, true));
        g.setColour(isEnabled() ? panel.swatch.interpolatedWith(text, 0.74f) : muted);
        g.drawFittedText(value, readout, juce::Justification::centred, 1, 0.8f);
    }

    BlockFaceplateView& panel;
    rigx::Binding param;
    juce::String caption, value;
    PrecisionSlider slider;
    ResetControl<juce::TextButton> button { "I/O" };
    juce::OwnedArray<juce::TextButton> keys;
    ResetControl<juce::ComboBox> menu;
    int cell = 80;
    bool editing = false;
};

struct BlockFaceplateView::Tools final : juce::Component
{
    using T=rigx::BuiltInType;
    BlockFaceplateView& owner;
    juce::TextButton a{"A"}, b{"B"}, copy{"A > B"};
    juce::ComboBox menu;
    std::vector<rigx::PedalPreset> patches;
    std::vector<float> lastPatch;
    double spectrumRate=48000;
    rigx::PedalSpectrum analyzer;
    rigx::PedalSpectrum::Bars bars{}, targets{};
    juce::Rectangle<int> meter;
    float reduction=0;
    bool showGR=false;
    int draggingSplit=-1;
    juce::Rectangle<int> spectrum;
    static juce::Colour bandColour(int i) {
        return i==0?gold:i==1?mint:juce::Colour(0xff96bcff);
    }
    float splitHz(int i) const {
        auto& spec=rigx::spatialControls[(owner.panelType==T::ember?rigx::emberStart:rigx::bigSqueezeStart)+size_t(i)];
        return spec.value(owner.controls[size_t(i)]->param.read(),false);
    }
    float marker(int i) const {
        return spectrum.getX()+spectrum.getWidth()*std::log(splitHz(i)/40.f)/std::log(500.f);
    }
    int hit(int x,int y) const {
        if((owner.panelType!=T::bigSqueeze && owner.panelType!=T::ember) || owner.controls.size()<2 || !spectrum.contains(x,y)) return -1;
        int i=std::abs(marker(0)-x)<std::abs(marker(1)-x)?0:1;
        return std::abs(marker(i)-x)<=12 ? i : -1;
    }
    void mouseMove(const juce::MouseEvent& e) override {
        setMouseCursor(hit(e.x,e.y)>=0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if(e.mods.isLeftButtonDown()) draggingSplit=hit(e.x,e.y);
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(draggingSplit<0 || spectrum.isEmpty()) return;
        auto& d=*owner.controls[size_t(draggingSplit)];
        float x=std::clamp(float(e.x-spectrum.getX())/spectrum.getWidth(),0.f,1.f);
        float normal=std::clamp(d.param.fromNumber(std::round(40.f*std::pow(500.f,x))),0.f,1.f);
        if(!d.moving) d.slider.onDragStart();
        d.change(normal);
        d.slider.setValue(normal,juce::dontSendNotification);
        repaint();
    }
    void finishDrag() {
        if(draggingSplit>=0) {
            auto& d=*owner.controls[size_t(draggingSplit)];
            if(d.moving) d.slider.onDragEnd();
            draggingSplit=-1;
        }
    }
    void mouseUp(const juce::MouseEvent&) override { finishDrag(); }
    explicit Tools(BlockFaceplateView& parent):owner(parent) {
        for(auto* key:{&a,&b,&copy}) {
            addAndMakeVisible(key);
            ui::setLook(*key,ui::Look::ghost);
            key->setColour(juce::TextButton::buttonOnColourId,mint);
        }
        a.setName("Pedal A"); b.setName("Pedal B"); copy.setName("Copy pedal settings");
        a.setTooltip("Recall A for this pedal only");
        b.setTooltip("Recall B for this pedal only");
        copy.setTooltip("Replace the other side with the current settings");
        a.onClick=[this]{ compare(false); };
        b.onClick=[this]{ compare(true); };
        copy.onClick=[this] {
            if(auto* m=monitor()) { m->alternate=values(); copy.setButtonText("Copied"); }
        };
        addAndMakeVisible(menu);
        menu.setName("Pedal presets");
        menu.setTooltip("Load a factory sound into the current comparison side");
        menu.setTextWhenNothingSelected("Pedal presets");
        menu.onChange=[this] {
            int id=menu.getSelectedId();
            if(id<=0 || id>int(patches.size())+1) return;
            menu.setSelectedId(0,juce::dontSendNotification);
            const auto label=id==1?juce::String("Factory default"):juce::String(patches[size_t(id-2)].name);
            auto v=values();
            for(size_t i=0;i<v.size();++i) v[i]=owner.controls[i]->factory;
            if(id>1) for(auto& [key,x]:patches[size_t(id-2)].changes)
                for(size_t i=0;i<v.size();++i) {
                    auto& p=owner.controls[i]->param;
                    if(p.id==key) {
                        // Repeat Rate in factory patches always uses the short range.
                        v[i]=owner.panelType==T::bucketDelay && key=="Repeat Rate" ?
                            (x-20)/280 : p.fromNumber(x);
                    }
                }
            apply(v);
            menu.setTextWhenNothingSelected(label);
            lastPatch=values();
        };
    }
    rigx::PedalMonitor* monitor() const {
        return owner.graph.pedalMonitor(owner.index);
    }
    std::vector<float> values() const {
        std::vector<float> v;
        for(const auto& c:owner.controls) v.push_back(c->param.read());
        return v;
    }
    void apply(const std::vector<float>& v) {
        if(v.size()!=owner.controls.size() || owner.graph.hostedEffect(owner.index)!=owner.bound) return;
        bool started=false;
        for(size_t i=0;i<v.size();++i) {
            auto& d=*owner.controls[i];
            auto& p=d.param;
            if(!p.write || !std::isfinite(v[i]) || std::abs(p.read()-v[i])<.000001f) continue;
            if(!owner.bound && (p.id=="phrase" || p.id=="capture" || p.id=="gesture" ||
               p.id=="learn" || p.id=="tap" || p.id=="quality" || p.id=="engine" || p.id=="Interface")) continue;
            if(!started && owner.beforeEdit) owner.beforeEdit();
            started=true;
            d.change(juce::jlimit(0.f,1.f,v[i]),true);
        }
    }
    void buttons(bool sideB) {
        a.setToggleState(!sideB,juce::dontSendNotification);
        b.setToggleState(sideB,juce::dontSendNotification);
        copy.setButtonText(sideB?"B > A":"A > B");
    }
    void compare(bool sideB) {
        auto* m=monitor();
        if(!m || sideB==m->sideB) return;
        auto v=values();
        auto other=std::move(m->alternate);
        m->alternate=std::move(v);
        m->sideB=sideB;
        buttons(sideB);
        if(!other.empty()) apply(other);
    }
    void attach() {
        auto* m=monitor();
        if(!m || owner.controls.empty()) return;
        bars.fill(0); targets.fill(0);
        reduction=0;
        buttons(m->sideB);
        patches=rigx::pedalPresets(owner.panelType);
        lastPatch.clear();
        menu.setTextWhenNothingSelected("Pedal presets");
        menu.clear(juce::dontSendNotification);
        menu.addItem("Factory default",1);
        int id=2;
        for(auto& p:patches) menu.addItem(p.name,id++);
        menu.setVisible(!owner.bound);
        showGR=owner.panelType==T::gate || owner.panelType==T::squeeze || owner.panelType==T::ceiling ||
               owner.panelType==T::bigSqueeze || owner.panelType==T::silence;
        setVisible(true);
        resized();
    }
    void update() {
        auto* m=monitor();
        if(!m || !isVisible()) return;
        for(size_t i=0;i<lastPatch.size();++i)
            if(std::abs(lastPatch[i]-owner.controls[i]->param.read())>.00001f) {
                lastPatch.clear();
                menu.setTextWhenNothingSelected("Pedal presets");
                break;
            }
        bool bypass=owner.graph.getSlot(owner.index)->bypassed;
        auto& s=owner.graph.effects[owner.index].spatial;
        float db=0;
        if(showGR && !bypass) {
            if(owner.panelType==T::gate) db=owner.graph.gates[owner.index].reductionDb.load();
            else if(owner.panelType==T::bigSqueeze)
                for(auto& x:s.bandReduction) db=std::max(db,x.load());
            else db=owner.panelType==T::silence?s.suppressionDb.load():s.reduction.load();
        }
        reduction=std::max(db,reduction-1.2f);
        if(bypass) reduction=0;
        const int state=m->state.load(std::memory_order_acquire);
        if(state==rigx::PedalMonitor::ready && !bypass && m->rate>0)
            { spectrumRate=m->rate; targets=analyzer.measure(*m); }
        else
            for(auto& x:targets) x=std::max(0.f,x-.025f);
        for(size_t i=0;i<bars.size();++i)
            bars[i]=std::lerp(bars[i],targets[i],targets[i]>bars[i]?.72f:.24f);
        if(state!=rigx::PedalMonitor::collecting)
            m->state.store(bypass?rigx::PedalMonitor::idle:rigx::PedalMonitor::collecting,std::memory_order_release);
        repaint();
    }
    void resized() override {
        auto row=getLocalBounds().reduced(4,4);
        a.setBounds(row.removeFromLeft(34)); row.removeFromLeft(3);
        b.setBounds(row.removeFromLeft(34)); row.removeFromLeft(5);
        copy.setBounds(row.removeFromLeft(64)); row.removeFromLeft(10);
        if(menu.isVisible()) menu.setBounds(row.removeFromLeft(162));
        meter=row.reduced(12,0);
        spectrum={};
    }
    void paint(juce::Graphics& g) override {
        auto r=meter;
        spectrum={};
        if(r.getWidth()<80) return;
        g.setFont(ui::caps(10));
        if(owner.panelType==T::sculpt) {
            g.setColour(mint);
            g.drawText("SCULPT    /    DYNAMIC EQ",r,juce::Justification::centredRight);
            return;
        }
        const bool ember=owner.panelType==T::ember && owner.controls.size()==29;
        const bool multi=ember || (owner.panelType==T::bigSqueeze && owner.controls.size()>=32);
        if(ember) {
            if(owner.controls[11]->param.read()>.5f || owner.controls[19]->param.read()>.5f || owner.controls[27]->param.read()>.5f) {
                g.setColour(gold);
                g.drawText("SOLO",r.removeFromRight(48),juce::Justification::centred);
            }
        } else if(multi) {
            auto& s=owner.graph.effects[owner.index].spatial;
            const bool delta=s.params[rigx::squeezeDelta]>=.5f;
            const bool solo=s.params[rigx::squeezeExtras+2]>=.5f || s.params[rigx::squeezeExtras+6]>=.5f ||
                            s.params[rigx::squeezeExtras+10]>=.5f;
            if(delta || solo) {
                g.setColour(gold);
                g.drawText(delta && solo?"SOLO + DELTA":delta?"DELTA":"SOLO",
                           r.removeFromRight(delta && solo?88:48),juce::Justification::centred);
            }
        } else if(showGR) {
            auto box=r.removeFromRight(142);
            g.setColour(gold);
            g.drawText("GR "+juce::String(reduction,1)+" dB",box.removeFromRight(77),juce::Justification::centredRight);
            auto bar=box.withSizeKeepingCentre(box.getWidth(),6).toFloat();
            g.setColour(rule); g.fillRoundedRectangle(bar,2);
            g.setColour(gold); g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*std::min(1.f,reduction/18)),2);
            r.removeFromRight(12);
        }
        if(r.getWidth()<100) return;
        g.setColour(muted);
        g.drawText("40 Hz",r.removeFromLeft(44),juce::Justification::centred);
        g.drawText("20k",r.removeFromRight(36),juce::Justification::centred);
        g.setColour(base); g.fillRoundedRectangle(r.toFloat(),3);
        g.setColour(mint);
        spectrum=r;
        float step=r.getWidth()/48.f;
        const float low=multi?marker(0):0, high=multi?marker(1):0;
        if(multi) {
            float start=float(r.getX());
            for(int i=0;i<3;++i) {
                float end=i==0?low:i==1?high:float(r.getRight());
                g.setColour(bandColour(i).withAlpha(.13f));
                g.fillRect(start,float(r.getY()),end-start,float(r.getHeight()));
                start=end;
            }
        }
        for(size_t i=0;i<bars.size();++i) {
            if(multi) {
                float centre=r.getX()+step*(i+.5f);
                g.setColour(bandColour(centre<low?0:centre<high?1:2));
            }
            float h=bars[i]*(r.getHeight()-3);
            g.fillRect(r.getX()+step*i,r.getBottom()-1-h,std::max(.75f,step-1),h);
        }
        for(int hz:{100,1000,10000}) {
            int x=r.getX()+juce::roundToInt(r.getWidth()*std::log(hz/40.f)/std::log(500.f));
            g.setColour(juce::Colours::white.withAlpha(.35f));
            g.drawVerticalLine(x,float(r.getY()),float(r.getBottom()));
            if(!multi && r.getWidth()>270) {
                juce::Rectangle<int> label(x-14,r.getY(),28,13);
                g.setColour(base.withAlpha(.78f));
                g.fillRoundedRectangle(label.toFloat(),2);
                g.setColour(text);
                g.drawText(hz==100?"100":hz==1000?"1k":"10k",label,juce::Justification::centred);
            }
        }
        if(multi) for(int i=0;i<2;++i) {
            int x=juce::roundToInt(marker(i));
            g.setColour(juce::Colours::white);
            g.drawVerticalLine(x,float(r.getY()),float(r.getBottom()));
            g.fillEllipse(float(x-3),float(r.getY()),6.f,6.f);
            if(r.getWidth()>245 || i==draggingSplit) {
                int start=i==0?x+3:x-61;
                if(high-low<124) start=i==0?x-61:x+3;
                auto label=juce::Rectangle<int>(std::clamp(start,r.getX(),r.getRight()-58),r.getY()+2,58,14);
                g.setColour(base.withAlpha(.85f)); g.fillRoundedRectangle(label.toFloat(),2);
                g.setColour(text);
                g.drawText(juce::String(juce::roundToInt(splitHz(i)))+" Hz",label,juce::Justification::centred);
            }
        }
    }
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

    int band=0;
    bool nodeDrag=false, listening=false;
    juce::Rectangle<float> plot;
    bool sculpt() const { return owner.panelType==rigx::BuiltInType::sculpt && owner.controls.size()==68; }
    float read(int i) const { return owner.controls[i]->param.read(); }
    float units(int i) const { return rigx::spatialControls[rigx::sculptStart+i].value(read(i),false); }
    auto& state() const { return owner.graph.effects[owner.index].spatial; }
    juce::Point<float> node(int i) const {
        return {plot.getX()+plot.getWidth()*read(8*i),plot.getBottom()-plot.getHeight()*read(8*i+1)};
    }
    void layoutSculpt() {
        const int w=getWidth(), h=getHeight();
        plot={38.f,38.f,float(w-72),float(h-162)};
        for(int j=0;j<68;++j) {
            auto& d=*owner.controls[j];
            const int cell=j<64?j%8:j-56;
            d.setVisible(j>=64 || j/8==band);
            if(d.isVisible()) d.setBounds(cell*w/12,h-96,w/12,92);
        }
        repaint();
    }
    void finishNode() {
        if(listening) state().audition=0;
        if(nodeDrag && sculpt()) for(int j:{0,1}) owner.controls[8*band+j]->slider.onDragEnd();
        listening=nodeDrag=false;
    }
    void mouseDown(const juce::MouseEvent& e) override {
        if(!sculpt()) return;
        if(e.y<26 && e.x>=6 && e.x<246) {
            band=(e.x-6)/30;
            layoutSculpt();
            return;
        }
        if(!plot.expanded(12).contains(e.position)) return;
        float best=14;
        int hit=-1;
        for(int i=0;i<8;++i) {
            float dist=node(i).getDistanceFrom(e.position);
            if(dist<best || (dist==best && i==band)) { best=dist; hit=i; }
        }
        if(hit<0) return;
        band=hit;
        layoutSculpt();
        if(e.mods.isRightButtonDown()) {
            listening=true;
            state().audition=band+1;
        }
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        if(!sculpt() || !plot.expanded(12).contains(e.getMouseDownPosition().toFloat()) ||
           (node(band).getDistanceFrom(e.getMouseDownPosition().toFloat())>14 && !nodeDrag)) return;
        if(!nodeDrag) {
            nodeDrag=true;
            if(owner.beforeEdit) owner.beforeEdit();
            for(int i:{0,1}) owner.controls[band*8+i]->slider.onDragStart();
        }
        const float x=(e.position.x-plot.getX())/plot.getWidth();
        const float y=(plot.getBottom()-e.position.y)/plot.getHeight();
        owner.controls[band*8]->change(std::clamp(x,0.f,1.f),true);
        if(!listening) owner.controls[band*8+1]->change(std::clamp(y,0.f,1.f),true);
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override { finishNode(); }
    void paintSculpt(juce::Graphics& g) {
        g.fillAll(base);
        g.setFont(ui::caps(11));
        const int solo=listening?band+1:juce::roundToInt(units(67));
        for(int i=0;i<8;++i) {
            juce::Rectangle<int> tab(6+i*30,2,27,21);
            g.setColour(i==band?mint:control);
            g.fillRoundedRectangle(tab.toFloat(),4);
            g.setColour(i==band?base:text);
            g.drawText(juce::String(i+1),tab,juce::Justification::centred);
        }
        g.setColour(text);
        g.drawText("DRAG  Hz / dB     RIGHT-HOLD  Listen",254,0,255,25,juce::Justification::centredLeft);
        g.setColour(solo?gold:mint);
        const auto label=solo?"SOLO "+juce::String(solo):"BAND "+juce::String(band+1);
        g.drawText(label+"    CUT "+juce::String(state().sculptCut[band].load(),1)+" dB    AUTO "+
                   juce::String(state().sculptTrim.load(),1)+" dB",500,0,getWidth()-510,25,juce::Justification::centredRight);
        g.setColour(panel);
        g.fillRect(plot);
        const float dx=plot.getWidth()/48;
        g.setColour(mint.withAlpha(.19f));
        for(int i=0;i<48;++i) {
            float h=owner.tools->bars[i]*plot.getHeight();
            g.fillRect(plot.getX()+dx*i,plot.getBottom()-h,dx-1,h);
        }
        g.setColour(muted);
        for(int f:{40,100,250,500,1000,2000,5000,10000,20000}) {
            int x=juce::roundToInt(plot.getX()+plot.getWidth()*std::log(f/40.f)/std::log(500.f));
            g.setColour(rule); g.drawVerticalLine(x,plot.getY(),plot.getBottom());
            g.setColour(muted);
            g.drawText(f<1000?juce::String(f):juce::String(f/1000)+"k",x-22,int(plot.getBottom())+10,44,16,juce::Justification::centred);
        }
        for(int db:{-12,-6,0,6,12}) {
            int y=int(plot.getCentreY()-db*plot.getHeight()/30);
            g.setColour(db?rule:muted);
            g.drawHorizontalLine(y,plot.getX(),plot.getRight());
            g.setColour(muted);
            g.drawText(juce::String(db),0,y-7,24,14,juce::Justification::centredRight);
        }
        // SVF bell magnitude with the same bilinear frequency mapping as the audio path.
        const double rate=owner.tools->spectrumRate;
        auto warp=[&](double f){ return std::tan(juce::MathConstants<double>::pi*std::min(.47,f/rate)); };
        double centre[8],q[8],gain2[8];
        for(int i=0;i<8;++i) {
            centre[i]=warp(units(8*i)); q[i]=units(8*i+2);
            gain2[i]=std::pow(10.,(units(8*i+1)-state().sculptCut[i].load())/10.);
        }
        const double hp=warp(units(64)),lp=warp(units(65));
        juce::Path curve;
        for(int i=0;i<=512;++i) {
            double w=warp(40*std::pow(500.,i/512.));
            double magnitudeSquared=1;
            if(read(64)>0) magnitudeSquared/=1+std::pow(hp/w,4);
            if(read(65)<1) magnitudeSquared/=1+std::pow(w/lp,4);
            for(int j=0;j<8;++j) {
                double d=q[j]*(w/centre[j]-centre[j]/w);
                magnitudeSquared*=(d*d+gain2[j])/(d*d+1);
            }
            float x=plot.getX()+plot.getWidth()*i/512.f;
            float y=plot.getCentreY()-plot.getHeight()*float(std::clamp(std::log10(magnitudeSquared)/3.,-.5,.5));
            if(i==0) curve.startNewSubPath(x,y); else curve.lineTo(x,y);
        }
        g.setColour(mint); g.strokePath(curve,juce::PathStrokeType(2));
        for(int j=1;j<=8;++j) {
            int i=(band+j)%8;
            auto p=node(i);
            auto circle=juce::Rectangle<float>(20,20).withCentre(p);
            g.setColour(i==band?gold:read(8*i+3)>.5f?mint:text);
            g.fillEllipse(circle);
            g.setColour(base);
            g.drawText(juce::String(i+1),circle.toNearestInt(),juce::Justification::centred);
        }
    }
    juce::Rectangle<int> plate, plaque;
    void moved() override
    {
        if(!plaque.isEmpty()) repaint(plaque);
    }
    void paint(juce::Graphics& g) override
    {
        if (owner.controls.empty()) return;
        if(sculpt()) { paintSculpt(g); return; }
        const auto p = plate.toFloat();
        const auto enamel = owner.swatch;
        const auto ink = enamel.interpolatedWith(text, 0.65f);
        g.setColour(base);
        g.fillRoundedRectangle(p.translated(0, 3), 9);
        g.setGradientFill(juce::ColourGradient(control.interpolatedWith(enamel, 0.35f), 0, p.getY(),
                                               base.interpolatedWith(enamel, 0.12f), 0, p.getBottom(), false));
        g.fillRoundedRectangle(p, 8);
        juce::ColourGradient edgeLight(juce::Colours::white.withAlpha(.22f),0,p.getY(),
                                       juce::Colours::black.withAlpha(.52f),0,p.getBottom(),false);
        edgeLight.addColour(.03,juce::Colours::white.withAlpha(.02f));
        edgeLight.addColour(.96,juce::Colours::transparentBlack);
        g.setGradientFill(edgeLight);
        g.drawRoundedRectangle(p.reduced(2.f),6,2.2f);
        g.setColour(ink.withAlpha(0.42f));
        g.drawRoundedRectangle(p.reduced(0.5f), 8, 1);
        for (int x : {plate.getX()+10, plate.getRight()-10})
            for (int y : {plate.getY()+10, plate.getBottom()-10})
            {
                const auto head=juce::Rectangle<float>(7,7).withCentre({float(x),float(y)});
                g.setColour(base);
                g.fillEllipse(head.expanded(1));
                g.setGradientFill(juce::ColourGradient(ink,head.getX(),head.getY(),rule,head.getX(),head.getBottom(),false));
                g.fillEllipse(head);
                g.setColour(base);
                const float tilt=x==plate.getX()+10?1.5f:-1.5f;
                g.drawLine(float(x)-2,float(y)+tilt,float(x)+2,float(y)-tilt,1.3f);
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
            auto face=*style;
            if(owner.panelType==T::silence)
                face.function=owner.graph.effects[owner.index].spatial.hush?"HUSH Live":"Spectral denoise";
            instrument=ui::nameplate(g,face,visible,meter?68:0);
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
                float db=selected->bypassed?0.f:state.bandReduction[i].load();
                const size_t extra=rigx::squeezeExtras+4*i;
                const bool bypass=state.params[extra+3]>=.5f;
                const bool solo=state.params[extra+2]>=.5f;
                g.setColour(juce::Colours::white);
                if(solo) g.setColour(gold);
                g.drawText(juce::String(names[i])+(solo?" S":""),row.removeFromLeft(36),juce::Justification::centredLeft);
                g.setColour(db<0 ? mint : text);
                auto readout=(db<0?juce::String("+"):juce::String())+juce::String(db==0?0.f:-db,1)+" dB";
                g.drawText(bypass?"BYP":readout,row.removeFromRight(49),juce::Justification::centredRight);
                auto bar=row.reduced(1,6).toFloat();
                g.setColour(rule);
                g.fillRoundedRectangle(bar,2);
                g.setColour(i==0?gold:i==1?mint:juce::Colour(0xff96bcff));
                g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*std::min(1.f,std::abs(db)/18)),2);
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
            if(group.area.isEmpty()) continue;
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
    tools=std::make_unique<Tools>(*this);
    addChildComponent(*tools);
    calibration=std::make_unique<CalibrationPanel>(graph);
    calibration->beforeEdit=[this]{ if(beforeEdit) beforeEdit(); };
    addChildComponent(*calibration);
    addAndMakeVisible(viewport);
    addChildComponent(findBlock);
    findBlock.setTooltip("Open the library and search for a block for this slot");
    findBlock.setColour(juce::TextButton::buttonOnColourId, ui::studio::champagne);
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
    findBlock.setVisible(false);
    closeNative();
    strip->finishNode();
    tools->finishDrag();
    tools->setVisible(false);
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
    strip->band=0;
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
    findBlock.setVisible(slot && !loaded && !slot->unavailable.isObject());
    if(loaded && type==T::nam && !slot->unavailable.isObject()) calibration->attach(i);
    const auto theme = bound ? bound->descriptor().theme : rigx::isSpatial(type) ? juce::String("reverb_slate") : juce::String();

    badge = slot ? juce::String(int(i + 1)).paddedLeft('0', 2) : juce::String("RT");
    const bool named = loaded && name.isNotEmpty();
    title = ! slot ? name.substring(0, 1) + name.substring(1).toLowerCase()
          : named ? name : juce::String(loaded ? "Unloaded block" : "Empty slot");
    category = ! slot ? juce::String("ROUTING")
             : slot->type==rigx::BuiltInType::powerAmp ? juce::String("POWER AMP")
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
    const auto defaults=rigx::RigSerializer::defaults(graph,i,type,bound);
    for (auto& binding : rigx::RigSerializer::bindings(graph, i, type, bound))
    {
        const bool duck=!bound && binding.id.startsWith("duck_");
        const auto spot = duck ? Place{"UNDERTOW",binding.label} : place(type, binding.label);
        // Routing controls are per path, so they take that path's colour.
        const int path = ! slot && binding.label.substring(1, 2) == " " ? int(binding.label[0]) - 'A' : -1;
        auto colour = juce::isPositiveAndBelow(path, int(rigx::RoutingPlan::maxPaths))
                                ? ui::tint(rigx::SignalPath(path < 2 ? path + 1 : path + 2))
                                : swatch.interpolatedWith(text, 0.42f);
        if(type==T::bigSqueeze || type==T::ember) {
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
        if(duck) colour=mint;
        auto group = std::find_if(groups.begin(), groups.end(), [&](const Group& g) { return g.name == spot.section; });
        if (group == groups.end())
            group = groups.insert(group, { spot.section, {}, {} });
        controls.push_back(std::make_unique<Dial>(*this, std::move(binding), spot.label, colour));
        controls.back()->factory=defaults.at(controls.size()-1);
        if (controls.back()->slider.isRotary())
            controls.back()->slider.getProperties().set("rigxDefault",controls.back()->factory);
        group->dials.push_back(controls.back().get());
        strip->addAndMakeVisible(*controls.back());
    }
    if(loaded && !slot->unavailable.isObject()) tools->attach();
    if(type==T::silence && !groups.empty() && groups.back().name=="Engine")
        std::rotate(groups.begin(),groups.end()-1,groups.end());
    if(type==T::bigSqueeze && groups.size()==5) {
        // Keep both crossover knobs, Mix, Output and Delta together above the bands.
        std::rotate(groups.begin()+1,groups.end()-1,groups.end());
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
    if(tools->isVisible()) tools->update();
    if(strip->sculpt()) strip->repaint();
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
    if(tools->isVisible()) tools->setBounds(r.removeFromTop(36).reduced(ui::margin,0));
    if(calibration->isVisible()) calibration->setBounds(r.removeFromTop(60));
    viewport.setBounds(r.reduced(8, 4));
    findBlock.setBounds(viewport.getBounds().withSizeKeepingCentre(154, 32).translated(0, 32));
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

    if(strip->sculpt()) {
        strip->setSize(std::max(996,room-12),std::max(270,available-12));
        strip->layoutSculpt();
        return;
    }
    if(panelType==rigx::BuiltInType::silence)
        for(auto& group:groups) if(group.name=="HUSH Live")
            for(auto* d:group.dials) d->setVisible(graph.effects[index].spatial.hush);
    if(panelType==rigx::BuiltInType::halo) {
        const int effect=juce::roundToInt(4.f*graph.effects[index].spatial.params[rigx::haloStart].load());
        for(auto& dial:controls) {
            const auto& id=dial->param.id;
            if(id=="vibe") dial->setVisible(effect==3);
            if(id=="cross") dial->setVisible(effect==2);
            if(id=="pan") dial->setVisible(effect==4);
        }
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
        if(!bound && dial.param.id.startsWith("duck_")) return juce::jlimit(76,104,(usable-16)/6);
        if(panelType==rigx::BuiltInType::timber)
            return dial.param.type=="selector"?166:juce::jlimit(78,106,(usable-214)/8);
        if(panelType==rigx::BuiltInType::ember)
            return dial.param.type=="toggle"?60:dial.param.type=="selector"?132:juce::jlimit(74,104,(usable-268)/5);
        if(panelType==rigx::BuiltInType::bigSqueeze)
            return dial.param.type=="toggle"?62:juce::jlimit(72,100,(usable-202)/6);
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
            if(!group.dials.empty() && !group.dials.front()->isVisible()) { group.area={}; continue; }
            int w = 2 * groupPad;
            for (auto* dial : group.dials) if(dial->isVisible()) w += cellWidth(*dial);
            if (x && x + w > usable) { x = 0; ++rows; }
            group.area = {x, rows - 1, w, 0};
            x += w;
            widest = std::max(widest, x);
        }
    }
    const int heading = bound ? 0 : captionHeight;
    // Keep the first bank and its values visible at the minimum window height.
    const int pitch = panelType==rigx::BuiltInType::bigSqueeze
        ? juce::jlimit(100,128,(available-20)/2)
        : juce::jlimit((rail ? 79 : 96) + heading, 152 + heading, (available - 24) / rows);
    const int height = rows * pitch + 24;
    const int rowInset = available<125 && rail ? 6 : 10;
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
        for (auto& group : groups) if(group.area.getWidth()>0) widths[size_t(group.area.getY())] = group.area.getRight();
        for (auto& group : groups)
        {
            if(group.area.getWidth()==0) continue;
            const int row = group.area.getY();
            group.area.setPosition(origin + (widest - widths[size_t(row)]) / 2 + group.area.getX(),
                                   top + rowInset + row * pitch);
            group.area.setHeight(pitch);
            int x = group.area.getX() + groupPad;
            for (auto* dial : group.dials)
            {
                if(!dial->isVisible()) continue;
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
        if(s.hush) {
            chip("HUSH LIVE",mint);
            if(s.params[rigx::hushStart+3]>=.5f) chip("DELTA",gold);
        }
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
        if (findBlock.isVisible())
        {
            g.setColour(text);
            g.setFont(ui::font(20, true));
            g.drawText("Add a block to slot " + badge, area.withSizeKeepingCentre(area.getWidth(), 26).translated(0,-34),
                       juce::Justification::centred);
            g.setColour(ui::studio::label);
            g.setFont(ui::font(14));
            g.drawText("Double-click a block in the library or drag it onto the signal chain.",
                       area.withSizeKeepingCentre(area.getWidth(), 20).translated(0,-7), juce::Justification::centred);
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
