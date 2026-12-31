#pragma once
#include "RigTemplates.h"
#include "CustomLookAndFeel.h"

// All changes are explicit. Visiting a page never applies device or rig defaults.
class StudioSettings final : public juce::Component
{
public:
    juce::TextButton devices{"Audio / MIDI devices"}, folder{"Choose folder"}, paths{"Plugin folders"},
                     scan{"Scan FX"}, omni{"Omni"}, mapping{"Global map"};
    juce::ComboBox input;
    std::function<void()> dismissed;
    bool standalone=false;
    juce::String deviceName, rate, location, scanStatus;
    float left=-60, right=-60;
    bool muted=false;

    StudioSettings()
    {
        setName("Studio settings");
        setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        setAlwaysOnTop(true);
        for (auto* b : {&devices,&folder,&paths,&scan,&omni,&mapping,&back,&next,&close,&guide})
            addAndMakeVisible(*b);
        for (int i=0; i<tabCount; ++i)
        {
            auto& tab=tabs[i];
            tab.setButtonText(juce::StringArray{"01   Audio & MIDI","02   Guitar input","03   Library","Keyboard","About"}[i]);
            tab.setName(tab.getButtonText());
            ui::setLook(tab,ui::Look::workspace);
            tab.setColour(juce::TextButton::buttonOnColourId,ui::studio::champagne);
            tab.onClick=[this,i]{select(i);};
            addAndMakeVisible(tab);
            if (i<3) input.addItem(rigx::templates::names[i],i+1);
        }
        tabs[4].setHelpText("RigX version " RIGX_VERSION_STRING);
        tabs[3].setHelpText("Signal chain arrows select slots, B bypasses, Enter opens Library on empty slots. "
            "On knobs use arrows, Enter to type and Control Home to reset. On the divider use Up, Down or Home.");
        input.setName("Rig input");
        addAndMakeVisible(input);
        next.setColour(juce::TextButton::buttonColourId,palette::gold);
        next.setColour(juce::TextButton::textColourOffId,palette::base);
        back.onClick=[this]{select(page-1);};
        next.onClick=[this]{if (page==2) dismissed(); else select(page+1);};
        close.onClick=[this]{dismissed();};
        guide.onClick=[this]{open(true);};
    }
    void open(bool setup)
    {
        guided=setup;
        tabs[3].setVisible(!guided);
        tabs[4].setVisible(!guided);
        resized();
        setVisible(true);
        toFront(false);
        select(0);
        if (isShowing()) tabs[0].grabKeyboardFocus();
    }
    bool keyPressed(const juce::KeyPress& key) override
    {
        if (key!=juce::KeyPress::escapeKey) return false;
        dismissed();
        return true;
    }
    void resized() override
    {
        auto card=getLocalBounds().withSizeKeepingCentre(720,500);
        x=card.getX()+32; y=card.getY();
        constexpr int widths[tabCount]={164,164,120,112,100};
        int tabX=x;
        for (int i=0;i<(guided?3:tabCount);++i)
        {
            const int width=guided?220:widths[i];
            tabs[i].setBounds(tabX,y+76,width-4,38);
            tabX+=width;
        }
        close.setBounds(x+536,y+24,120,32);
        devices.setBounds(x,y+247,204,34);
        omni.setBounds(x,y+351,108,34);
        mapping.setBounds(x+116,y+351,140,34);
        input.setBounds(x,y+332,290,36);
        folder.setBounds(x,y+246,164,34);
        paths.setBounds(x,y+353,164,34);
        scan.setBounds(x+174,y+353,116,34);
        guide.setBounds(x,y+440,168,36);
        back.setBounds(x+368,y+440,120,36);
        next.setBounds(x+496,y+440,160,36);
    }
    void refreshDisplay(bool signalChanged,bool audioChanged,bool folderChanged)
    {
        if (page==1 && signalChanged) repaint(x,y+208,656,106);
        if (page==0 && audioChanged) repaint(x,y+204,656,34);
        if (page==2 && folderChanged) repaint(x,y+204,656,34);
    }
    void paint(juce::Graphics& g) override
    {
        using namespace palette;
        g.fillAll(juce::Colours::black.withAlpha(.68f));
        auto card=getLocalBounds().withSizeKeepingCentre(720,500).toFloat();
        g.setColour(panel); g.fillRoundedRectangle(card,10);
        g.setColour(rule); g.drawRoundedRectangle(card,10,1);
        for (int row:{116,423}) g.fillRect(x,y+row,656,1);
        auto line=[&](int row,juce::String s,float size=16,bool bold=false,juce::Colour col=ui::studio::label)
        {
            g.setColour(col); g.setFont(ui::font(size,bold));
            g.drawText(s,x,y+row,656,26,juce::Justification::centredLeft,true);
        };
        line(27,guided?"Welcome to RigX":"Studio settings",26,true,text);
        if (page==0)
        {
            line(138,standalone?"Connect your interface":"Set up your DAW track",22,true,text);
            line(172,standalone?"Lower your output first. Choose your interface, buffer and MIDI inputs below."
                               :"Choose your interface in the DAW. Arm the guitar track and enable monitoring.");
            line(207,deviceName+"    /    "+rate,16,true,ui::studio::champagne);
            if (!standalone) line(249,"Route MIDI to this track in your host to use a foot controller.");
            line(289,"MIDI LEARN",13,true,ui::studio::champagne);
            line(315,"Omni learns on every channel. Global map keeps assignments across rig loads in this editor.");
            line(390,"Use MIDI Learn in the footer to assign a control.");
        }
        if (page==1)
        {
            line(138,"Play a few strong chords",22,true,text);
            line(169,"Connect to the instrument input. Watch which channel responds before choosing a source.");
            int i=0;
            for (float db:{left,right})
            {
                int top=y+213+34*i;
                g.setColour(text); g.setFont(ui::font(14,true));
                g.drawText(i?"R  /  2":"L  /  1",x,top,60,20,juce::Justification::centredLeft);
                g.setColour(base); g.fillRect(x+64,top+4,486,12);
                g.setColour(db>=-1?alert:db>=-12?gold:mint);
                g.fillRect(x+64,top+4,juce::roundToInt(486.f*juce::jlimit(0.f,1.f,(db+60)/60)),12);
                g.drawText(db<=-60?"-- dBFS":juce::String(db,1)+" dBFS",x+552,top,104,20,juce::Justification::centredRight);
                ++i;
            }
            float peak=std::max(left,right);
            line(282,muted?"Input muted. Lower the output before unmuting the interface or RigX.":
                peak>=-1?"Near clipping. Lower the gain on your interface.":
                peak<=-60?"No signal detected. Check your cable, input and monitoring.":"Signal detected. Leave headroom for louder playing.",
                16,true,muted||peak>=-1?gold:peak<=-60?ui::studio::label:mint);
            line(378,"Input selection changes this rig immediately. Use Undo to restore the previous source.");
        }
        if (page==4)
        {
            line(152,"RigX",26,true,text);
            line(190,"Your tone. Your gear. Your rules.");
            line(248,"Version " RIGX_VERSION_STRING,20,true,ui::studio::champagne);
            line(282,standalone?"Standalone":"VST3");
        }
        if (page==3)
        {
            line(138,"Keyboard controls",22,true,text);
            line(170,"Tab and Shift + Tab move focus. Escape closes this panel or cancels a value edit.");
            line(204,"SIGNAL CHAIN",13,true,ui::studio::champagne);
            line(230,"Left / Right move between slots. Home / End jump to the first or last slot.");
            line(258,"B toggles bypass. Enter on an empty slot opens Library search.");
            line(297,"PROCESSORS AND LAYOUT",13,true,ui::studio::champagne);
            line(323,"On a knob or fader, use arrows to adjust, Enter to type and Ctrl + Home to reset.");
            line(351,"On the panel divider, use Up / Down to resize and Home to restore automatic sizing.");
            line(379,"In Library search, Enter moves to the first result. Enter again loads it.");
        }
        if (page==2)
        {
            line(138,"Bring in your gear",22,true,text);
            line(170,"Choose a folder for rigs, NAM captures and cabinet impulse responses.");
            line(206,location,16,true,ui::studio::champagne);
            line(292,"EXTERNAL EFFECTS   /   OPTIONAL",13,true,ui::studio::champagne);
            line(319,"Add trusted plugin folders, then scan for effects. Built-in blocks work without a scan.");
            line(391,scanStatus,14,true,mint);
        }
    }
private:
    void select(int index)
    {
        page=juce::jlimit(0,guided?2:tabCount-1,index);
        setTitle((guided?juce::String("Setup, "):juce::String("Settings, "))+tabs[page].getButtonText());
        for (int i=0;i<tabCount;++i) tabs[i].setToggleState(i==page,juce::dontSendNotification);
        devices.setVisible(page==0 && standalone);
        omni.setVisible(page==0); mapping.setVisible(page==0);
        input.setVisible(page==1);
        for (auto* b:{&folder,&paths,&scan}) b->setVisible(page==2);
        guide.setVisible(!guided); back.setVisible(guided && page>0);
        next.setVisible(guided);
        next.setButtonText(page==2?"Finish setup":"Continue");
        close.setButtonText(guided?"Skip setup":"Close");
        repaint();
    }
    static constexpr int tabCount=5;
    juce::TextButton tabs[tabCount], back{"Back"}, next{"Continue"}, close{"Close"}, guide{"Run setup"};
    int page=0,x=0,y=0;
    bool guided=false;
};
