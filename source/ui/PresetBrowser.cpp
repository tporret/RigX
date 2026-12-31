#include "core/RigAssets.h"
#include "PresetBrowser.h"
#include "FaceplateArt.h"
#include "ForgeNotice.h"

namespace
{
enum View { everything=1, blocks, rigs, captures, impulses, plugins, saved };

int sourceOf(const PresetBrowser::Item& i)
{
    if (i.plugin.pluginFormatName.isNotEmpty()) return plugins;
    if (i.file==juce::File()) return blocks;
    return i.tag=="Rigs" ? rigs : i.tag=="IR" ? impulses : captures;
}

juce::String keyFor(const PresetBrowser::Item& i)
{
    if (i.file!=juce::File()) return "file/"+i.file.getFullPathName();
    if (i.plugin.pluginFormatName.isNotEmpty()) return "fx/"+i.plugin.createIdentifierString();
    return "block/"+i.name;
}

}

juce::String PresetBrowser::inspectCapture(const juce::File& file)
{
    if (!file.existsAsFile()) return "File missing. Refresh the library.";
    if (file.getSize()>16*1024*1024) return "Metadata preview limited to 16 MB";
    auto data=juce::JSON::parse(file);
    if (!data.isObject()) return "Cannot read capture metadata";
    auto field=[&](const char* name) {
        auto v=data["metadata"].getProperty(name,juce::var());
        if (!v.isString() || v.toString().isEmpty()) v=data[name];
        return v.isString() ? v.toString().trim() : juce::String();
    };
    rigx::Slot slot;
    slot.fileA=file;
    for (auto* name:{"gear_type","gearType","capture_type"})
        if ((slot.gearType=field(name)).isNotEmpty()) break;
    auto kind=slot.gearType;
    if (kind.isEmpty())
    {
        switch (ui::forgeInput(slot))
        {
            case ui::ForgeInput::preamp: kind="Preamp (filename)"; break;
            case ui::ForgeInput::amp: kind="Amp (filename)"; break;
            case ui::ForgeInput::rig: kind="Full rig (filename)"; break;
            default: kind="Type unknown"; break;
        }
    }
    juce::StringArray parts;
    parts.add(kind);
    for (auto* name:{"modeled_by","gear_make","gear_model","architecture"})
        if (auto value=field(name); value.isNotEmpty()) parts.addIfNotAlreadyThere(value);
    return parts.joinIntoString("  /  ");
}

namespace {
const ui::Finish* faceplate(const PresetBrowser::Item& item)
{
    using T=rigx::BuiltInType;
    if(item.plugin.pluginFormatName.isNotEmpty() || item.file!=juce::File()) return nullptr;
    return ui::finishFor(item.tag=="NAM"?T::nam:item.tag=="AIDA-X"?T::aidax:item.tag=="IR"?T::dualIR:item.type);
}
}
#include "CustomLookAndFeel.h"

using namespace palette;

PresetBrowser::PresetBrowser(rigx::GraphEngine& g, juce::File preferences) : graph(g)
{
    folder = graph.pluginHost().libraryFolder;
    for (juce::Component* c : std::initializer_list<juce::Component*>{ &search, &category, &choose, &scan, &options, &list })
        addAndMakeVisible(c);
    favoritesFile=preferences!=juce::File() ? preferences : juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                      .getChildFile("RigX").getChildFile("LibraryFavorites.json");
    scope.setName("Library view");
    scope.addItemList({"All sources","Built-in blocks","Rigs","Captures","Cabinet IRs","Plugins","Favorites"},1);
    scope.setSelectedId(everything,juce::dontSendNotification);
    scope.onChange=[this] {
        category.setSelectedId(1,juce::dontSendNotification);
        filter();
    };
    addAndMakeVisible(scope);
    directory.setName("Library folder filter");
    directory.onChange=[this]{filter();};
    addChildComponent(directory);
    for (auto* b:{&refreshButton,&importButton,&favorite,&reveal,&use})
    {
        addAndMakeVisible(b);
        ui::setLook(*b,ui::Look::ghost);
    }
    for (auto* label:{&summary,&info,&empty})
    {
        addAndMakeVisible(label);
        label->setFont(ui::font(13,label==&summary));
        label->setColour(juce::Label::textColourId,label==&summary?text:ui::studio::label);
    }
    empty.setJustificationType(juce::Justification::centred);
    favorite.setColour(juce::TextButton::buttonOnColourId,ui::studio::champagne);
    favorite.onClick=[this]{toggleFavorite();};
    use.onClick=[this]{if (selection>=0) activate(selection);};
    reveal.onClick=[this]{if (selection>=0) items[size_t(selection)].file.revealToUser();};
    refreshButton.setTooltip("Refresh files and favorites without scanning plugins");
    refreshButton.onClick=[this]{refresh();};
    importButton.setTooltip("Copy captures and IRs into the library without replacing files");
    importButton.onClick=[this]{importFiles();};
    search.setFont(ui::font(13));
    search.setIndents(28, 0);
    search.setJustification(juce::Justification::centredLeft);
    search.setTextToShowWhenEmpty("Search names, folders or plugins", ui::studio::label);
    search.onEscapeKey = [this] { search.setText({}); };
    search.setTitle("Search library");
    search.onReturnKey=[this] {
        for (int i=0;i<rows.size();++i)
            if (rows[i]>=0) { list.selectRow(i); if (list.isShowing()) list.grabKeyboardFocus(); break; }
    };
    category.setTitle("Category");
    category.addItem("All categories", 1);
    for (const auto& c : ui::categories)
        category.addItem(c.name, category.getNumItems() + 1);
    category.setSelectedId(1, juce::dontSendNotification);
    category.onChange = search.onTextChange = [this] { filter(); };
    list.setRowHeight(30);
    list.getViewport()->setScrollBarThickness(9);
    list.addMouseListener(this, true);
    for (auto* button : { &choose, &scan, &options })
        ui::setLook(*button, ui::Look::ghost);
    choose.setTooltip("Choose the folder holding rigs, captures and impulse responses");
    scan.setTooltip("Scan new or changed plugins in trusted folders");
    options.setName("Plugin folders");
    options.setTooltip("Plugin folders and full rescan");
    choose.onClick = [this]
    {
        picker = std::make_unique<juce::FileChooser>("Choose rig / capture library", folder);
        picker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const auto& chooser)
            {
                if (chooser.getResult().isDirectory())
                {
                    folder = chooser.getResult();
                    auto& host=graph.pluginHost();
                    host.libraryFolder=folder;
                    if (auto r=host.saveFolders();r.failed()) status(r.getErrorMessage());
                    refresh();
                }
            });
    };
    scan.onClick = [this] { scanPlugins(false); };
    options.onClick = [this] { pluginMenu(); };
}

void PresetBrowser::scanPlugins(bool force)
{
    auto& host=graph.pluginHost();
    const auto result=host.scan(rigx::rigAssets(),true,force);
    refresh();
    status(result.failed() ? result.getErrorMessage() : "Plugin library: "+juce::String(host.getKnownPlugins().getNumTypes())
           +" available, "+juce::String(host.reused)+" unchanged.");
    if (scanned) scanned();
}

void PresetBrowser::pluginMenu(juce::Component* anchor)
{
    auto& paths=graph.pluginHost().folders;
    juce::PopupMenu menu;
    menu.addItem(1,"Add trusted plugin folder...");
    menu.addItem(2,"Full plugin rescan");
    if (paths.getNumPaths()) menu.addSectionHeader("Remove a custom folder");
    for (int i=0;i<paths.getNumPaths();++i) menu.addItem(10+i,paths[i].getFullPathName());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(anchor ? anchor : &options),
        [safe=juce::Component::SafePointer<PresetBrowser>(this)](int id)
    {
        if (!safe || !id) return;
        if (id==2) return safe->scanPlugins(true);
        auto& host=safe->graph.pluginHost();
        if (id>=10 && id-10<host.folders.getNumPaths())
        {
            host.folders.remove(id-10);
            if (auto r=host.saveFolders();r.failed()) return safe->status(r.getErrorMessage());
            return safe->scanPlugins(false);
        }
        if (id!=1) return;
        safe->picker=std::make_unique<juce::FileChooser>("Choose a trusted VST3, CLAP or LV2 folder");
        safe->picker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [safe](const auto& chooser)
            {
                if (!safe || !chooser.getResult().isDirectory()) return;
                auto& manager=safe->graph.pluginHost();
                manager.folders.addIfNotAlreadyThere(chooser.getResult());
                if (auto r=manager.saveFolders();r.failed()) return safe->status(r.getErrorMessage());
                safe->scanPlugins(false);
            });
    });
}

void PresetBrowser::refresh()
{
    folderView=0;
    readFavorites();
    items = { { "Noise Gate", "Dynamics", {}, {}, rigx::BuiltInType::gate },
              { "Dual-IR Cabinet", "IR", {}, {} },
              { "NAM Capture Loader", "NAM", {}, {} },
              { "AIDA-X Loader", "AIDA-X", {}, {} } };
    for (const auto& effect : rigx::nativeEffects)
        items.push_back({ effect.name, effect.category, {}, {}, effect.type });
    const auto& loop = rigx::looperInfo;
    items.push_back({loop.name, loop.category, {}, {}, loop.type});
    items.push_back({"NAM Pedal","Drive",{},{},rigx::BuiltInType::namPedal});
    items.push_back({"IR Reverb","Reverb",{},{},rigx::BuiltInType::irReverb});
    presets.clear();
    using Catalog=rigx::AssetCatalog;
    Catalog catalog(folder);
    if (auto result=catalog.discover();result.failed() && status) status(result.getErrorMessage());
    for (const auto& asset:catalog.entries)
    {
        const auto& f=asset.file;
        if (asset.health==Catalog::Health::missing || f==favoritesFile) continue;
        const auto tag=asset.kind==Catalog::Kind::rig ? "Rigs" : asset.kind==Catalog::Kind::nam ? "NAM"
                      :asset.kind==Catalog::Kind::impulse ? "IR" : "AIDA-X";
        if (asset.kind==Catalog::Kind::rig) presets.add(f);
        items.push_back({f.getFileNameWithoutExtension(),tag,f,{}});
    }
    auto& host = graph.pluginHost();
    for (const auto& d : host.getKnownPlugins().getTypes())
    {
        const auto* m = host.matchFor(d);
        auto tag = m ? m->category : juce::String("Other");
        if (! m)
            for (auto key : { "Drive", "Amp", "Cab", "Mod", "Delay", "Reverb", "EQ" })
                if ((d.category + " " + d.name).containsIgnoreCase(key))
                {
                    tag = key;
                    break;
                }
        items.push_back({ m ? m->displayName : d.name, tag, {}, d });
        items.back().missing=host.unavailable(d);
    }
    filter();
    changed();
}

void PresetBrowser::filter()
{
    selectedRowsChanged(-1);
    rows.clear();
    matches = 0;
    hover = -1;
    const auto query = search.getText().toLowerCase().removeCharacters(" ");
    const int view=scope.getSelectedId();
    const bool grouped=view==everything || view==blocks || view==plugins || view==saved;
    category.setVisible(grouped);
    directory.setVisible(!grouped);
    if (!grouped && view!=folderView)
    {
        directories.clear();
        directory.clear(juce::dontSendNotification);
        directory.addItem("All folders",1);
        for (const auto& item:items)
            if (sourceOf(item)==view)
                directories.addIfNotAlreadyThere(item.file.getParentDirectory().getFullPathName());
        directories.sortNatural();
        for (int i=0;i<directories.size();++i)
        {
            const juce::File dir(directories[i]);
            auto name=dir==folder ? "Library root" : dir.isAChildOf(folder) ? dir.getRelativePathFrom(folder) : dir.getFileName();
            directory.addItem(name,i+2);
        }
        directory.setSelectedId(1,juce::dontSendNotification);
    }
    folderView=view;
    const int dirIndex=grouped ? -1 : directory.getSelectedId()-2;
    const int wanted = grouped ? category.getSelectedId()-2 : -1;
    for (int group = 0; group < int(std::size(ui::categories)); ++group)
    {
        // Captures keep their own groups but still answer to the amp and drive filters.
        if (wanted >= 0 && wanted != group && ! (wanted == ui::amp && group == ui::nam)
            && ! (wanted == ui::drive && group == ui::aidax))
            continue;
        bool headed = false;
        for (std::size_t i = 0; i < items.size(); ++i)
        {
            const auto& item = items[i];
            if (ui::group(item.tag, item.type) != group)
                continue;
            if (view==saved ? !favorites.contains(keyFor(item)) : view!=everything && sourceOf(item)!=view)
                continue;
            if (dirIndex>=0 && item.file.getParentDirectory().getFullPathName()!=directories[dirIndex])
                continue;
            const auto* design=faceplate(item);
            const auto words = (item.name + item.tag + ui::categories[group].name + item.plugin.pluginFormatName
                                + item.plugin.manufacturerName
                                + (item.file!=juce::File()?item.file.getParentDirectory().getFileName():juce::String())
                                + (design ? juce::String(design->name)+design->function : juce::String()))
                                  .toLowerCase();
            int pos = 0;
            for (auto ch : words)
                if (pos < query.length() && query[pos] == ch)
                    ++pos;
            if (pos != query.length())
                continue;
            if (! headed)
                rows.add(-1 - group);
            headed = true;
            // Keep stable item IDs for drag/drop while displaying both noise controls together.
            if(item.type==rigx::BuiltInType::silence && rows.contains(0))
                rows.insert(rows.indexOf(0)+1,int(i));
            else rows.add(int(i));
            ++matches;
        }
    }
    list.deselectAllRows();
    list.updateContent();
    list.getViewport()->setViewPosition(0,0);
    empty.setVisible(matches==0);
    empty.setText(query.isNotEmpty() || wanted>=0 || dirIndex>=0 ? "No matches. Clear your search or filters."
        : view==saved ? "Select an item and choose Favorite."
        : view==captures || view==impulses ? "Import files or choose a library folder."
        : view==plugins ? "Choose Scan FX to find plugins." : "No items in this view.",juce::dontSendNotification);
    resized();
    list.repaint();
    repaint();
}

void PresetBrowser::paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow(row, rows.size()))
        return;
    const int id = rows[row];
    if (id < 0)
    {
        const auto font = ui::caps(10);
        const juce::String name = juce::String(ui::categories[-1 - id].name).toUpperCase();
        const int width = ui::width(font, name);
        g.setFont(font);
        g.setColour(ui::studio::champagne);
        g.drawText(name, 12, h - 19, w - 24, 14, juce::Justification::centredLeft, false);
        g.setColour(rule.withAlpha(0.7f));
        g.fillRect(12 + width + 8, h - 12, std::max(0, w - 32 - width), 1);
        return;
    }
    const auto& item = items[std::size_t(id)];
    if (selected || row == hover)
    {
        g.setColour(selected ? control : raised);
        g.fillRoundedRectangle(4, 1, float(w) - 8, float(h) - 2, ui::radius);
    }
    if (selected)
    {
        g.setColour(gold);
        g.fillRoundedRectangle(4, 7, 2, float(h) - 14, 1);
    }
    if (favorites.contains(keyFor(item)))
    {
        g.setColour(ui::studio::champagne);
        g.fillEllipse(6.f,float(h/2-2),4.f,4.f);
    }
    const auto badge = item.missing ? juce::String("Missing")
                     : item.plugin.pluginFormatName.isNotEmpty() ? item.plugin.pluginFormatName
                     : item.file != juce::File() ? item.file.getFileExtension().substring(1)
                     : item.type == rigx::BuiltInType::empty ? juce::String("Browse") : juce::String();
    const auto small = ui::caps(8.5f);
    const int tail = badge.isEmpty() ? 0 : ui::width(small, badge.toUpperCase()) + 10;
    g.setFont(small);
    g.setColour(item.missing ? alert : muted);
    g.drawText(badge.toUpperCase(), w - 12 - tail, 0, tail, h, juce::Justification::centredRight, false);
    g.setFont(ui::font(13));
    g.setColour(selected || row == hover ? text : text.withAlpha(0.86f));
    if(auto* design=faceplate(item))
    {
        g.setGradientFill(juce::ColourGradient(design->colour().brighter(.32f),12,6,
                                               design->shadow(),22,float(h-5),false));
        g.fillRoundedRectangle(13,float(h/2-6),9,12,2);
        g.setColour(text);
        g.setFont(ui::font(13,true));
        auto name=juce::String(design->name);
        const int width=ui::width(g.getCurrentFont(),name)+8;
        g.drawText(name,29,0,width,h,juce::Justification::centredLeft);
        g.setColour(ui::studio::label);
        g.setFont(ui::font(12.f));
        g.drawFittedText(design->function,29+width,0,w-39-width-tail,h,juce::Justification::centredLeft,1,.74f);
    }
    else g.drawText(item.name, 16, 0, w - 30 - tail, h, juce::Justification::centredLeft, true);
}

juce::String PresetBrowser::getNameForRow(int row)
{
    if (! juce::isPositiveAndBelow(row, rows.size()))
        return {};
    return rows[row] < 0 ? juce::String(ui::categories[-1 - rows[row]].name) : items[std::size_t(rows[row])].name;
}

void PresetBrowser::listBoxItemDoubleClicked(int row, const juce::MouseEvent&) { returnKeyPressed(row); }

void PresetBrowser::returnKeyPressed(int row)
{
    if (juce::isPositiveAndBelow(row, rows.size()) && rows[row] >= 0)
        activate(rows[row]);
}

juce::var PresetBrowser::getDragSourceDescription(const juce::SparseSet<int>& selectedRows)
{
    if (selectedRows.size() == 1 && juce::isPositiveAndBelow(selectedRows[0], rows.size()) && rows[selectedRows[0]] >= 0)
        return -1 - rows[selectedRows[0]];
    return {};
}

void PresetBrowser::hoverRow(int row)
{
    if (row == hover)
        return;
    list.repaintRow(hover);
    hover = row;
    list.repaintRow(hover);
}

void PresetBrowser::mouseMove(const juce::MouseEvent& e)
{
    const auto p = e.getEventRelativeTo(&list).getPosition();
    hoverRow(list.getLocalBounds().contains(p) ? list.getRowContainingPosition(p.x, p.y) : -1);
}

void PresetBrowser::mouseExit(const juce::MouseEvent&) { hoverRow(-1); }

void PresetBrowser::paint(juce::Graphics& g)
{
    g.fillAll(ui::studio::deck);
    g.setColour(rule);
    g.fillRect(0, 0, 1, getHeight());
    const auto header = getLocalBounds().removeFromTop(ui::strip).reduced(ui::margin, 0);
    g.setColour(text);
    g.setFont(ui::caps(11));
    g.drawText("LIBRARY", header, juce::Justification::centredLeft, false);
    g.setColour(muted);
    g.setFont(ui::caps(9));
    g.drawText(juce::String(matches) + (matches == 1 ? " ITEM" : " ITEMS"), header,
               juce::Justification::centredRight, false);
}

void PresetBrowser::paintOverChildren(juce::Graphics& g)
{
    const auto box = search.getBounds().toFloat();
    const juce::Point<float> lens(box.getX() + 13, box.getCentreY() - 1);
    g.setColour(muted);
    g.drawEllipse(juce::Rectangle<float>(9, 9).withCentre(lens), 1.4f);
    g.drawLine(lens.x + 3.4f, lens.y + 3.4f, lens.x + 7, lens.y + 7, 1.4f);
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().withTrimmedLeft(1);
    r.removeFromTop(ui::strip);
    auto controls = r.reduced(ui::margin - 2, 0);
    search.setBounds(controls.removeFromTop(32));
    controls.removeFromTop(8);
    auto filters=controls.removeFromTop(28);
    scope.setBounds(filters.removeFromLeft(filters.getWidth()/2).withTrimmedRight(2));
    category.setBounds(filters.withTrimmedLeft(2));
    auto footer = controls.removeFromBottom(42).reduced(0, 8);
    options.setBounds(footer.removeFromRight(32).withTrimmedLeft(4));
    choose.setBounds(footer.removeFromLeft(footer.getWidth() / 2).withTrimmedRight(3));
    scan.setBounds(footer.withTrimmedLeft(3));
    directory.setBounds(category.getBounds());
    auto tools=controls.removeFromBottom(28);
    refreshButton.setBounds(tools.removeFromRight(tools.getWidth()/2).withTrimmedLeft(3));
    importButton.setBounds(tools.withTrimmedRight(3));
    if (selection>=0)
    {
        auto actions=controls.removeFromBottom(36).reduced(0,5);
        use.setBounds(actions.removeFromRight(58));
        reveal.setBounds(actions.removeFromRight(actions.getWidth()/2).reduced(2,0));
        favorite.setBounds(actions.withTrimmedRight(2));
        info.setBounds(controls.removeFromBottom(34));
        summary.setBounds(controls.removeFromBottom(22));
    }
    list.setBounds(r.withTop(category.getBottom()+4).withBottom(controls.getBottom()-3).reduced(4,0));
    empty.setBounds(list.getBounds().reduced(10));
}

void PresetBrowser::selectedRowsChanged(int row)
{
    ++revision;
    selection=juce::isPositiveAndBelow(row,rows.size()) ? rows[row] : -1;
    for (juce::Component* c:std::initializer_list<juce::Component*>{&summary,&info,&use,&favorite,&reveal})
        c->setVisible(selection>=0);
    resized();
    if (selection<0) return;
    const auto& item=items[size_t(selection)];
    const bool file=item.file!=juce::File();
    reveal.setEnabled(file);
    use.setEnabled(!item.missing);
    favorite.setToggleState(favorites.contains(keyFor(item)),juce::dontSendNotification);
    auto title=item.name;
    if (auto* design=faceplate(item)) title=juce::String(design->name)+"  /  "+design->function;
    summary.setText(title,juce::dontSendNotification);
    summary.setTooltip(file?item.file.getFullPathName():item.name);
    auto description=file ? item.file.getParentDirectory().getFullPathName()
        : item.missing ? juce::String("Plugin missing. Check plugin folders.")
        : sourceOf(item)==plugins ? item.plugin.manufacturerName+"  /  "+item.plugin.pluginFormatName
        : juce::String("Built-in  /  ")+item.tag;
    info.setText(description,juce::dontSendNotification);
    info.setTooltip(description);
    if (sourceOf(item)!=captures) return;
    info.setText("Reading capture details...",juce::dontSendNotification);
    inspector.removeAllJobs(false,0);
    inspector.addJob([safe=juce::Component::SafePointer<PresetBrowser>(this),token=revision,path=item.file] {
        auto result=inspectCapture(path);
        juce::MessageManager::callAsync([safe,token,result] {
            if (!safe || safe->revision!=token) return;
            safe->info.setText(result,juce::dontSendNotification);
            safe->info.setTooltip(result);
        });
    });
}

void PresetBrowser::readFavorites()
{
    favorites.clear();
    auto json=juce::JSON::parse(favoritesFile);
    if (auto* entries=json.getArray())
        for (auto& entry:*entries) if (entry.isString()) favorites.add(entry.toString());
}

void PresetBrowser::toggleFavorite()
{
    if (selection<0) return;
    auto id=keyFor(items[size_t(selection)]);
    if (!updateFavorite(id)) return status("Could not save favorites.");
    if (scope.getSelectedId()==saved) filter();
    else
    {
        favorite.setToggleState(favorites.contains(id),juce::dontSendNotification);
        list.repaint();
    }
}

bool PresetBrowser::toggleRigFavorite(const juce::File& file)
{
    if (!updateFavorite("file/"+file.getFullPathName())) return false;
    filter();
    return true;
}

bool PresetBrowser::updateFavorite(const juce::String& id)
{
    readFavorites();
    auto updated=favorites;
    if (updated.contains(id)) updated.removeString(id);
    else updated.add(id);
    juce::Array<juce::var> entries;
    for (auto& key:updated) entries.add(key);
    if (favoritesFile.getParentDirectory().createDirectory().failed()
        || !favoritesFile.replaceWithText(juce::JSON::toString(juce::var(entries))))
        return false;
    favorites=updated;
    return true;
}

bool PresetBrowser::copyAsset(const juce::File& file,const juce::File& destination)
{
    const auto target=destination.getChildFile(file.getFileName());
    if (!destination.isDirectory() || !file.existsAsFile() || !file.hasFileExtension("nam;aidax;json;wav")
        || target.exists() || file.isAChildOf(destination)) return false;
    return file.copyFileTo(target);
}

void PresetBrowser::importFiles()
{
    if (!folder.isDirectory()) return status("Choose a library folder before importing.");
    picker=std::make_unique<juce::FileChooser>("Copy captures and IRs to "+folder.getFullPathName(),
                                               folder,"*.nam;*.aidax;*.json;*.wav");
    picker->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                        | juce::FileBrowserComponent::canSelectMultipleItems,
        [safe=juce::Component::SafePointer<PresetBrowser>(this),destination=folder](const juce::FileChooser& dialog)
        {
            if (!safe || dialog.getResults().isEmpty()) return;
            int copied=0, skipped=0;
            for (auto& file:dialog.getResults())
            {
                if (!copyAsset(file,destination)) ++skipped;
                else ++copied;
            }
            safe->scope.setSelectedId(everything,juce::dontSendNotification);
            safe->category.setSelectedId(1,juce::dontSendNotification);
            safe->search.setText({},false);
            safe->refresh();
            safe->status("Imported "+juce::String(copied)+" files. Skipped "+juce::String(skipped)+" existing or unreadable files.");
        });
}

int PresetBrowser::missingDependencies(const juce::var& data,const juce::File& rig)
{
    auto& host=graph.pluginHost();
    juce::StringArray needed,pluginsAvailable;
    if (auto* slots=data["slots"].getArray())
        for (auto& slot:*slots)
            if (slot["type"].toString()=="hosted") needed.add(slot["plugin"].toString());
    if (!needed.isEmpty())
    {
        for (const auto& d:host.getKnownPlugins().getTypes())
        {
            auto id=d.createIdentifierString();
            if (needed.contains(id) && !host.unavailable(d)) pluginsAvailable.add(id);
        }
    }
    auto dependencies=rigx::AssetCatalog(folder).dependencies(data,rig,pluginsAvailable);
    return int(std::count_if(dependencies.begin(),dependencies.end(),[](const auto& d){return !d.available;}));
}
