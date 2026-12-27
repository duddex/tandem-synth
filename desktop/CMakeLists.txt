# Uses the JUCE checkout in JUCE_DIR if given, otherwise downloads it.
set(JUCE_DIR "" CACHE PATH "Path to a JUCE 9 checkout")
if(JUCE_DIR)
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(TANDEM_FORMATS Standalone VST3)
if(APPLE)
    list(APPEND TANDEM_FORMATS AU)
endif()

juce_add_plugin(Tandem
    PRODUCT_NAME "Tandem"
    COMPANY_NAME "duddex"
    BUNDLE_ID com.duddex.tandemsynth
    COMPANY_WEBSITE "https://github.com/duddex"
    DESCRIPTION "Tandem - twin oscillator synthesizer"
    PLUGIN_MANUFACTURER_CODE Ddex
    PLUGIN_CODE Tnd1
    FORMATS ${TANDEM_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    # Becomes the .ico on Windows and .icns on macOS.
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/../assets/icon/tandem.png"
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(TandemAssets SOURCES
    ../assets/fonts/BarlowCondensed-SemiBold.ttf
    ../assets/fonts/BarlowCondensed-Bold.ttf
    ../assets/fonts/Michroma-Regular.ttf
    ../assets/icon/tandem.png)
set_target_properties(TandemAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(Tandem PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

# The standalone app has its own wrapper so that MIDI inputs open by themselves.
target_sources(Tandem_Standalone PRIVATE src/StandaloneApp.cpp)

target_compile_features(Tandem PUBLIC cxx_std_17)
target_compile_definitions(Tandem PUBLIC
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Tandem
    PRIVATE
        tandem_fx
        TandemAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(TANDEM_BUILD_TESTS)
    add_executable(test_processor ../tests/test_processor.cpp)
    target_include_directories(test_processor PRIVATE
        src $<TARGET_PROPERTY:Tandem,INCLUDE_DIRECTORIES>)
    target_compile_definitions(test_processor PRIVATE $<TARGET_PROPERTY:Tandem,COMPILE_DEFINITIONS>)
    target_link_libraries(test_processor PRIVATE Tandem)
    add_test(NAME processor COMMAND test_processor)
endif()
