cmake_minimum_required(VERSION 3.22)
project(BvrcoSampler VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(BvrcoSampler
    COMPANY_NAME "bvrco"
    COMPANY_WEBSITE "https://bvrco.netlify.app"
    BUNDLE_ID com.bvrco.sampler
    PLUGIN_MANUFACTURER_CODE Bvrc
    PLUGIN_CODE Bsmp
    FORMATS VST3
    PRODUCT_NAME "bvrco sampler"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Tools
    COPY_PLUGIN_AFTER_BUILD FALSE)

# Brand fonts (SIL Open Font License, see Resources/fonts/OFL-*.txt)
juce_add_binary_data(BvrcoSamplerData SOURCES
    Resources/fonts/SpaceGrotesk-Bold.ttf
    Resources/fonts/SpaceGrotesk-Medium.ttf
    Resources/fonts/JetBrainsMono-Bold.ttf
    Resources/fonts/JetBrainsMono-Medium.ttf)

target_sources(BvrcoSampler PRIVATE Source/PluginProcessor.cpp)

target_compile_definitions(BvrcoSampler PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BvrcoSampler
    PRIVATE
        BvrcoSamplerData
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
