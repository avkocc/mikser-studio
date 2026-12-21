cmake_minimum_required(VERSION 3.22)

project(MikserStudio VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "" FORCE)
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "" FORCE)
    endif()
endif()

# ------------------------------------------------------------------------------
# Tracktion Engine + JUCE. Für lokale Builds kann man
# -DFETCHCONTENT_SOURCE_DIR_TRACKTION=... bzw. -DFETCHCONTENT_SOURCE_DIR_JUCE=... setzen.
include(FetchContent)
# Submodule werden NICHT über Tracktion geholt (die zeigen auf SSH-URLs),
# sondern JUCE separat per HTTPS – funktioniert lokal und auf GitHub Actions.
FetchContent_Declare(tracktion
    GIT_REPOSITORY https://github.com/Tracktion/tracktion_engine.git
    GIT_TAG        f222a3b23ccf4d3ffd4abe1c5eea9ae5e75b76d2
    GIT_SUBMODULES ""
    GIT_SHALLOW    FALSE)
FetchContent_Declare(juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        f01dd340875e9858201327f703ea0ecea26a1623
    GIT_SHALLOW    FALSE)

FetchContent_GetProperties(tracktion)
if (NOT tracktion_POPULATED)
    FetchContent_Populate(tracktion)
endif()
FetchContent_GetProperties(juce)
if (NOT juce_POPULATED)
    FetchContent_Populate(juce)
endif()

add_subdirectory(${juce_SOURCE_DIR} ${CMAKE_BINARY_DIR}/juce)
add_subdirectory(${tracktion_SOURCE_DIR}/modules ${CMAKE_BINARY_DIR}/tracktion)

# ------------------------------------------------------------------------------
juce_add_gui_app(MikserStudio
    PRODUCT_NAME "Mikser Studio"
    COMPANY_NAME "Avko"
    BUNDLE_ID "app.mikser.studio"
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Mikser Studio braucht das Mikrofon, um Vocals aufzunehmen."
    HARDENED_RUNTIME_ENABLED FALSE
    PLUGINHOST_AU TRUE
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE
    DOCUMENT_EXTENSIONS mstudio)

juce_generate_juce_header(MikserStudio)

juce_add_binary_data(MikserStudioData SOURCES
    Resources/Fonts/Inter-Regular.otf
    Resources/Fonts/Inter-SemiBold.otf
    Resources/Fonts/Inter-Bold.otf
    Resources/Fonts/JetBrainsMono-SemiBold.ttf)

target_sources(MikserStudio PRIVATE
    Source/Main.cpp
    Source/StudioComponent.cpp
    Source/Arrange.cpp
    Source/Mixer.cpp)

target_include_directories(MikserStudio PRIVATE Source)

target_compile_definitions(MikserStudio PRIVATE
    JUCE_PLUGINHOST_AU=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_LADSPA=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_CURL=0
    JUCE_WEB_BROWSER=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MikserStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MikserStudio,JUCE_VERSION>"
    TRACKTION_ENABLE_TIMESTRETCH_SOUNDTOUCH=1)

target_link_libraries(MikserStudio PRIVATE
    tracktion::tracktion_core
    tracktion::tracktion_engine
    tracktion::tracktion_graph
    juce::juce_audio_devices
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    MikserStudioData)

if (APPLE)
    target_compile_options(MikserStudio PRIVATE "-fno-aligned-allocation")
endif()

if (CMAKE_CXX_COMPILER_ID MATCHES "GNU")
    target_compile_options(MikserStudio PRIVATE -Wno-unknown-pragmas)
endif()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
    target_link_libraries(MikserStudio PRIVATE "-latomic")
endif()
