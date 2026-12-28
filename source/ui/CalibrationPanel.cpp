#include "CalibrationPanel.h"
#include "CustomLookAndFeel.h"
#include "InterfaceProfiles.h"

using namespace palette;
CalibrationPanel::CalibrationPanel(rigx::GraphEngine& g):graph(g) {
    choices.push_back({"","Interface profile  /  Manual",12});
    choices.push_back({"default","RigX default",12});
    const auto data=juce::JSON::parse(juce::String::fromUTF8(InterfaceProfiles::interface_profiles_json,
                                                            InterfaceProfiles::interface_profiles_jsonSize));
    if(auto* list=data["profiles"].getArray())
        for(const auto& entry:*list)
            choices.push_back({entry["id"].toString(),entry["name"].toString(),float(entry["dbu"])});
    profile.setName("Interface profile");
    profile.setTooltip("Instrument input at minimum gain. For other settings use Manual and the Interface knob.");
    for(size_t j=0;j<choices.size();++j) {
        auto& e=choices[j];
        profile.addItem(e.name+(j?"   +"+juce::String(e.dbu,1)+" dBu":juce::String()),int(j+1));
    }
    profile.onChange=[this] {
        int i=profile.getSelectedItemIndex();
        if(i<0 || !isVisible()) return;
        auto& m=graph.models[index];
        if(beforeEdit) beforeEdit();
        m.profileId=choices[size_t(i)].id;
        if(i) m.interfaceDbu=choices[size_t(i)].dbu;
        sync();
    };
    check.setName("Input peak check");
    check.setTooltip("Play hard for ten seconds. Checks both dry inputs before the rig.");
    check.onClick=[this] {
        if(measuring) graph.inputCheck.cancel();
        else graph.inputCheck.start();
        measuring=!measuring;
        finished=false;
        progress=0;
        sync();
    };
    info.setFont(ui::font(12.5f));
    peak.setFont(ui::font(12.5f,true));
    peak.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(profile); addAndMakeVisible(check);
    addAndMakeVisible(info); addAndMakeVisible(peak);
}
void CalibrationPanel::attach(size_t slot) {
    index=slot;
    setVisible(true);
    sync();
}
void CalibrationPanel::detach() {
    if(measuring) graph.inputCheck.cancel();
    measuring=finished=false;
    progress=0;
    setVisible(false);
}
void CalibrationPanel::sync() {
    if(!isVisible()) return;
    auto& m=graph.models[index];
    int id=1;
    for(size_t j=1;j<choices.size();++j)
        if(choices[j].id==m.profileId && std::abs(m.interfaceDbu.load()-choices[j].dbu)<.001f)
            id=int(j)+1;
    if(!profile.isPopupActive()) profile.setSelectedId(id,juce::dontSendNotification);
    if(measuring || finished) updateResult();
    else {
        peak.setColour(juce::Label::textColourId,mint);
        peak.setText(juce::String(m.interfaceDbu.load(),1)+" dBu  /  NAM "+juce::String(m.captureDbu.load(),1)+" dBu",juce::dontSendNotification);
        info.setText("Select your interface. Use Hi-Z at minimum gain and turn up your guitar volume.",juce::dontSendNotification);
    }
    profile.setEnabled(!measuring);
    check.setButtonText(measuring?"Cancel":finished?"Check again":"Check 10 s");
    repaint();
}
void CalibrationPanel::updateResult() {
    auto result=graph.inputCheck.result();
    progress=result.tenths*.01f;
    float max=std::max(result.left,result.right);
    float db=juce::Decibels::gainToDecibels(max,-100.f);
    auto value=max>0?juce::String(db,1)+" dBFS":juce::String("No signal");
    peak.setText((result.done()?juce::String() : juce::String((100-result.tenths)*.1,1)+" s    ")+value,
                 juce::dontSendNotification);
    peak.setColour(juce::Label::textColourId,max>=1?alert:db>-3 || db<-36?gold:mint);
    juce::String message="Play your loudest chords and single notes. Keep the interface gain fixed.";
    if(result.done()) {
        measuring=false; finished=true;
        if(max==0) message="No input. Check the cable, input selection and guitar volume, then retry.";
        else if(max>=1) message="Full scale reached. Lower hardware gain or use a pad, then recheck the dBu setting.";
        else if(db>-3) message="Little headroom. Check the interface clip light on hard attacks.";
        else if(db<-36) message="Weak input. Check guitar volume, cable and Hi-Z mode before adding gain.";
        else if(std::min(result.left,result.right)==0)
            message="One input only. NAM averages L/R. Route the guitar to both channels for full level.";
        else message="Good headroom. Keep this gain setting. The check has left your calibration unchanged.";
    } else if(!result.tenths) message="Waiting for audio. Enable monitoring or start DAW playback, then play hard.";
    info.setText(message,juce::dontSendNotification);
}
void CalibrationPanel::resized() {
    auto bounds=getLocalBounds().reduced(12,3);
    auto row=bounds.removeFromTop(29);
    check.setBounds(row.removeFromRight(106));
    profile.setBounds(row.removeFromLeft(std::min(340,row.getWidth()-165)));
    peak.setBounds(row);
    info.setBounds(bounds);
}
void CalibrationPanel::paint(juce::Graphics& g) {
    g.setColour(rule); g.fillRect(0,getHeight()-2,getWidth(),2);
    g.setColour(mint); g.fillRect(0,getHeight()-2,int(getWidth()*progress),2);
}
