cmake_minimum_required(VERSION 3.22)

project(RigX VERSION 0.9.83 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_library(RigXSpectral STATIC source/dsp/spectral/StereoSTFT.cpp source/dsp/spectral/Transpose.cpp
    source/dsp/spectral/Ethereal.cpp source/dsp/spectral/Silence.cpp)
target_include_directories(RigXSpectral PUBLIC source/dsp/spectral)
target_compile_features(RigXSpectral PUBLIC cxx_std_20)

add_library(RigXSpatial STATIC source/dsp/spatial/Ceiling.cpp
    source/dsp/spatial/Flux.cpp source/dsp/spatial/Nebula.cpp source/dsp/spatial/AmbientFdnVerb.cpp
    source/dsp/spatial/MicroPitchDelay.cpp source/dsp/spatial/CrystalsReverseDelay.cpp)
target_include_directories(RigXSpatial PUBLIC source/dsp/spatial)

set(RIGX_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE" CACHE PATH
    "Path to a JUCE checkout")
if (EXISTS "${RIGX_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${RIGX_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    find_package(JUCE CONFIG QUIET)
    if (NOT JUCE_FOUND)
        message(FATAL_ERROR
            "JUCE was not found. Add JUCE under external/JUCE or configure "
            "with -DJUCE_DIR=<JUCE CMake package directory>.")
    endif()
endif()

set_source_files_properties(source/core/ClapHost.cpp source/ui/MainComponent.cpp tests/GraphEngineTests.cpp PROPERTIES COMPILE_DEFINITIONS RIGX_VERSION_STRING="${PROJECT_VERSION}")

include(FetchContent)
FetchContent_Declare(namcore
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG c52bc01c510fefeb466b674a6f4441719f690177
    GIT_SUBMODULES Dependencies/eigen
    SOURCE_SUBDIR rigx-no-tools)
FetchContent_Declare(rtneural
    GIT_REPOSITORY https://github.com/jatinchowdhury18/RTNeural.git
    GIT_TAG 197ff7c8bc7cef91b465c80c847f1aad475db901
    GIT_SUBMODULES ""
    SOURCE_SUBDIR rigx-headers-only)
FetchContent_Declare(clapsdk
    GIT_REPOSITORY https://github.com/free-audio/clap.git
    GIT_TAG e0657772aac32bb40ab383d9bc2e342ee77aab6a
    SOURCE_SUBDIR rigx-headers-only)
FetchContent_MakeAvailable(namcore rtneural clapsdk)
file(GLOB nam_sources "${namcore_SOURCE_DIR}/NAM/*.cpp" "${namcore_SOURCE_DIR}/NAM/*/*.cpp")
add_library(RigXModels OBJECT ${nam_sources} source/core/Capture.cpp)
set_target_properties(RigXModels PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(RigXModels SYSTEM PUBLIC
    "${namcore_SOURCE_DIR}" "${namcore_SOURCE_DIR}/Dependencies/eigen"
    "${namcore_SOURCE_DIR}/Dependencies/nlohmann" "${rtneural_SOURCE_DIR}")
target_compile_definitions(RigXModels PUBLIC NAM_ENABLE_A2_FAST NAM_SAMPLE_FLOAT
    NOMINMAX RTNEURAL_DEFAULT_ALIGNMENT=16 RTNEURAL_USE_STL=1)
if(MSVC)
    target_compile_options(RigXModels PRIVATE /bigobj /MP4)
endif()

juce_add_plugin(RigX
    COMPANY_NAME "RigX"
    BUNDLE_ID "audio.rigx.plugin"
    PLUGIN_MANUFACTURER_CODE RgX1
    PLUGIN_CODE Rg01
    PRODUCT_NAME "RigX"
    DESCRIPTION "Modular guitar rig host"
    FORMATS VST3 Standalone
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx|Tools")

set(host_sources source/core/PluginHostManager.cpp source/core/PluginLibrary.cpp source/core/ClapHost.cpp source/core/Manifest.cpp)
juce_add_binary_data(RigXProfiles HEADER_NAME InterfaceProfiles.h NAMESPACE InterfaceProfiles SOURCES assets/interface_profiles.json)
set(editor_sources
    source/ui/CalibrationPanel.cpp
    source/core/Tuner.cpp
    source/ui/TunerPanel.cpp
    source/core/PreAmpLooper.cpp
    source/core/JamEngine.cpp
    source/ui/LooperPanel.cpp
    source/ui/JamPanel.cpp
    source/ui/MainComponent.cpp
    source/ui/MidiLearn.cpp
    source/ui/SignalChainView.cpp
    source/ui/BlockFaceplateView.cpp
    source/ui/PresetBrowser.cpp
    source/ui/CustomLookAndFeel.cpp)
target_sources(RigX PRIVATE
    source/core/ModelNode.cpp
    source/PluginProcessor.cpp
    source/core/GraphEngine.cpp
    source/core/MidiLearnEngine.cpp
    source/core/RoutingPlan.cpp
    source/core/BuiltInNodes.cpp
    source/core/NativeEffects.cpp
    ${host_sources}
    source/core/AssetCatalog.cpp
    source/core/RigSerializer.cpp
    ${editor_sources})

target_include_directories(RigX PRIVATE source "${clapsdk_SOURCE_DIR}/include")

if(WIN32)
    option(RIGX_UI_PREVIEW "Build alongside the running standalone" OFF)
    if(RIGX_UI_PREVIEW)
        set_target_properties(RigX_Standalone PROPERTIES RUNTIME_OUTPUT_DIRECTORY_RELEASE
            "${CMAKE_BINARY_DIR}/RigX_artefacts/Release/Preview")
    endif()
    target_compile_definitions(RigX PUBLIC JUCE_ASIO=1)
    target_include_directories(RigX PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/external/asio")
endif()

target_compile_definitions(RigX PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_LV2=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_UNIT_TESTS=1)

# NAM architectures register via static initialisers; link their objects directly.
foreach(wrapper RigX_VST3 RigX_Standalone)
    target_link_libraries(${wrapper} PRIVATE RigXModels)
endforeach()
target_link_libraries(RigX PRIVATE RigXProfiles RigXSpatial RigXSpectral
    juce::juce_audio_utils juce::juce_cryptography
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

option(RIGX_BUILD_TESTS "Build RigX unit tests" ON)
if (RIGX_BUILD_TESTS)
    enable_testing()
    find_package(Python3 3.10 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME RigXHaloBaseline COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/halo/verify_baseline.py")
        add_test(NAME RigXHaloCircuit COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/halo/test_reference.py")
    endif()
    add_executable(RigXHaloOptics tests/HaloOpticsTests.cpp)
    add_test(NAME RigXHaloOptics COMMAND RigXHaloOptics
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/dsp/halo/OPTICS_TRANSIENT.csv"
        "${CMAKE_CURRENT_BINARY_DIR}/halo-optics-$<CONFIG>.csv")
    if(Python3_Interpreter_FOUND)
        add_test(NAME RigXHaloOpticalSweep COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/halo/optical_sweep.py"
            "${CMAKE_CURRENT_BINARY_DIR}/halo-optics-$<CONFIG>.csv"
            "${CMAKE_CURRENT_BINARY_DIR}/halo-sweep-$<CONFIG>.csv")
        set_tests_properties(RigXHaloOptics PROPERTIES FIXTURES_SETUP HaloTrajectory)
        set_tests_properties(RigXHaloOpticalSweep PROPERTIES FIXTURES_REQUIRED HaloTrajectory)
    endif()
    add_executable(RigXUniVibeTests tests/UniVibeTests.cpp)
    add_test(NAME RigXUniVibe COMMAND RigXUniVibeTests
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/dsp/halo/LTSPICE_AC.csv")
    add_executable(RigXModulationTests tests/ModulationTests.cpp)
    add_test(NAME RigXHaloModulation COMMAND RigXModulationTests)
    add_executable(RigXHarmonicTests tests/HarmonicTests.cpp)
    add_test(NAME RigXHarmonicTremolo COMMAND RigXHarmonicTests
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/dsp/halo/HARMONIC_AC.csv")
    add_executable(RigXBiasTests tests/BiasTests.cpp)
    add_test(NAME RigXBiasTremolo COMMAND RigXBiasTests
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/dsp/halo/BIAS_TRANSIENT.csv")
    add_executable(RigXOpticalTests tests/OpticalTests.cpp)
    add_test(NAME RigXOpticalTremolo COMMAND RigXOpticalTests
        "${CMAKE_CURRENT_SOURCE_DIR}/docs/dsp/halo/TREMOLO_TRANSIENT.csv")
    add_executable(RigXHaloBench tools/dsp/HaloBench.cpp)
    add_test(NAME RigXHaloMeasurements COMMAND RigXHaloBench "${CMAKE_CURRENT_BINARY_DIR}/halo-$<CONFIG>.csv")
    if(Python3_Interpreter_FOUND)
        add_test(NAME RigXUniVibeRates COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/halo/check_rates.py"
            "${CMAKE_CURRENT_BINARY_DIR}/halo-$<CONFIG>.csv")
        set_tests_properties(RigXHaloMeasurements PROPERTIES FIXTURES_SETUP HaloAudio)
        set_tests_properties(RigXUniVibeRates PROPERTIES FIXTURES_REQUIRED HaloAudio)
    endif()
    add_executable(RigXHaloQualification tests/HaloQualification.cpp)
    add_test(NAME RigXHaloQualification COMMAND RigXHaloQualification)
    add_executable(RigXHaloScience tools/dsp/HaloScience.cpp)
    add_test(NAME RigXHaloScience COMMAND RigXHaloScience "${CMAKE_CURRENT_BINARY_DIR}/science-$<CONFIG>")
    if(Python3_Interpreter_FOUND)
        set_tests_properties(RigXHaloScience PROPERTIES FIXTURES_SETUP HaloScience)
        add_test(NAME RigXHaloRegression COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/halo/regression.py"
            "${CMAKE_CURRENT_BINARY_DIR}/halo-$<CONFIG>.csv"
            "${CMAKE_CURRENT_BINARY_DIR}/science-$<CONFIG>")
        set_tests_properties(RigXHaloRegression PROPERTIES FIXTURES_REQUIRED "HaloAudio;HaloScience")
    endif()
    add_executable(RigXHaloTests tests/HaloTests.cpp)
    add_test(NAME RigXHalo COMMAND RigXHaloTests)
    add_executable(RigXSpectralTests tests/SpectralTests.cpp)
    target_link_libraries(RigXSpectralTests PRIVATE RigXSpectral)
    add_test(NAME RigXFaceplates COMMAND RigXTests --faceplates)
    add_test(NAME RigXAssetCatalog COMMAND RigXTests --asset-catalog)
    add_test(NAME RigXFactory COMMAND RigXTests --factory)
    set_tests_properties(RigXFactory PROPERTIES SKIP_RETURN_CODE 77)
    foreach(case Learn Pedal Looper State Dense Editor)
        add_test(NAME RigXMidi${case} COMMAND RigXTests --midi ${case})
    endforeach()
    add_test(NAME RigXCalibration COMMAND RigXTests --calibration)
    add_test(NAME RigXTunerPitch COMMAND RigXTests --tuner-pitch)
    add_test(NAME RigXTunerEditor COMMAND RigXTests --tuner-editor)
    add_test(NAME RigXSilenceDSP COMMAND RigXSpectralTests silence)
    add_test(NAME RigXSilenceRouting COMMAND RigXTests --silence)
    add_test(NAME RigXEtherealDSP COMMAND RigXSpectralTests ethereal)
    add_test(NAME RigXPedalTools COMMAND RigXTests --pedal-tools)
    add_executable(RigXDspBench tests/DspBench.cpp)
    target_link_libraries(RigXDspBench PRIVATE RigXSpatial)
    add_test(NAME RigXDspMeasurements COMMAND RigXDspBench "${CMAKE_CURRENT_BINARY_DIR}/dsp-$<CONFIG>.csv")
    add_executable(RigXForgeIdle tests/ForgeIdle.cpp)
    add_test(NAME RigXForgeIdle COMMAND RigXForgeIdle "${CMAKE_CURRENT_BINARY_DIR}/forge-idle-$<CONFIG>.csv")
    add_executable(RigXForgeBench tests/ForgeBench.cpp)
    add_test(NAME RigXForgeResponse COMMAND RigXForgeBench "${CMAKE_CURRENT_BINARY_DIR}/forge-$<CONFIG>.csv")
    if(Python3_Interpreter_FOUND)
        add_test(NAME RigXForgeLoopMargins COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/feedback.py")
        add_test(NAME RigXForgeFeedback COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_feedback.py")
        add_test(NAME RigXForgeSupply COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_supply.py")
        add_test(NAME RigXForgeTransformer COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_transformer.py")
        add_test(NAME RigXForgeImpedance COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_transformer.py" --sweep)
        add_test(NAME RigXForgeInverter COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_inverter.py")
        add_test(NAME RigXForgeScreen COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_valve.py" --model C3)
        add_test(NAME RigXForgeResistance COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_valve.py" --model C2)
        add_test(NAME RigXForgeValve COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_valve.py")
        add_test(NAME RigXForgePair COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/check_pair.py")
    endif()
    add_executable(RigXForgeScience tests/ForgeScience.cpp)
    set(forge_measurements "${CMAKE_CURRENT_BINARY_DIR}/forge-science-$<CONFIG>.csv")
    add_test(NAME RigXForgeScience COMMAND RigXForgeScience "${forge_measurements}"
        "${CMAKE_CURRENT_BINARY_DIR}/forge-timing-$<CONFIG>.csv")
    set_tests_properties(RigXForgeScience PROPERTIES FIXTURES_SETUP ForgeMeasurements)
    if(Python3_Interpreter_FOUND)
        add_test(NAME RigXForgeRegression COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/forge/science.py" "${forge_measurements}")
        set_tests_properties(RigXForgeRegression PROPERTIES FIXTURES_REQUIRED ForgeMeasurements)
    endif()
    add_executable(RigXForgeRealtime tests/ForgeRealtime.cpp)
    add_test(NAME RigXForgeRealtime COMMAND RigXForgeRealtime)
    add_executable(RigXPowerTests tests/PowerAmpTests.cpp)
    add_test(NAME RigXPowerCore COMMAND RigXPowerTests)
    set(RIGX_POWER_FIXTURE "" CACHE FILEPATH "Optional calibrated power-stage waveform fixture")
    if(RIGX_POWER_FIXTURE)
        add_test(NAME RigXPowerReference COMMAND RigXPowerTests "${RIGX_POWER_FIXTURE}")
    endif()
    add_test(NAME RigXPhase COMMAND RigXTests --phase "${CMAKE_CURRENT_BINARY_DIR}/phase-$<CONFIG>.csv")
    add_test(NAME RigXGainIntegrity COMMAND RigXTests --gain-integrity)
    add_test(NAME RigXAutomation COMMAND RigXTests --automation "${CMAKE_CURRENT_BINARY_DIR}/automation-$<CONFIG>.csv")
    add_test(NAME RigXAliasing COMMAND RigXTests --aliasing "${CMAKE_CURRENT_BINARY_DIR}/aliasing-$<CONFIG>.csv")
    add_test(NAME RigXRealtime COMMAND RigXTests --realtime)
    add_test(NAME RigXPowerGraph COMMAND RigXTests --power-amp)
    add_test(NAME RigXTimber COMMAND RigXTests --timber)
    add_test(NAME RigXUndertow COMMAND RigXTests --undertow)
    add_test(NAME RigXHush COMMAND RigXTests --hush)
    add_test(NAME RigXEmber COMMAND RigXTests --ember)
    add_test(NAME RigXSculpt COMMAND RigXTests --sculpt)
    add_test(NAME RigXTwin COMMAND RigXTests --twin)
    add_test(NAME RigXBigSqueeze COMMAND RigXTests --big-squeeze)
    add_test(NAME RigXFracture COMMAND RigXTests --fracture)
    add_test(NAME RigXPatina COMMAND RigXTests --patina)
    add_test(NAME RigXEtherealRouting COMMAND RigXTests --ethereal)
    add_test(NAME RigXTransposePitch COMMAND RigXSpectralTests transpose)
    add_test(NAME RigXTransposeRouting COMMAND RigXTests --transpose)
    add_test(NAME RigXSpectralUnity COMMAND RigXSpectralTests unity)
    add_test(NAME RigXSpectralLatency COMMAND RigXSpectralTests latency)
    add_test(NAME RigXSpectralRealtime COMMAND RigXSpectralTests realtime)
    add_executable(RigXSpatialTests tests/SpatialTests.cpp)
    target_link_libraries(RigXSpatialTests PRIVATE RigXSpatial)
    add_test(NAME RigXPerformanceCore COMMAND RigXSpatialTests --performance)
    add_test(NAME RigXPerformanceRouting COMMAND RigXTests --performance)
    add_test(NAME RigXSpatialCore COMMAND RigXSpatialTests)
    set(test_pack "${CMAKE_CURRENT_BINARY_DIR}/host-fixtures/$<CONFIG>/starter_pack")
    juce_add_plugin(RigXProbe
        COMPANY_NAME RigX PLUGIN_MANUFACTURER_CODE RgX1 PLUGIN_CODE Rpr1
        PRODUCT_NAME "RigXProbe" FORMATS VST3 LV2
        LV2URI "https://rigx.audio/test/probe" COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(RigXProbe PRIVATE tests/Probe.cpp)
    target_compile_definitions(RigXProbe PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(RigXProbe PRIVATE juce::juce_audio_processors)
    foreach(format VST3 LV2)
        get_target_property(probe_bundle RigXProbe_${format} JUCE_PLUGIN_ARTEFACT_FILE)
        add_custom_command(TARGET RigXProbe_${format} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${probe_bundle}"
                "${test_pack}/RigXProbe.$<LOWER_CASE:${format}>" VERBATIM)
    endforeach()
    file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/host-fixtures/$<CONFIG>/manifests/probe.json"
        CONTENT [[{"schemaVersion":1,"pluginId":"test.probe","match":["audio.rigx.probe"],"display_name":"Probe","category":"Mod","theme":"test","controls":[{"param_id":"42","label":"Gain","type":"slider","format":"percent"}]}]])
    add_library(ClapProbe MODULE tests/ClapProbe.cpp)
    target_include_directories(ClapProbe PRIVATE "${clapsdk_SOURCE_DIR}/include")
    set_target_properties(ClapProbe PROPERTIES PREFIX "" SUFFIX ".clap" LIBRARY_OUTPUT_DIRECTORY "${test_pack}")
    add_executable(RigXTests
        ${host_sources}
        tests/GraphEngineTests.cpp
        tests/MidiTests.cpp
        tests/FactoryTests.cpp
        tests/LooperTests.cpp
        tests/RealtimeTests.cpp
        tests/AliasingTests.cpp
        tests/AutomationTests.cpp
        tests/GainTests.cpp
        tests/PhaseTests.cpp
        tests/JamTests.cpp
        tests/PersistenceTests.cpp
        source/PluginProcessor.cpp
        ${editor_sources}
        source/core/BuiltInNodes.cpp
        source/core/NativeEffects.cpp
        source/core/ModelNode.cpp
        source/core/GraphEngine.cpp
    source/core/MidiLearnEngine.cpp
        source/core/RoutingPlan.cpp
        source/core/AssetCatalog.cpp
        source/core/RigSerializer.cpp)
    add_dependencies(RigXTests RigXProbe_VST3 RigXProbe_LV2 ClapProbe)
    target_include_directories(RigXTests PRIVATE source "${clapsdk_SOURCE_DIR}/include")
    target_compile_definitions(RigXTests PRIVATE JUCE_UNIT_TESTS=1
        JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_LV2=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        RIGX_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets"
        RIGX_FIXTURES="${CMAKE_CURRENT_BINARY_DIR}/host-fixtures/$<CONFIG>"
        RIGX_A2_FILE="${namcore_SOURCE_DIR}/example_models/A2.nam")
    add_test(NAME RigXSpectralPDC COMMAND RigXTests --spectral-pdc)
    target_link_libraries(RigXTests PRIVATE RigXProfiles RigXSpatial RigXSpectral
        RigXModels
        juce::juce_audio_utils juce::juce_cryptography
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
    add_executable(RigXJamChordTests tests/JamChordTests.cpp)
    add_test(NAME RigXJamChords COMMAND RigXJamChordTests)
    add_test(NAME RigXTests COMMAND RigXTests)
    foreach(case seed reopen incremental session missing model worker)
        add_test(NAME RigXPersistence_${case} COMMAND RigXTests --persistence ${case})
    endforeach()
    set_tests_properties(RigXPersistence_seed PROPERTIES FIXTURES_SETUP rigxCache)
    set_tests_properties(RigXPersistence_reopen RigXPersistence_session RigXPersistence_missing
                         PROPERTIES FIXTURES_REQUIRED rigxCache)
    foreach(case drums clock fretboard editor)
        add_test(NAME RigXJam_${case} COMMAND RigXTests --jam ${case})
    endforeach()
    foreach(case placement audio clock allocations preset)
        add_test(NAME RigXLooper_${case} COMMAND RigXTests --looper ${case})
    endforeach()
    add_test(NAME RigXAsymmetricLatency COMMAND RigXTests --asymmetric-latency)
    add_test(NAME RigXRouting COMMAND RigXTests --routing)
    add_test(NAME RigXRoutingState COMMAND RigXTests --routing-state)
    add_test(NAME RigXGate COMMAND RigXTests --gate)
    add_test(NAME RigXSqueezeLift COMMAND RigXTests --squeeze-lift)
    add_test(NAME RigXDirt COMMAND RigXTests --dirt)
    add_test(NAME RigXContour COMMAND RigXTests --contour)
    add_test(NAME RigXSpatialRouting COMMAND RigXTests --spatial)
    add_test(NAME RigXNativeState COMMAND RigXTests --native-state)
    add_test(NAME RigXAnalogDrive COMMAND RigXTests --analog-drive)
    add_test(NAME RigXModulation COMMAND RigXTests --modulation)
    add_test(NAME RigXBucketDelay COMMAND RigXTests --bucket-delay)
    add_test(NAME RigXAnalogState COMMAND RigXTests --analog-state)
    add_test(NAME RigXPedalLoaders COMMAND RigXTests --pedal-loaders)
    add_test(NAME RigXDualIR COMMAND RigXTests --dual-ir)
    add_test(NAME RigXCrossover COMMAND RigXTests --crossover)
    # Independent upstream build without NAM_ENABLE_A2_FAST. Never link into the app.
    add_executable(RigXFoundryGeneric tests/FoundryInference.cpp ${nam_sources})
    target_include_directories(RigXFoundryGeneric SYSTEM PRIVATE "${namcore_SOURCE_DIR}"
        "${namcore_SOURCE_DIR}/Dependencies/eigen" "${namcore_SOURCE_DIR}/Dependencies/nlohmann")
    target_compile_definitions(RigXFoundryGeneric PRIVATE NAM_SAMPLE_FLOAT NOMINMAX)
    if(MSVC)
        target_compile_options(RigXFoundryGeneric PRIVATE /bigobj /MP4)
    endif()
    add_executable(RigXFoundryInference tests/FoundryInference.cpp)
    target_link_libraries(RigXFoundryInference PRIVATE RigXModels)
    foreach(test RigXFoundryGeneric RigXFoundryInference)
        add_test(NAME ${test} COMMAND ${test} "${namcore_SOURCE_DIR}/example_models/A2.nam"
            "${CMAKE_CURRENT_BINARY_DIR}/foundry-$<CONFIG>")
    endforeach()
    set_tests_properties(RigXFoundryGeneric PROPERTIES FIXTURES_SETUP FoundryGeneric)
    set_tests_properties(RigXFoundryInference PROPERTIES FIXTURES_REQUIRED FoundryGeneric)
    add_executable(RigXFoundryRates tests/FoundryRates.cpp)
    target_link_libraries(RigXFoundryRates PRIVATE RigXModels)
    add_test(NAME RigXFoundryRates COMMAND RigXFoundryRates "${CMAKE_CURRENT_BINARY_DIR}/foundry-$<CONFIG>/rates")
    add_executable(RigXFoundryAudit tests/FoundryAudit.cpp)
    target_link_libraries(RigXFoundryAudit PRIVATE RigXModels)
    add_test(NAME RigXFoundryAudit COMMAND RigXFoundryAudit
        "${namcore_SOURCE_DIR}/example_models" "${CMAKE_CURRENT_BINARY_DIR}/foundry-$<CONFIG>")
    add_test(NAME RigXFoundryRealtime COMMAND RigXTests --foundry-realtime)
    add_test(NAME RigXFoundryRouting COMMAND RigXTests --foundry-routing "${CMAKE_CURRENT_BINARY_DIR}/foundry-routing-$<CONFIG>.csv")
    if(Python3_Interpreter_FOUND)
        set_tests_properties(RigXFoundryRouting PROPERTIES FIXTURES_SETUP FoundryRouting)
        add_test(NAME RigXFoundryBaseline COMMAND "${Python3_EXECUTABLE}" -B
            "${CMAKE_CURRENT_SOURCE_DIR}/tools/dsp/foundry/verify_baseline.py"
            "${CMAKE_CURRENT_BINARY_DIR}/foundry-routing-$<CONFIG>.csv")
        set_tests_properties(RigXFoundryBaseline PROPERTIES FIXTURES_REQUIRED FoundryRouting)
    endif()
    add_test(NAME RigXFoundryLifecycle COMMAND RigXTests --foundry-lifecycle)
    add_test(NAME RigXFoundryIntegrity COMMAND RigXTests --foundry-integrity)
    add_test(NAME RigXFoundryChannels COMMAND RigXTests --foundry-channels)
    add_test(NAME RigXNAM COMMAND RigXTests --nam)
    add_test(NAME RigXAida COMMAND RigXTests --aida)
    add_test(NAME RigXModelSwap COMMAND RigXTests --model-swap)
    add_test(NAME RigXManifest COMMAND RigXTests --manifest)
    add_test(NAME RigXEditor COMMAND RigXTests --editor)
    add_test(NAME RigXTemplates COMMAND RigXTests --templates)
    add_test(NAME RigXMeters COMMAND RigXTests --meters)
    add_test(NAME RigXNewRig COMMAND RigXTests --new-rig)
    add_test(NAME RigXPluginState COMMAND RigXTests --plugin-state)
    add_test(NAME RigXNAMConversion COMMAND RigXTests --nam-conversion)
    foreach(format VST3 LV2 CLAP)
        add_test(NAME RigXHost${format} COMMAND RigXTests --host ${format})
    endforeach()
endif()
