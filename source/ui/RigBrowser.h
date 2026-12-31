#pragma once
#include "PresetBrowser.h"
#include "CustomLookAndFeel.h"
#include "FaceplateArt.h"
#include "../core/RigSerializer.h"
#include "../core/RigAssets.h"

// Browsing never calls restore. Only a deliberate load reaches the editor.
class RigBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    explicit RigBrowser(PresetBrowser& source) : library(source)
    {
        setName("Preset browser");
        setTitle("Preset browser");
        setHelpText("Search by name, author, tag or note. Press Enter to load the selected rig or Escape to close.");
        setAlwaysOnTop(true);
        setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        for (auto* c:std::initializer_list<juce::Component*>{&search,&list,&author,&tags,&notes,&close,&load,&favorite,&save,&folder})
            addAndMakeVisible(c);
        int i=0;
        for (auto name:{"All rigs","Factory","Personal","Favorites"})
        {
            auto& tab=tabs[i];
            tab.setName(name);
            tab.setButtonText(name);
            ui::setLook(tab,ui::Look::workspace);
            tab.setColour(juce::TextButton::buttonOnColourId,ui::studio::champagne);
            tab.onClick=[this,i]{if (commit()) {view=i; filter();}};
            addAndMakeVisible(tab);
            ++i;
        }
        auto field=[](juce::TextEditor& e,juce::String name,juce::String hint,int limit) {
            e.setName(name);
            e.setTextToShowWhenEmpty(hint,ui::studio::label);
            e.setInputRestrictions(limit);
            e.setFont(ui::font(15));
            e.setIndents(9,6);
        };
        field(search,"Search presets","Search rigs, tags, authors or notes",128);
        field(author,"Preset author","Artist or creator",100);
        field(tags,"Preset tags","Clean, blues, neck pickup",240);
        field(notes,"Preset notes","Guitar, pickup, tuning or session notes",1500);
        notes.setMultiLine(true);
        notes.setReturnKeyStartsNewLine(true);
        search.onTextChange=[this]{if (commit()) filter();};
        search.onReturnKey=[this]{if (load.isEnabled()) load.onClick();};
        search.onEscapeKey=[this]{if (search.isEmpty()) close.onClick(); else search.clear();};
        for (auto* e:{&author,&tags,&notes})
            e->onTextChange=[this]{notice="Local edits save when you leave this rig."; repaint();};
        list.setRowHeight(48);
        list.setColour(juce::ListBox::backgroundColourId,ui::studio::well);
        list.getViewport()->setScrollBarThickness(9);
        favorite.setColour(juce::TextButton::buttonOnColourId,ui::studio::champagne);
        favorite.onClick=[this] {
            if (selected==juce::File() || !commit()) return;
            if (!library.toggleRigFavorite(selected)) {notice="Could not save favorites."; repaint(); return;}
            filter();
        };
        folder.onClick=[this]{if (selected.existsAsFile()) selected.revealToUser();};
        save.onClick=[this]{if (commit()) {filter(); notice="Saved locally on this computer."; repaint();}};
        addChildComponent(discard);
        discard.onClick=[this]{dismiss();};
        close.onClick=[this]{if (commit()) dismiss();};
        load.onClick=[this] {
            if (selected==juce::File() || !commit()) return;
            if (!selected.existsAsFile()) {notice="File missing. Refresh the Library."; repaint(); return;}
            auto file=selected;
            dismiss();
            recall(file);
        };
    }
    std::function<void()> dismiss;
    std::function<void(juce::File)> recall;
    void open(juce::File current)
    {
        discard.setVisible(false);
        library.readFavorites();
        catalog=juce::JSON::parse(library.notesFile());
        selected=juce::File();
        view=0;
        search.setText({},false);
        active=current;
        files=library.presets;
        if (current.existsAsFile()) files.addIfNotAlreadyThere(current);
        setVisible(true);
        toFront(false);
        filter();
        if (isShowing()) search.grabKeyboardFocus();
    }
    bool keyPressed(const juce::KeyPress& k) override
    {
        if (k!=juce::KeyPress::escapeKey) return false;
        close.onClick();
        return true;
    }
    void resized() override
    {
        auto card=getLocalBounds().withSizeKeepingCentre(896,536);
        x=card.getX()+26; y=card.getY();
        close.setBounds(x+756,y+16,88,30);
        discard.setBounds(x+548,y+16,198,30);
        search.setBounds(x,y+62,412,34);
        for (int i=0;i<4;++i) tabs[i].setBounds(x+103*i,y+102,101,32);
        list.setBounds(x,y+142,412,364);
        favorite.setBounds(x+722,y+62,122,30);
        author.setBounds(x+444,y+216,400,32);
        tags.setBounds(x+444,y+274,400,32);
        notes.setBounds(x+444,y+332,400,86);
        folder.setBounds(x+444,y+470,106,36);
        save.setBounds(x+558,y+470,116,36);
        load.setBounds(x+682,y+470,162,36);
    }
    void paint(juce::Graphics& g) override
    {
        using namespace palette;
        g.fillAll(juce::Colours::black.withAlpha(.7f));
        auto card=getLocalBounds().withSizeKeepingCentre(896,536).toFloat();
        g.setColour(panel); g.fillRoundedRectangle(card,10);
        g.setColour(rule); g.drawRoundedRectangle(card,10,1);
        g.fillRect(x+427,y+60,1,446);
        auto label=[&](juce::String s,int dx,int dy,int w,juce::Font font,juce::Colour col) {
            g.setFont(font); g.setColour(col);
            g.drawText(s,x+dx,y+dy,w,26,juce::Justification::centredLeft,true);
        };
        label("Preset browser",0,18,222,ui::font(25,true),text);
        label(juce::String(rows.size())+(rows.size()==1?" RIG":" RIGS"),222,19,180,ui::caps(12),ui::studio::champagne);
        if (selected==juce::File())
        {
            label(view==3?"Choose Favorite on a rig to keep it here.":"No matches. Try another search or view.",444,120,400,ui::font(16),text);
            return;
        }
        label(factory(selected)?"FACTORY RIG":"PERSONAL RIG",444,64,266,ui::caps(12),ui::studio::champagne);
        label(selected.getFileNameWithoutExtension(),444,98,400,ui::font(21,true),text);
        label(description,444,126,400,ui::font(14,true),missing ? gold : mint);
        g.setColour(ui::studio::label); g.setFont(ui::font(14));
        g.drawFittedText(chain,x+444,y+152,400,36,juce::Justification::topLeft,2,.9f);
        for (auto* e:{&author,&tags,&notes})
            label(e->getName().fromFirstOccurrenceOf(" ",false,false).toUpperCase(),444,e->getY()-y-25,400,ui::caps(11),ui::studio::champagne);
        label(notice,444,428,400,ui::font(14),ui::studio::label);
    }
private:
    static bool factory(const juce::File& f)
    {
        static const auto root=rigx::rigAssets().getChildFile("starter_pack/Factory");
        return f.isAChildOf(root);
    }
    static juce::Identifier key(const juce::File& f)
    {
        return juce::Identifier("rig"+juce::String::toHexString(f.getFullPathName().hashCode64()));
    }
    juce::var metadata(const juce::File& file) const
    {
        auto data=catalog[key(file)];
        return data["path"].toString()==file.getFullPathName()?data:juce::var();
    }
    bool commit()
    {
        if (selected==juce::File()) return true;
        auto old=metadata(selected);
        if (old["author"].toString()==author.getText() && old["tags"].toString()==tags.getText()
            && old["notes"].toString()==notes.getText()) return true;
        const auto file=library.notesFile();
        auto latest=juce::JSON::parse(file);
        auto failed=[this]{discard.setVisible(true); notice="Cannot save local metadata. Check file permissions."; repaint(); return false;};
        if (!latest.isObject())
        {
            if (file.existsAsFile()) return failed();
            latest=new juce::DynamicObject();
        }
        auto id=key(selected);
        if (juce::JSON::toString(latest[id])!=juce::JSON::toString(old))
        {
            discard.setVisible(true);
            notice="Notes changed in another editor. Copy your edits first.";
            repaint();
            return false;
        }
        juce::var data(new juce::DynamicObject());
        auto& obj=*data.getDynamicObject();
        obj.setProperty("path",selected.getFullPathName());
        obj.setProperty("author",author.getText());
        obj.setProperty("tags",tags.getText());
        obj.setProperty("notes",notes.getText());
        latest.getDynamicObject()->setProperty(id,data);
        if (file.getParentDirectory().createDirectory().failed() || !file.replaceWithText(juce::JSON::toString(latest))) return failed();
        discard.setVisible(false);
        catalog=latest;
        return true;
    }
    void filter()
    {
        auto preferred=selected==juce::File()?active:selected;
        for (int i=0;i<4;++i) tabs[i].setToggleState(i==view,juce::dontSendNotification);
        auto tokens=juce::StringArray::fromTokens(search.getText()," ,",""); tokens.removeEmptyStrings();
        rows.clear();
        for (auto& f:files)
        {
            if ((view==1 && !factory(f)) || (view==2 && factory(f)) || (view==3 && !library.isFavorite(f))) continue;
            auto m=metadata(f);
            auto words=f.getFileNameWithoutExtension()+" "+f.getParentDirectory().getFileName()+" "
                +m["author"].toString()+" "+m["tags"].toString()+" "+m["notes"].toString();
            if (std::all_of(tokens.begin(),tokens.end(),[&](auto& t){return words.containsIgnoreCase(t);})) rows.add(f);
        }
        list.setSelectedRows({},juce::dontSendNotification);
        list.updateContent();
        int row=rows.isEmpty()?-1:std::max(0,rows.indexOf(preferred));
        if (row>=0) list.selectRow(row);
        else selectedRowsChanged(-1);
        list.repaint(); repaint();
    }
    int getNumRows() override {return rows.size();}
    juce::String getNameForRow(int row) override {return rows[row].getFileNameWithoutExtension();}
    juce::String getTooltipForRow(int row) override {return rows[row].getFullPathName();}
    void paintListBoxItem(int row,juce::Graphics& g,int w,int h,bool chosen) override
    {
        if (!juce::isPositiveAndBelow(row,rows.size())) return;
        auto f=rows[row];
        if (chosen)
        {
            g.setColour(palette::control); g.fillRoundedRectangle(2,1,float(w-4),float(h-2),4);
            g.setColour(ui::studio::champagne); g.fillRect(3,7,3,h-14);
        }
        g.setColour(palette::text); g.setFont(ui::font(16,true));
        g.drawText(getNameForRow(row),16,4,w-50,21,juce::Justification::centredLeft);
        g.setColour(f==active?palette::mint:ui::studio::label); g.setFont(ui::font(13));
        auto subtitle=juce::String(f==active?"Loaded   /   ":"")+(factory(f)?"Factory":f.getParentDirectory().getFileName());
        auto t=metadata(f)["tags"].toString();
        g.drawText(subtitle+(t.isEmpty()?"":"    "+t),16,25,w-48,17,juce::Justification::centredLeft);
        if (library.isFavorite(f))
        {
            juce::Path star; star.addStar({float(w-19),float(h/2)},5,3.6f,8.f);
            g.setColour(ui::studio::champagne); g.fillPath(star);
        }
    }
    void selectedRowsChanged(int row) override
    {
        if (!commit())
        {
            juce::SparseSet<int> previous;
            int last=rows.indexOf(selected);
            if (last>=0) previous.addRange({last,last+1});
            list.setSelectedRows(previous,juce::dontSendNotification);
            return;
        }
        selected=juce::isPositiveAndBelow(row,rows.size())?rows[row]:juce::File();
        for (auto* c:std::initializer_list<juce::Component*>{&author,&tags,&notes,&favorite,&save,&folder,&load})
            c->setVisible(selected!=juce::File());
        load.setEnabled(selected.existsAsFile());
        repaint();
        if (selected==juce::File()) return;
        auto m=metadata(selected);
        author.setText(m["author"].toString(),false);
        tags.setText(m["tags"].toString(),false);
        notes.setText(m["notes"].toString(),false);
        favorite.setToggleState(library.isFavorite(selected),juce::dontSendNotification);
        favorite.setButtonText(library.isFavorite(selected)?"Favorited":"Favorite");
        notice="Metadata stays on this computer.";
        missing=0;
        description="Preview unavailable"; chain.clear();
        list.setDescription(selected.getFileNameWithoutExtension());
        if (selected.getSize()>4*1024*1024) {description="Large rig   /   Preview skipped"; return;}
        const auto data=juce::JSON::parse(selected);
        if (auto* slots=data["slots"].getArray())
        {
            juce::StringArray parts,assets;
            for (const auto& slot:*slots)
            {
                auto type=slot["type"].toString();
                if (type.isEmpty() || type=="empty") continue;
                const auto* face=ui::finishFor(rigx::RigSerializer::previewType(type));
                auto name=face ? juce::String(face->name) : type=="hosted" ? juce::String("Plugin") : type;
                parts.add(name+(bool(slot["bypassed"])?" (off)":""));
                if (type=="nam" || type=="aidax" || type=="namPedal" || type=="dualIR")
                    for (auto property:{"a","b"})
                    {
                        auto path=slot[property].toString().replaceCharacter(juce::juce_wchar(92),'/');
                        if (path.isNotEmpty()) assets.addIfNotAlreadyThere(path.fromLastOccurrenceOf("/",false,false));
                    }
            }
            int layout=int(data["template"]);
            description=(rigx::RoutingPlan::sectionCount(layout)?rigx::RoutingPlan::name(layout):juce::String("Rig"))
                +"    /    "+juce::String(parts.size())+(parts.size()==1?" block":" blocks");
            missing=library.missingDependencies(data,selected);
            if (missing) description+="    /    "+juce::String(missing)+" missing";
            chain=parts.joinIntoString("   /   ");
            list.setDescription(selected.getFileNameWithoutExtension()+", "+description+", "+chain);
            if (!assets.isEmpty()) chain+="\n"+assets.joinIntoString("   /   ");
        }
    }
    void listBoxItemDoubleClicked(int row,const juce::MouseEvent&) override {returnKeyPressed(row);}
    void returnKeyPressed(int row) override {if (row>=0 && rows[row]==selected && load.isEnabled()) load.onClick();}
    PresetBrowser& library;
    juce::var catalog;
    juce::File selected,active;
    juce::Array<juce::File> files,rows;
    juce::String description,chain,notice;
    int view=0,x=0,y=0,missing=0;
    juce::TextEditor search,author,tags,notes;
    juce::TextButton tabs[4],discard{"Discard edits and close"},close{"Close"},load{"Load rig"},favorite{"Favorite"},save{"Save info"},folder{"Show file"};
    juce::ListBox list{"Preset list",this};
};
