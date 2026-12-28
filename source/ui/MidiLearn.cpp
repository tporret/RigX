#include "MainComponent.h"

using Editor=RigXAudioProcessorEditor;

juce::String Editor::MidiLayer::target(juce::Point<int> p,juce::Rectangle<int>& box)
{
    for(int i=editor.getNumChildComponents();--i>=0;)
    {
        auto* c=editor.getChildComponent(i);
        if(c==this || !c->isVisible() || !c->getBounds().contains(p)) continue;
        for(auto* item=c->getComponentAt(c->getLocalPoint(this,p));item && item!=&editor;item=item->getParentComponent())
        {
            if(item==&editor.chainView)
            {
                int slot=editor.chainView.midiFooter(item->getLocalPoint(this,p),box);
                if(slot<0) return {};
                box=getLocalArea(item,box);
                return "bypass/"+juce::String(slot);
            }
            auto id=item->getProperties()["midiTarget"].toString();
            if(id.isNotEmpty()) {
                box=getLocalArea(item,item->getLocalBounds());
                return id;
            }
        }
        break;
    }
    return {};
}
bool Editor::MidiLayer::hitTest(int x,int y)
{
    if(editor.busy || !(editor.learn.getToggleState() || juce::ModifierKeys::getCurrentModifiersRealtime().isPopupMenu()))
        return false;
    juce::Rectangle<int> box;
    return target({x,y},box).isNotEmpty();
}
void Editor::MidiLayer::mouseDown(const juce::MouseEvent& e)
{
    juce::Rectangle<int> box;
    auto id=target(e.getPosition(),box);
    if(id.isEmpty()) return;
    if(e.mods.isPopupMenu()) editor.midiMenu(id,box);
    else editor.arm(id,box);
}
void Editor::MidiLayer::paint(juce::Graphics& g)
{
    auto b=editor.learn.getBounds().toFloat();
    g.setColour(editor.led?palette::mint:palette::muted.withAlpha(.45f));
    g.fillEllipse(b.getX()-14,b.getCentreY()-3.5f,7,7);
    if(!editor.learn.getToggleState()) return;
    for(auto r:{b,highlight.toFloat()}) if(!r.isEmpty())
    {
        g.setColour(palette::gold.withAlpha(.17f));
        g.drawRoundedRectangle(r,5,5);
        g.setColour(palette::gold);
        g.drawRoundedRectangle(r,5,1.5f);
    }
}
void Editor::arm(juce::String id,juce::Rectangle<int> box)
{
    waiting=id;
    midiLayer.highlight=box;
    learn.setToggleState(id.isNotEmpty(),juce::dontSendNotification);
    graph.midiLearn.listen(id.isNotEmpty() && id!="*");
    if(id.isNotEmpty()) message(id=="*"?"Select a control to learn.":"Waiting for MIDI   /   "+id);
    else message("MIDI Learn off");
    midiLayer.repaint();
}
void Editor::midiTick()
{
    auto& engineMidi=graph.midiLearn;
    inputMute.setToggleState(engineMidi.muted.load(),juce::dontSendNotification);
    auto old=led;
    led=engineMidi.activity.exchange(false)?5:std::max(0,led-1);
    if(bool(old)!=bool(led)) midiLayer.repaint(learn.getBounds().expanded(18,0));
    if(!engineMidi.captured()) return;
    auto before=rigx::RigSerializer::snapshot(graph);
    auto id=waiting;
    bool ok=engineMidi.commit(id,omni.getToggleState());
    arm("");
    if(ok) {
        remember(before);
        message("MIDI mapped   /   "+id);
    } else message("MIDI map full. Clear a mapping first.");
}
void Editor::midiMenu(juce::String id,juce::Rectangle<int> box)
{
    juce::PopupMenu menu;
    auto* m=graph.midiLearn.find(id);
    bool continuous=id.startsWith("param/") || id.startsWith("loop/");
    bool trigger=id=="tap" || id=="clearAll" || (id.startsWith("track/") && !id.endsWith("/mute"));
    if(m) menu.addSectionHeader(juce::String(m->type==176?"CC ":m->type==192?"PC ":"Note ")+juce::String(m->number)
                   +(m->channel?"   Ch "+juce::String(m->channel):juce::String("   Omni")));
    menu.addItem(1,"MIDI Learn");
    menu.addItem(2,"Clear MIDI Mapping",m!=nullptr);
    menu.addItem(3,"Invert",m && (continuous || m->momentary),m && m->invert);
    menu.addItem(4,"Toggle",m && !continuous && !trigger,m && !m->momentary);
    menu.addItem(5,"Momentary",m && !continuous && !trigger && m->type!=192,m && m->momentary);
    menu.addItem(6,"Omni",m && m->channel!=0,m && m->channel==0);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(box)),
        [safe=juce::Component::SafePointer<Editor>(this),id,box](int choice){
            if(!safe || !choice) return;
            if(choice==1) return safe->arm(id,box);
            auto& midi=safe->graph.midiLearn;
            if(auto* old=midi.find(id)) {
                auto next=*old;
                safe->remember(rigx::RigSerializer::snapshot(safe->graph));
                if(choice==2) midi.remove(id);
                else {
                    if(choice==3) next.invert=!next.invert;
                    if(choice==4 || choice==5) next.momentary=choice==5;
                    if(choice==6) next.channel=0;
                    midi.bind(next);
                }
                safe->arm("");
                safe->message(choice==2?"MIDI mapping cleared":"MIDI mapping updated");
            }
        });
}
