cmake_minimum_required(VERSION 3.24)
project(AuraPlayer VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# CRT estático: el .exe no necesita el redistribuible de Visual C++
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.14
    GIT_SHALLOW TRUE)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_BINDINGS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(WITH_ZLIB OFF CACHE BOOL "" FORCE)
FetchContent_Declare(taglib
    GIT_REPOSITORY https://github.com/taglib/taglib.git
    GIT_TAG v2.3.2)

# SOURCE_SUBDIR inexistente: solo se descarga y compilamos las fuentes nosotros
FetchContent_Declare(soundtouch
    GIT_REPOSITORY https://codeberg.org/soundtouch/soundtouch.git
    GIT_TAG 2.4.1
    SOURCE_SUBDIR no-usar-su-cmake)

FetchContent_MakeAvailable(JUCE taglib soundtouch)

file(GLOB SOUNDTOUCH_SOURCES "${soundtouch_SOURCE_DIR}/source/SoundTouch/*.cpp")
add_library(aura_soundtouch STATIC ${SOUNDTOUCH_SOURCES})
target_include_directories(aura_soundtouch
    PUBLIC "${soundtouch_SOURCE_DIR}/include"
    PRIVATE "${soundtouch_SOURCE_DIR}/source/SoundTouch")

juce_add_gui_app(AuraPlayer
    PRODUCT_NAME "AuraPlayer"
    COMPANY_NAME "AuraPlayer"
    VERSION ${PROJECT_VERSION})

target_sources(AuraPlayer PRIVATE
    src/Main.cpp
    src/audio/Decoder.cpp
    src/audio/AudioEngine.cpp
    src/model/TagService.cpp
    src/model/PlayerController.cpp
    src/platform/WindowEffects.cpp
    src/ui/Theme.cpp
    src/ui/Panels.cpp
    src/ui/MainComponent.cpp)

target_include_directories(AuraPlayer PRIVATE
    src
    "${taglib_SOURCE_DIR}/taglib"
    "${taglib_SOURCE_DIR}/taglib/toolkit"
    "${taglib_BINARY_DIR}"
    "${taglib_BINARY_DIR}/taglib")

target_compile_definitions(AuraPlayer PRIVATE
    TAGLIB_STATIC
    NOMINMAX
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    )

if(MSVC)
    target_compile_options(AuraPlayer PRIVATE /utf-8)
endif()

target_link_libraries(AuraPlayer
    PRIVATE
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_gui_basics
        juce::juce_gui_extra
        tag
        aura_soundtouch
        mfplat mfreadwrite mfuuid ole32 propsys
    PUBLIC
        juce::juce_recommended_config_flags)
