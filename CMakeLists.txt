cmake_minimum_required(VERSION 3.22)
project(Rack44 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Rack44
    COMPANY_NAME "Keywyll"
    PLUGIN_MANUFACTURER_CODE Kywl
    PLUGIN_CODE Rk44
    PRODUCT_NAME "Rack 44"
    FORMATS VST3
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

file(GLOB RACK_ASSETS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/assets/*.png)
juce_add_binary_data(RackAssets SOURCES ${RACK_ASSETS})
set_target_properties(RackAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(Rack44 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)

target_compile_definitions(Rack44 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Rack44
    PRIVATE RackAssets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags
           juce::juce_recommended_warning_flags)
