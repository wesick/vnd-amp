cmake_minimum_required(VERSION 3.22)

set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Oldest supported macOS")
project(VND_AMPS VERSION 0.10.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    # The plugin runs on a PC without the Visual C++ runtime installed
    add_compile_options($<$<COMPILE_LANGUAGE:C,CXX>:/MP>)      # hundreds of picture files, all cores
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# Uses the local JUCE when it is there, otherwise downloads the same version
set(JUCE_DIR "/Volumes/evo/JUCE" CACHE PATH "JUCE source directory")
if(EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    message(STATUS "JUCE not found in ${JUCE_DIR}, downloading it")
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(VND_AMPS
    COMPANY_NAME "VND Audio"
    BUNDLE_ID "com.vnd.audio.amps"
    PLUGIN_MANUFACTURER_CODE Vnda
    PLUGIN_CODE VnAm
    PRODUCT_NAME "VND AMPS"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "VND AMPS needs the audio input to hear your guitar."
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(VND_AMPS)

# Pictures made by Design/renderer/render-all.sh
file(GLOB_RECURSE VND_PICTURES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.png")
juce_add_binary_data(VND_ASSETS SOURCES ${VND_PICTURES})
set_target_properties(VND_ASSETS PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(VND_AMPS PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(VND_AMPS PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(VND_AMPS PRIVATE
    VND_ASSETS
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_cryptography
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

# Sound measurements, see Tests/Tests.cpp
juce_add_console_app(VND_TESTS PRODUCT_NAME "VND_TESTS")
target_sources(VND_TESTS PRIVATE Tests/Tests.cpp)
target_include_directories(VND_TESTS PRIVATE $<TARGET_PROPERTY:VND_AMPS,INCLUDE_DIRECTORIES>)
target_compile_definitions(VND_TESTS PRIVATE
    $<FILTER:$<TARGET_PROPERTY:VND_AMPS,COMPILE_DEFINITIONS>,EXCLUDE,JUCE_STANDALONE_APPLICATION>)
target_link_libraries(VND_TESTS PRIVATE VND_AMPS)
