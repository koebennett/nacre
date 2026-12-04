# Nacre Tune: real-time pitch correction (VST3 effect). Built from the top-level CMakeLists, which provides JUCE
# and the NacreFonts binary data.

option(NACRE_TUNE_COPY_AFTER_BUILD "Copy the Nacre Tune VST3 into the system plug-in folder after building" OFF)

juce_add_plugin(NacreTune
    COMPANY_NAME "Nacre Audio"
    BUNDLE_ID com.nacreaudio.nacretune
    PLUGIN_MANUFACTURER_CODE Ncra
    PLUGIN_CODE Ntun
    FORMATS ${NACRE_FORMATS}
    PRODUCT_NAME "Nacre Tune"
    DESCRIPTION "Real-time vocal pitch correction"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Pitch Shift
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD ${NACRE_TUNE_COPY_AFTER_BUILD})

juce_generate_juce_header(NacreTune)

target_sources(NacreTune PRIVATE
    engine/PitchDetector.cpp
    engine/TuneEngine.cpp
    plugin/TuneProcessor.cpp
    plugin/TuneEditor.cpp)

target_include_directories(NacreTune PRIVATE engine plugin)

target_compile_definitions(NacreTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

if(UNIX AND NOT APPLE)
    target_compile_definitions(NacreTune PUBLIC JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XRENDER=0
        JUCE_USE_XCURSOR=0 JUCE_ALSA=0 JUCE_JACK=0)
endif()

if(MSVC)
    target_compile_options(NacreTune PRIVATE /O2 /W3 /utf-8 /MP)
else()
    target_compile_options(NacreTune PRIVATE -O3 -Wall -Wno-unused-parameter)
endif()

target_link_libraries(NacreTune
    PRIVATE
        NacreFonts
        juce::juce_audio_utils
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Engine tests (no JUCE needed)
add_executable(nacre_tune_test tools/tune_test.cpp engine/PitchDetector.cpp engine/TuneEngine.cpp)
target_include_directories(nacre_tune_test PRIVATE engine)
add_test(NAME tune_engine_tests COMMAND nacre_tune_test)

# Processor tests (JUCE): dry path, bypass timing, presets, state
add_executable(nacre_tune_processor_test tools/processor_test.cpp)
target_include_directories(nacre_tune_processor_test PRIVATE $<TARGET_PROPERTY:NacreTune,INCLUDE_DIRECTORIES>)
target_compile_definitions(nacre_tune_processor_test PRIVATE $<TARGET_PROPERTY:NacreTune,COMPILE_DEFINITIONS>)
target_link_libraries(nacre_tune_processor_test PRIVATE NacreTune)
add_test(NAME tune_processor_tests COMMAND nacre_tune_processor_test)
