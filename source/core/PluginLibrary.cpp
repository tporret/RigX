#include "PluginHostManager.h"

namespace rigx
{
namespace
{
juce::Result writeXml(const juce::File& dir,const juce::String& name,const juce::XmlElement& data)
{
    if (dir==juce::File()) return juce::Result::ok();
    if (auto result=dir.createDirectory();result.failed()) return result;
    juce::TemporaryFile temp(dir.getChildFile(name));
    if (!data.writeTo(temp.getFile()) || !temp.overwriteTargetFileWithTemporary())
        return juce::Result::fail("Could not save RigX library file: "+name);
    return juce::Result::ok();
}
}

void PluginHostManager::openLibrary(const juce::File& directory,const juce::File& assets)
{
    cacheDir=directory;
    knownPlugins.clear();
    stamps.clear();
    lv2Paths.clear();
    lv2Bundles.clear();
    folders=juce::FileSearchPath();
    libraryFolder=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("RigX");
    notice.clear();
    if (auto result=readManifests(assets);result.failed()) notice=result.getErrorMessage();
    if (directory==juce::File()) return;
    if (auto xml=juce::XmlDocument::parse(directory.getChildFile("Folders.xml")))
    {
        const auto root=xml->getStringAttribute("library");
        if (juce::File::isAbsolutePath(root)) libraryFolder=juce::File(root);
        for (auto* entry:xml->getChildWithTagNameIterator("PATH"))
        {
            const auto path=entry->getStringAttribute("dir");
            if (juce::File::isAbsolutePath(path)) folders.addIfNotAlreadyThere(juce::File(path));
        }
    }
    const auto file=directory.getChildFile("Plugins-v1.xml");
    if (!file.existsAsFile()) return;
    auto xml=juce::XmlDocument::parse(file);
    if (!xml || !xml->hasTagName("RIGXPLUGINS") || xml->getIntAttribute("version")!=1)
    {
        notice="Plugin cache unreadable. Use Scan FX to rebuild it.";
        return;
    }
    for (auto* e:xml->getChildWithTagNameIterator("LV2PATH"))
        if (juce::File::isAbsolutePath(e->getStringAttribute("dir")))
            lv2Paths.add(e->getStringAttribute("dir"));
    int missing=0;
    for (auto* entry:xml->getChildWithTagNameIterator("PLUGIN"))
    {
        juce::PluginDescription d;
        if (!d.loadFromXml(*entry) || d.name.isEmpty() || d.fileOrIdentifier.isEmpty()
            || !getAvailableFormatNames().contains(d.pluginFormatName)
            || (d.pluginFormatName!="LV2" && !juce::File::isAbsolutePath(d.fileOrIdentifier)))
        {
            notice="Incomplete plugin cache. Use Scan FX to refresh it.";
            continue;
        }
        const auto bundle=entry->getStringAttribute("bundle");
        if (d.pluginFormatName=="LV2" && juce::File::isAbsolutePath(bundle))
            lv2Bundles[d.fileOrIdentifier]=juce::File(bundle);
        knownPlugins.addType(d);
        stamps[d.fileOrIdentifier]=entry->getStringAttribute("stamp");
        if (unavailable(d)) ++missing;
    }
    knownPlugins.sort(juce::KnownPluginList::sortAlphabetically,true);
    if (missing) notice=juce::String(missing)+" unavailable plugins. Check folders and Scan FX.";
}

bool PluginHostManager::unavailable(const juce::PluginDescription& d) const
{
    if (d.pluginFormatName=="LV2")
    {
        const auto found=lv2Bundles.find(d.fileOrIdentifier);
        return found!=lv2Bundles.end() && !found->second.isDirectory();
    }
    return d.pluginFormatName!="LV2" && juce::File::isAbsolutePath(d.fileOrIdentifier)
           && !juce::File(d.fileOrIdentifier).exists();
}

juce::Result PluginHostManager::saveFolders() const
{
    juce::XmlElement data("FOLDERS");
    data.setAttribute("library",libraryFolder.getFullPathName());
    for (int i=0;i<folders.getNumPaths();++i)
        data.createNewChildElement("PATH")->setAttribute("dir",folders[i].getFullPathName());
    return writeXml(cacheDir,"Folders.xml",data);
}

juce::Result PluginHostManager::saveCache() const
{
    juce::XmlElement data("RIGXPLUGINS");
    data.setAttribute("version",1);
    for (auto& path:lv2Paths)
        data.createNewChildElement("LV2PATH")->setAttribute("dir",path);
    for (const auto& d:knownPlugins.getTypes())
    {
        auto xml=d.createXml();
        if (auto b=lv2Bundles.find(d.fileOrIdentifier);b!=lv2Bundles.end())
            xml->setAttribute("bundle",b->second.getFullPathName());
        auto it=stamps.find(d.fileOrIdentifier);
        if (it!=stamps.end()) xml->setAttribute("stamp",it->second);
        data.addChildElement(xml.release());
    }
    return writeXml(cacheDir,"Plugins-v1.xml",data);
}
}
