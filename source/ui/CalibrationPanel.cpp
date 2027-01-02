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
    outputPeak.setFont(ui::font(12.f,true));
    outputPeak.setJustificationType(juce::Justification::centredRight);
    outputPeak.setTooltip("FOUNDRY sample peak before slot bypass and downstream processing. Above 0 dBFS can drive the next stage harder.");
    addAndMakeVisible(outputPeak);
    info.setFont(ui::font(12.5f));
    peak.setFont(ui::font(12.5f,true));
    peak.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(profile); addAndMakeVisible(check);
    addAndMakeVisible(info); addAndMakeVisible(peak);
}
void CalibrationPanel::attach(size_t slot) {
    index=slot;
    heldPeak=0;
    graph.models[index].foundryPeak.exchange(0);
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
    heldPeak=std::max(heldPeak*.92f,m.foundryPeak.exchange(0,std::memory_order_relaxed));
    outputPeak.setColour(juce::Label::textColourId,heldPeak>=1?gold:mint);
    outputPeak.setText("OUT "+(heldPeak>1.e-5f?juce::String(juce::Decibels::gainToDecibels(heldPeak),1):juce::String("--"))+" dBFS",juce::dontSendNotification);
    int id=1;
    for(size_t j=1;j<choices.size();++j)
        if(choices[j].id==m.profileId && std::abs(m.interfaceDbu.load()-choices[j].dbu)<.001f)
            id=int(j)+1;
    if(!profile.isPopupActive()) profile.setSelectedId(id,juce::dontSendNotification);
    if(measuring || finished) updateResult();
    else {
        peak.setColour(juce::Label::textColourId,mint);
        using namespace rigx;
        auto number=[](float v){return juce::String(v,1);};
        const auto input=m.inputRef.load();
        const auto output=m.outputRef.load();
        const float ref=m.interfaceDbu.load();
        float pre=0,post=0;
        juce::String note;
        if(input==InputReference::manual) pre=ref-m.manualDbu.load();
        else if(input==InputReference::legacy)
            pre=juce::jlimit(-24.f,24.f,ref-12.f)+juce::jlimit(-24.f,24.f,12.f-m.captureDbu.load());
        else if(input==InputReference::metadata) {
            if(m.hasInput) pre=ref-m.captureDbu.load();
            else note="No input reference. Using unity. ";
        }
        if(output==OutputReference::calibrated) {
            if(m.hasOutput) post=m.outputDbu.load()-ref;
            else note+="No output reference. Using Raw.";
        }
        if(output==OutputReference::normalized) {
            if(m.hasLoudness) post=-18.f-m.loudnessDb.load();
            else note+="No loudness. Using Raw.";
        }
        if(std::abs(pre)>48 || std::abs(post)>48) note+=" Correction limited to 48 dB.";
        peak.setText("In "+number(juce::jlimit(-48.f,48.f,pre))+" / Out "+number(juce::jlimit(-48.f,48.f,post))+" dB",juce::dontSendNotification);
        if(note.isEmpty()) note="NAM input "+(m.hasInput?number(m.captureDbu.load())+" dBu":juce::String("n/a"))
            +"   |   Output "+(m.hasOutput?number(m.outputDbu.load())+" dBu":juce::String("n/a"))
            +"   |   Loudness "+(m.hasLoudness?number(m.loudnessDb.load())+" dB":juce::String("n/a"));
        info.setText(note,juce::dontSendNotification);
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
            message=result.left>0?"Left input only. Select Mono Left for full level on both outputs.":
                                  "Right input only. Select Mono Right for full level on both outputs.";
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
    outputPeak.setBounds(bounds.removeFromRight(114));
    info.setBounds(bounds);
}
void CalibrationPanel::paint(juce::Graphics& g) {
    g.setColour(rule); g.fillRect(0,getHeight()-2,getWidth(),2);
    g.setColour(mint); g.fillRect(0,getHeight()-2,int(getWidth()*progress),2);
}
