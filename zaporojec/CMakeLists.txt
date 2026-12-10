cmake_minimum_required(VERSION 3.22)

# Статическая среда выполнения: плагину не нужен установленный VC++ Redistributable
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(ZAPOROJEC VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ZAPOROJEC
    COMPANY_NAME "YBX"
    PLUGIN_MANUFACTURER_CODE Ybxx
    PLUGIN_CODE Zprj
    FORMATS VST3 Standalone
    PRODUCT_NAME "ZAPOROJEC"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(ZaporojecAssets SOURCES
    Assets/bg.png
    Assets/car.png
    Assets/logo.png)

target_sources(ZAPOROJEC PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(ZAPOROJEC PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ZAPOROJEC
    PRIVATE
        ZaporojecAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
