cmake_minimum_required(VERSION 3.22)
project(CNTNT VERSION 1.0.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJCXX)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # one installer, no Visual C++ runtime to install first
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

if(NOT DEFINED JUCE_DIR)
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
else()
    add_subdirectory(${JUCE_DIR} JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(CNTNT
    COMPANY_NAME "World Is Bond"
    COMPANY_WEBSITE "https://claude.ai/artifact/MPgpZqJX9C7DSLinkV2XfT"
    BUNDLE_ID com.worldisbond.cntnt
    PLUGIN_MANUFACTURER_CODE Lwrl
    PLUGIN_CODE Cntt
    PRODUCT_NAME "CNTNT"
    DESCRIPTION "Turns your track into content: music visuals, dancers, type and tags, exported for TikTok, Instagram and YouTube"
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "CNTNT listens to your music to drive the visuals."
    CAMERA_PERMISSION_ENABLED TRUE
    CAMERA_PERMISSION_TEXT "CNTNT films you with your camera so you can appear in your visuals."
    ICON_BIG Resources/img/icon_app.png)

juce_add_binary_data(CNTNTAssets HEADER_NAME BinaryData.h NAMESPACE BinaryData SOURCES
    Resources/fonts/Heros-Bold.ttf
    Resources/fonts/Heros-Regular.ttf
    Resources/img/logo_chrome.png
    Resources/img/knob_chrome.png)
set_target_properties(CNTNTAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

set(CNTNT_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Renderer.cpp
    Source/Exporter.cpp
    Source/ShareServer.cpp
    Source/Camera.cpp
    Source/third_party/qrcodegen.cpp)
if(WIN32)
    list(APPEND CNTNT_SOURCES Source/MediaWindows.cpp)
elseif(APPLE)
    list(APPEND CNTNT_SOURCES Source/MediaMac.mm Source/CameraMac.mm)
    set_source_files_properties(Source/MediaMac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
else()
    list(APPEND CNTNT_SOURCES Source/MediaFFmpeg.cpp)
endif()
target_sources(CNTNT PRIVATE ${CNTNT_SOURCES})
target_include_directories(CNTNT PRIVATE Source)

target_compile_definitions(CNTNT PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
    JUCE_USE_OGGVORBIS=1
    JUCE_USE_WINDOWS_MEDIA_FORMAT=1
    JUCE_STANDALONE_FILTER_WINDOW_USE_KIOSK_MODE=0)

set(CNTNT_LIBS CNTNTAssets juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_opengl juce::juce_gui_extra)
if(WIN32 OR APPLE)
    list(APPEND CNTNT_LIBS juce::juce_video)
    target_compile_definitions(CNTNT PUBLIC JUCE_USE_CAMERA=1)
endif()
target_link_libraries(CNTNT PRIVATE ${CNTNT_LIBS}
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
if(WIN32)
    target_link_libraries(CNTNT PRIVATE mfplat mfreadwrite mfuuid mf ws2_32)
elseif(APPLE)
    target_link_libraries(CNTNT PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework VideoToolbox")
endif()

# media self-test: encodes a pattern with the OS encoder, decodes it back and checks it (run in CI)
add_executable(cntnt_mediatest tests/mediatest.cpp)
target_include_directories(cntnt_mediatest PRIVATE Source)
if(WIN32)
    target_sources(cntnt_mediatest PRIVATE Source/MediaWindows.cpp)
    target_link_libraries(cntnt_mediatest PRIVATE mfplat mfreadwrite mfuuid mf)
elseif(APPLE)
    target_sources(cntnt_mediatest PRIVATE Source/MediaMac.mm)
    set_source_files_properties(Source/MediaMac.mm TARGET_DIRECTORY cntnt_mediatest PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_link_libraries(cntnt_mediatest PRIVATE "-framework AVFoundation" "-framework CoreMedia" "-framework CoreVideo" "-framework VideoToolbox")
else()
    target_sources(cntnt_mediatest PRIVATE Source/MediaFFmpeg.cpp)
endif()
target_compile_definitions(cntnt_mediatest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_STANDALONE_APPLICATION=1)
target_link_libraries(cntnt_mediatest PRIVATE juce::juce_audio_basics juce::juce_graphics juce::juce_core juce::juce_events juce::juce_recommended_config_flags)
