#include "core/RigAssets.h"
#include "PresetBrowser.h"
#include "FaceplateArt.h"

namespace
{
const ui::Finish* faceplate(const PresetBrowser::Item& item)
{
    using T=rigx::BuiltInType;
    if(item.plugin.pluginFormatName.isNotEmpty() || item.file!=juce::File()) return nullptr;
    return ui::finishFor(item.tag=="NAM"?T::nam:item.tag=="AIDA-X"?T::aidax:item.tag=="IR"?T::dualIR:item.type);
}
}
#include "CustomLookAndFeel.h"

using namespace palette;

PresetBrowser::PresetBrowser(rigx::GraphEngine& g) : graph(g)
{
    folder = graph.pluginHost().libraryFolder;
    for (juce::Component* c : std::initializer_list<juce::Component*>{ &search, &category, &choose, &scan, &options, &list })
        addAndMakeVisible(c);
    search.setFont(ui::font(13));
    search.setIndents(28, 0);
    search.setJustification(juce::Justification::centredLeft);
    search.setTextToShowWhenEmpty("Search blocks and rigs", faint);
    search.onEscapeKey = [this] { search.setText({}); };
    search.setTitle("Search library");
    category.setTitle("Category");
    category.addItem("All categories", 1);
    for (const auto& c : ui::categories)
        category.addItem(c.name, category.getNumItems() + 1);
    category.setSelectedId(1, juce::dontSendNotification);
    category.onChange = search.onTextChange = [this] { filter(); };
    list.setRowHeight(28);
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

void PresetBrowser::pluginMenu()
{
    auto& paths=graph.pluginHost().folders;
    juce::PopupMenu menu;
    menu.addItem(1,"Add trusted plugin folder...");
    menu.addItem(2,"Full plugin rescan");
    if (paths.getNumPaths()) menu.addSectionHeader("Remove a custom folder");
    for (int i=0;i<paths.getNumPaths();++i) menu.addItem(10+i,paths[i].getFullPathName());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&options),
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
    auto factory=rigx::rigAssets().getChildFile("starter_pack/Factory")
        .findChildFiles(juce::File::findFiles,false,"*.rigx");
    factory.sort();
    for(const auto& f:factory)
    {
        presets.add(f);
        items.push_back({ f.getFileNameWithoutExtension(), "Rigs", f, {} });
    }
    for (const auto& f : folder.findChildFiles(juce::File::findFiles, true, "*.rigx;*.nam;*.aidax;*.json;*.wav"))
    {
        const auto tag = f.hasFileExtension("rigx") ? "Rigs" : f.hasFileExtension("nam") ? "NAM"
                       : f.hasFileExtension("wav") ? "IR" : "AIDA-X";
        if (f.hasFileExtension("rigx")) {
            if(factory.contains(f)) continue;
            presets.add(f);
        }
        items.push_back({ f.getFileNameWithoutExtension(), tag, f, {} });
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
    rows.clear();
    matches = 0;
    hover = -1;
    const auto query = search.getText().toLowerCase().removeCharacters(" ");
    const int wanted = category.getSelectedId() - 2;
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
            const auto* design=faceplate(item);
            const auto words = (item.name + item.tag + ui::categories[group].name + item.plugin.pluginFormatName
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
        const auto font = ui::caps(9);
        const juce::String name = juce::String(ui::categories[-1 - id].name).toUpperCase();
        const int width = ui::width(font, name);
        g.setFont(font);
        g.setColour(muted);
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
    const auto badge = item.missing ? juce::String("Missing")
                     : item.plugin.pluginFormatName.isNotEmpty() ? item.plugin.pluginFormatName
                     : item.file != juce::File() ? item.file.getFileExtension().substring(1)
                     : item.type == rigx::BuiltInType::empty ? juce::String("Browse") : juce::String();
    const auto small = ui::caps(8.5f);
    const int tail = badge.isEmpty() ? 0 : ui::width(small, badge.toUpperCase()) + 10;
    g.setFont(small);
    g.setColour(item.missing ? alert : faint);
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
        g.setColour(muted.brighter(.18f));
        g.setFont(ui::font(11.5f));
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

juce::var PresetBrowser::getDragSourceDescription(const juce::SparseSet<int>& selection)
{
    if (selection.size() == 1 && juce::isPositiveAndBelow(selection[0], rows.size()) && rows[selection[0]] >= 0)
        return -1 - rows[selection[0]];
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
    g.fillAll(panel);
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
    search.setBounds(controls.removeFromTop(28));
    controls.removeFromTop(8);
    category.setBounds(controls.removeFromTop(26));
    auto footer = controls.removeFromBottom(42).reduced(0, 8);
    options.setBounds(footer.removeFromRight(32).withTrimmedLeft(4));
    choose.setBounds(footer.removeFromLeft(footer.getWidth() / 2).withTrimmedRight(3));
    scan.setBounds(footer.withTrimmedLeft(3));
    list.setBounds(r.withTop(category.getBottom() + 4).withBottom(footer.getY() - 8).reduced(4, 0));
}
