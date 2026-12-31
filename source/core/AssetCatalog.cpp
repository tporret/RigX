#include "AssetCatalog.h"
#include <juce_cryptography/juce_cryptography.h>
#include <map>

namespace rigx
{
namespace
{
using namespace juce;
using Kind=AssetCatalog::Kind;
File under(const File& root,const String& path)
{
    if (root==File() || path.isEmpty() || path.containsAnyOf("\\:") || path.startsWithChar('/')
        || path.endsWithChar('/') || path.contains("//")) return {};
    auto result=root;
    for (const auto& part:StringArray::fromTokens(path,"/",""))
    {
        if (part.isEmpty() || part=="." || part==".." || part.endsWithChar('.') || part.endsWithChar(' ')) return {};
        result=result.getChildFile(part);
        if (result.isSymbolicLink()) return {};
    }
    return result.isAChildOf(root)?result:File();
}
String relative(const File& file,const File& root)
{
    return file.getRelativePathFrom(root).replaceCharacter(juce_wchar(92),'/');
}
Kind slotKind(const String& type)
{
    if (type=="nam" || type=="namPedal") return Kind::nam;
    if (type=="aidax") return Kind::aidax;
    if (type=="dualIR" || type=="irReverb") return Kind::impulse;
    if (type=="hosted") return Kind::plugin;
    return Kind::unknown;
}
}

AssetCatalog::AssetCatalog(juce::File personal,juce::File factoryRoot)
    : factory(factoryRoot),user(personal) {}

AssetCatalog::Kind AssetCatalog::classify(const juce::File& file)
{
    if (file.hasFileExtension("rigx")) return Kind::rig;
    if (file.hasFileExtension("nam")) return Kind::nam;
    if (file.hasFileExtension("aidax;json")) return Kind::aidax;
    if (file.hasFileExtension("wav")) return Kind::impulse;
    return Kind::unknown;
}

juce::Result AssetCatalog::discoverFactory()
{
    using namespace juce;
    entries.clear();
    auto manifest=factory.getChildFile("Factory.rigassets");
    auto data=JSON::parse(manifest);
    StringArray ids,paths;
    std::vector<Asset> catalog;
    if (manifest.existsAsFile())
    {
        const auto* assets=data["assets"].getArray();
        if (int(data["version"])!=1 || !assets || assets->isEmpty()) return Result::fail("Invalid factory asset manifest.");
        for (const auto& row:*assets)
        {
            Asset a;
            const auto path=row["path"].toString();
            a.file=under(factory,path);
            a.kind=classify(a.file);
            a.factory=true;
            a.id=row["id"].toString();
            a.creator=row["creator"].toString();
            a.source=row["source"].toString();
            a.distribution=row["distribution"].toString();
            a.expected=row["sha256"].toString().toLowerCase();
            const auto name=a.kind==Kind::rig?"rig":a.kind==Kind::nam?"nam":a.kind==Kind::aidax?"aidax":"ir";
            if (a.file==File() || a.kind==Kind::unknown || row["kind"].toString()!=name ||
                a.id.isEmpty() || ids.contains(a.id,true) || paths.contains(path,true) ||
                a.creator.isEmpty() || a.source.isEmpty() || (a.distribution!="local-only" && a.distribution!="included") ||
                a.expected.length()!=64 || !a.expected.containsOnly("0123456789abcdef"))
                return Result::fail("Invalid factory asset entry: "+path);
            paths.add(path);
            ids.add(a.id);
            if (!a.file.existsAsFile()) a.health=Health::missing;
            catalog.push_back(a);
        }
    }
    else
    {
        // Older installations supplied loose presets without a manifest.
        auto presets=factory.findChildFiles(File::findFiles,false,"*.rigx");
        presets.sort();
        for (const auto& file:presets)
        {
            Asset a;
            a.file=file; a.kind=Kind::rig; a.factory=true;
            a.id="legacy/"+file.getFileName(); a.distribution="unknown";
            catalog.push_back(a);
        }
    }
    entries=std::move(catalog);
    return Result::ok();
}

juce::Result AssetCatalog::discover()
{
    using namespace juce;
    auto result=discoverFactory();
    if (user!=File() && user.isDirectory() && user!=factory && !user.isAChildOf(factory))
    {
        auto local=user.findChildFiles(File::findFiles,true,"*.rigx;*.nam;*.aidax;*.json;*.wav",File::FollowSymlinks::no);
        local.sort();
        for (const auto& file:local)
        {
            if (file.isAChildOf(factory) || file.getFileName()=="LibraryFavorites.json") continue;
            Asset a;
            a.file=file; a.kind=classify(file); a.id="user/"+relative(file,user);
            a.source="Personal library"; a.distribution="unknown";
            entries.push_back(a);
        }
    }
    return result;
}

juce::String AssetCatalog::digest(const juce::File& file)
{
    juce::FileInputStream stream(file);
    if (!stream.openedOk()) return {};
    if (file.hasFileExtension("rigx"))
    {
        // Canonical LF for presets checked out on Windows. Models and IRs are byte exact.
        const auto text=stream.readEntireStreamAsString().replace("\r\n","\n");
        if (stream.getStatus().failed()) return {};
        return juce::SHA256(text.toRawUTF8(),text.getNumBytesAsUTF8()).toHexString();
    }
    juce::SHA256 hash(stream);
    if (stream.getStatus().failed() || stream.getPosition()!=stream.getTotalLength()) return {};
    return hash.toHexString();
}

void AssetCatalog::verify()
{
    std::map<juce::String,juce::String> seen;
    for (auto& a:entries)
    {
        a.duplicateOf.clear();
        a.digest.clear();
        if (!a.file.existsAsFile()) {a.health=Health::missing; continue;}
        a.digest=digest(a.file);
        if (a.digest.isEmpty()) {a.health=Health::unreadable; continue;}
        a.health=a.expected.isNotEmpty() && a.expected!=a.digest ? Health::changed : Health::ready;
        auto [first,unique]=seen.emplace(a.digest,a.id);
        if (!unique) a.duplicateOf=first->second;
    }
}

juce::File AssetCatalog::resolve(const juce::String& ref,const juce::File& rig) const
{
    if (ref.startsWith("factory://"))
    {
        auto name=ref.substring(10);
        if (name.containsChar('/') || !name.endsWithIgnoreCase(".nam")) return {};
        return under(factory,"NAM/"+name);
    }
    if (ref.startsWith("rig://") && rig!=juce::File()) return under(rig.getParentDirectory(),ref.substring(6));
    if (ref.startsWith("library://")) return under(user,ref.substring(10));
    return juce::File::isAbsolutePath(ref)?juce::File(ref):juce::File();
}

juce::String AssetCatalog::portable(const juce::File& file,const juce::File& rig) const
{
    if (file.getParentDirectory()==factory.getChildFile("NAM") && file.hasFileExtension("nam"))
        return "factory://"+file.getFileName();
    if (rig!=juce::File() && file.isAChildOf(rig.getParentDirectory()))
        return "rig://"+relative(file,rig.getParentDirectory());
    if (user!=juce::File() && file.isAChildOf(user)) return "library://"+relative(file,user);
    return {};
}

void AssetCatalog::addReferences(juce::var& data,const juce::File& rig) const
{
    if (auto* slots=data["slots"].getArray())
        for (auto& slot:*slots)
        {
            auto type=slot["type"].toString();
            auto kind=slotKind(type);
            if (kind==Kind::unknown || kind==Kind::plugin) continue;
            for (auto key:{"a","b"})
            {
                if (*key=='b' && type!="dualIR") continue;
                auto path=slot[key].toString();
                if (!juce::File::isAbsolutePath(path)) continue;
                auto ref=portable(juce::File(path),rig);
                if (ref.isEmpty()) continue;
                auto* obj=slot.getDynamicObject();
                if (type=="nam" && ref.startsWith("factory://")) obj->setProperty(key,ref);
                else obj->setProperty(*key=='a'?"relativeA":"relativeB",ref);
            }
        }
}

juce::File AssetCatalog::locate(const juce::var& slot,const char* key,const juce::File& rig) const
{
    auto ref=slot[key].toString();
    auto original=resolve(ref,rig);
    if (original==juce::File() || original.existsAsFile() || !juce::File::isAbsolutePath(ref)) return original;
    auto hint=slot[*key=='a'?"relativeA":"relativeB"].toString();
    if (!hint.startsWith("rig://") && !hint.startsWith("library://") && !hint.startsWith("factory://")) return original;
    auto fallback=resolve(hint,rig);
    if (fallback.getFileName()==original.getFileName() && fallback.existsAsFile()) return fallback;
    return original;
}

void AssetCatalog::resolveReferences(juce::var& data,const juce::File& rig) const
{
    if (auto* slots=data["slots"].getArray())
        for (auto& slot:*slots)
        {
            const auto type=slot["type"].toString();
            const auto kind=slotKind(type);
            if (kind==Kind::unknown || kind==Kind::plugin) continue;
            for (auto key:{"a","b"})
            {
                if (*key=='b' && type!="dualIR") continue;
                auto file=locate(slot,key,rig);
                if (file!=juce::File()) slot.getDynamicObject()->setProperty(key,file.getFullPathName());
            }
        }
}

std::vector<AssetCatalog::Dependency> AssetCatalog::dependencies(const juce::var& data,const juce::File& rig,
                                                                const juce::StringArray& availablePlugins) const
{
    std::vector<Dependency> result;
    int index=0;
    if (auto* slots=data["slots"].getArray())
        for (const auto& slot:*slots)
        {
            ++index;
            auto type=slot["type"].toString();
            auto kind=slotKind(type);
            if (kind==Kind::unknown) continue;
            if (kind==Kind::plugin)
            {
                auto id=slot["plugin"].toString();
                result.push_back({index,kind,"plugin",id,{},availablePlugins.contains(id)});
                continue;
            }
            for (auto key:{"a","b"})
            {
                if (*key=='b' && type!="dualIR") continue;
                auto f=locate(slot,key,rig);
                result.push_back({index,kind,key,slot[key].toString(),f,f.existsAsFile() && classify(f)==kind});
            }
        }
    return result;
}
}
