#pragma once

#include "../core/GraphEngine.h"

class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    explicit PresetBrowser(rigx::GraphEngine&);
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void refresh();
    struct Item
    {
        juce::String name, tag;
        juce::File file;
        juce::PluginDescription plugin;
        rigx::BuiltInType type = rigx::BuiltInType::empty;
        bool missing=false;
    };
    std::vector<Item> items;
    juce::Array<juce::File> presets;
    juce::File folder;
    std::function<void(int)> activate;
    std::function<void(juce::String)> status;
    std::function<void()> changed,scanned;
private:
    void filter();
    void scanPlugins(bool force);
    void pluginMenu();
    void hoverRow(int);
    int getNumRows() override { return rows.size(); }
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    juce::String getNameForRow(int) override;
    void listBoxItemDoubleClicked(int, const juce::MouseEvent&) override;
    void returnKeyPressed(int) override;
    juce::var getDragSourceDescription(const juce::SparseSet<int>&) override;
    rigx::GraphEngine& graph;
    juce::TextEditor search;
    juce::ComboBox category;
    juce::TextButton choose { "Folder..." }, scan { "Scan FX" }, options { "..." };
    std::unique_ptr<juce::FileChooser> picker;
    // An item index, or -1 - category for a group heading.
    juce::Array<int> rows;
    int matches = 0, hover = -1;
    juce::ListBox list { "Library", this };
};
