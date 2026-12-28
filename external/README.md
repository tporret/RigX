# External dependencies

Windows builds use the Steinberg ASIO headers in `external/asio` from
MagicFoot's JUCE checkout. See `asio/LICENSE.txt` for licensing terms.

Place the JUCE checkout at `external/JUCE` (or provide an installed JUCE CMake
package). CMake FetchContent downloads pinned native model dependencies to
the build directory. For offline builds, set `FETCHCONTENT_SOURCE_DIR_NAMCORE`
and `FETCHCONTENT_SOURCE_DIR_RTNEURAL` to matching local checkouts.

- NeuralAmpModelerCore v0.6.2 (MIT), including its Eigen submodule (see Eigen
  `COPYING.README`, primarily MPL-2.0) and nlohmann JSON (MIT).
- RTNeural `197ff7c8` (BSD-3-Clause), dynamic STL backend.
- CLAP 1.2.11 headers (MIT), fetched by CMake. Override with
  `FETCHCONTENT_SOURCE_DIR_CLAPSDK` for offline builds.

The A2 example is used from the build tree by CTest, not bundled in the plugin.
VST3 and LV2 use JUCE hosting. CLAP uses the SDK directly. Test plugins
are built under the build tree only, not installed into system paths.
