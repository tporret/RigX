#pragma once
#include <juce_core/juce_core.h>

namespace rigx
{
inline juce::File rigAssets()
{
#ifdef RIGX_ASSETS
    return juce::File(RIGX_ASSETS); // Test fixture root
#else
    auto dir = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    if (dir.getParentDirectory().getFileName() == "Contents")
        dir = dir.getParentDirectory().getChildFile("Resources");
    const auto packaged = dir.getChildFile("assets");
    if (packaged.isDirectory()) return packaged;
    // Developer builds run directly from the CMake output tree.
    for (int i = 0; i < 8; ++i, dir = dir.getParentDirectory())
        if (dir.getChildFile("source/core/RigAssets.h").existsAsFile()
            && dir.getChildFile("CMakeLists.txt").existsAsFile())
            return dir.getChildFile("assets");
    return packaged;
#endif
}
}
