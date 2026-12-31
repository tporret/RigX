#pragma once

#include "../core/GraphEngine.h"
#include "../core/AssetCatalog.h"

class PresetBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    explicit PresetBrowser(rigx::GraphEngine&, juce::File preferences={});
    static bool copyAsset(const juce::File&,const juce::File&);
    static juce::String inspectCapture(const juce::File&);
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void refresh();
    int missingDependencies(const juce::var&,const juce::File&);
    void readFavorites();
    bool isFavorite(const juce::File& file) const { return favorites.contains("file/"+file.getFullPathName()); }
    bool toggleRigFavorite(const juce::File& file);
    juce::File notesFile() const { return favoritesFile.getSiblingFile("RigNotes-v1.rigmeta"); }
    void chooseFolder() { choose.onClick(); }
    void scanChanges() { scanPlugins(false); }
    void pluginMenu(juce::Component* anchor=nullptr);
    void focusSearch()
    {
        scope.setSelectedId(1,juce::dontSendNotification);
        category.setSelectedId(1,juce::dontSendNotification);
        filter();
        search.grabKeyboardFocus();
        search.selectAll();
    }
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
    void selectedRowsChanged(int) override;
    void toggleFavorite();
    bool updateFavorite(const juce::String&);
    void importFiles();
    int selection=-1, revision=0;
    juce::StringArray favorites;
    juce::File favoritesFile;
    juce::ComboBox scope, directory;
    juce::StringArray directories;
    int folderView=0;
    juce::TextButton refreshButton{"Refresh"}, importButton{"Import"}, favorite{"Favorite"},
                     reveal{"Show file"}, use{"Load"};
    juce::Label summary, info, empty;
    juce::ThreadPool inspector{1};
    void scanPlugins(bool force);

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
