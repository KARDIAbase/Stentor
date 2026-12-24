cmake_minimum_required(VERSION 3.22)

# 版
project(Stentor VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Microsoft の追加部品（Visual C++ ランタイム）がない PC でも動くように、中に含める
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE の場所。別の所にあるときは -DSTENTOR_JUCE_DIR=<フォルダ> で渡す
set(STENTOR_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../_SDK/JUCE" CACHE PATH "JUCE 9.0.7 folder")
if(NOT EXISTS "${STENTOR_JUCE_DIR}/CMakeLists.txt")
    message(FATAL_ERROR "JUCE not found. Pass -DSTENTOR_JUCE_DIR=<path to JUCE 9.0.7>.")
endif()
add_subdirectory("${STENTOR_JUCE_DIR}" ${CMAKE_BINARY_DIR}/JUCE)

juce_add_plugin(Stentor
    COMPANY_NAME "KARDIAbase"
    COMPANY_COPYRIGHT "Copyright (C) 2026 KARDIAbase"
    BUNDLE_ID com.kardiabase.stentor
    PLUGIN_MANUFACTURER_CODE Krda
    PLUGIN_CODE Sten
    FORMATS VST3
    PRODUCT_NAME "Stentor"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Stentor
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)

target_compile_definitions(Stentor
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

# 日本語の文字列を UTF-8 として読む
target_compile_options(Stentor PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)

# できあがった VST3 をホストのように読み込んで確かめるテスト
juce_add_console_app(StentorHostTest PRODUCT_NAME "StentorHostTest")
target_sources(StentorHostTest PRIVATE tests/HostTest.cpp)
target_compile_definitions(StentorHostTest PRIVATE
    JUCE_PLUGINHOST_VST3=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_compile_options(StentorHostTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(StentorHostTest
    PRIVATE
        juce::juce_audio_processors
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

target_link_libraries(Stentor
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# 画面を画像（PNG）に書き出す道具。DAW を開かずに見た目を確かめる
juce_add_console_app(StentorUiShot PRODUCT_NAME "StentorUiShot")
target_sources(StentorUiShot PRIVATE
    tests/UiShot.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_compile_definitions(StentorUiShot PRIVATE
    JucePlugin_Name="Stentor"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_compile_options(StentorUiShot PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(StentorUiShot
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# 実際の素材を通して割れ方を測る道具
juce_add_console_app(StentorRender PRODUCT_NAME "StentorRender")
target_sources(StentorRender PRIVATE
    tests/Render.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_compile_definitions(StentorRender PRIVATE
    JucePlugin_Name="Stentor"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_compile_options(StentorRender PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(StentorRender
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# 音を通しながら画面を1コマずつ書き出す道具。紹介用の動画と音を作る
juce_add_console_app(StentorMovie PRODUCT_NAME "StentorMovie")
target_sources(StentorMovie PRIVATE
    tests/Movie.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_compile_definitions(StentorMovie PRIVATE
    JucePlugin_Name="Stentor"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_compile_options(StentorMovie PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(StentorMovie
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
