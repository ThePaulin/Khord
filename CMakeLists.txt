cmake_minimum_required(VERSION 3.22)
project(Khord VERSION 0.3.8 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
option(KHORD_BUILD_PLUGIN "Build the Khord VST3" ON)
option(KHORD_ROUTING_PROBE "Build the original Cubase routing probe instead of Khord" OFF)
option(KHORD_SANITIZERS "Enable sanitizers for engine tests" OFF)
set(KHORD_SANITIZER_SET "address,undefined" CACHE STRING "Clang/GCC sanitizer set")

add_library(khord_engine STATIC
    Source/engine/TriadProbe.cpp
    Source/engine/Harmony.cpp
    Source/engine/Runs.cpp
    Source/engine/Keyswitches.cpp
    Source/engine/MidiLearn.cpp
    Source/engine/ChordEngine.cpp
    Source/engine/Performance.cpp
    Source/engine/History.cpp
    Source/engine/Suggestions.cpp
    Source/engine/Orchestration.cpp
    Source/engine/MoodPlanner.cpp
    Source/engine/SectionWriting.cpp
    Source/engine/MelodyPalette.cpp)
target_include_directories(khord_engine PUBLIC Source)
set_target_properties(khord_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(khord_engine PRIVATE /W4 /permissive-)
    set_source_files_properties(Source/engine/MoodPlanner.cpp PROPERTIES COMPILE_OPTIONS /fp:strict)
else()
    target_compile_options(khord_engine PRIVATE -Wall -Wextra -Wpedantic -Werror)
    set_source_files_properties(Source/engine/MoodPlanner.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
if(KHORD_SANITIZERS AND NOT MSVC)
    target_compile_options(khord_engine PUBLIC -fsanitize=${KHORD_SANITIZER_SET} -fno-omit-frame-pointer)
    target_link_options(khord_engine PUBLIC -fsanitize=${KHORD_SANITIZER_SET})
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(khord_engine_tests Tests/EngineTests.cpp)
    target_link_libraries(khord_engine_tests PRIVATE khord_engine)
    add_test(NAME engine COMMAND khord_engine_tests)
    set_tests_properties(engine PROPERTIES TIMEOUT 30)
    foreach(test IN ITEMS Harmony ChordEngine Performance Orchestration MelodyPalette)
        add_executable(khord_${test}_tests Tests/${test}Tests.cpp)
        target_link_libraries(khord_${test}_tests PRIVATE khord_engine)
        add_test(NAME ${test} COMMAND khord_${test}_tests)
        set_tests_properties(${test} PROPERTIES TIMEOUT 30)
    endforeach()
endif()

if(KHORD_BUILD_PLUGIN)
    include(FetchContent)
    # JUCE 8.0.18-security, peeled commit (not a moving branch/tag).
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG e929d107f59a7d14d826236bbe66fcc4ee46fdc8
        GIT_PROGRESS TRUE)
    FetchContent_MakeAvailable(JUCE)
    if(KHORD_ROUTING_PROBE)
        set(khord_product "Khord Routing Probe")
        set(khord_bundle "org.khord.routingprobe")
        set(khord_code Kh01)
        set(khord_sources Source/plugin/PluginProcessor.cpp)
        set(khord_tests Tests/ProcessorTests.cpp)
    else()
        set(khord_product "Khord")
        set(khord_bundle "org.khord.plugin")
        set(khord_code Kh02)
        set(khord_sources Source/plugin/PerformanceProcessor.cpp Source/plugin/PerformanceEditor.cpp
            Source/plugin/PresetStore.cpp Source/plugin/PresetPanel.cpp
            Source/plugin/OrchestrationMidi.cpp Source/plugin/OrchestrationPanel.cpp
            Source/plugin/PaletteMidi.cpp Source/plugin/PalettePanel.cpp
            Source/plugin/MidiPreview.cpp Source/plugin/PreviewControls.cpp Source/plugin/MidiNoteEditor.cpp)
        set(khord_tests Tests/PerformanceProcessorTests.cpp)
    endif()
    juce_add_plugin(Khord
        COMPANY_NAME "Khord Project"
        BUNDLE_ID "${khord_bundle}"
        PLUGIN_MANUFACTURER_CODE Khrd
        PLUGIN_CODE ${khord_code}
        PRODUCT_NAME "${khord_product}"
        FORMATS VST3
        IS_SYNTH TRUE
        IS_MIDI_EFFECT FALSE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT TRUE
        VST3_CATEGORIES Instrument
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(Khord PRIVATE ${khord_sources})
    target_include_directories(Khord PUBLIC Source)
    target_compile_definitions(Khord PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=0
        JUCE_USE_OGGVORBIS=0 JUCE_USE_MP3AUDIOFORMAT=0
        JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(Khord PRIVATE khord_engine
        juce::juce_audio_processors
        PUBLIC juce::juce_recommended_config_flags)
    if(APPLE)
        # JUCE 8 signs before writing the VST3 manifest. Seal the final bundle.
        add_custom_command(TARGET Khord_VST3 POST_BUILD
            COMMAND /usr/bin/codesign --force --sign - "$<TARGET_BUNDLE_DIR:Khord_VST3>"
            COMMAND /usr/bin/codesign --verify --deep --strict "$<TARGET_BUNDLE_DIR:Khord_VST3>"
            VERBATIM)
    endif()
    if(BUILD_TESTING)
        add_executable(khord_processor_tests ${khord_tests})
        target_link_libraries(khord_processor_tests PRIVATE Khord juce::juce_audio_processors)
        add_test(NAME processor COMMAND khord_processor_tests)
        set_tests_properties(processor PROPERTIES TIMEOUT 30)
    endif()
endif()
