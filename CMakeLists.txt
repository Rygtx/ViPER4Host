cmake_minimum_required(VERSION 3.22)
project(ViPER4Host VERSION 1.4.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    # Keep the three Windows products self-contained.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    add_compile_options(/utf-8 /bigobj)
endif()

foreach(dep JUCE FST ViPERDSP)
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extern/${dep}/CMakeLists.txt")
        message(FATAL_ERROR "Missing ${dep}. Run git submodule update --init --recursive.")
    endif()
endforeach()
add_subdirectory(extern/JUCE EXCLUDE_FROM_ALL)
add_subdirectory(extern/ViPERDSP EXCLUDE_FROM_ALL)
option(VIPER4HOST_TESTS "Build processor tests and a JUCE host for the actual plug-ins" OFF)
if(VIPER4HOST_TESTS)
    # Compile the same stimuli against the original and optimized loops.
    add_library(ViPER4HostReference OBJECT Tests/FilterTests.cpp)
    target_link_libraries(ViPER4HostReference PRIVATE ViPERDSP)
    target_compile_definitions(ViPER4HostReference PRIVATE VIPER4HOST_REFERENCE)
endif()
include(Source/DspAdapters.cmake)
# Upstream sets GCC-only -O3 -flto even for MSVC. Let CMake select the optimisation flags.
set_property(TARGET ViPERDSP PROPERTY COMPILE_OPTIONS "")
target_compile_features(ViPERDSP PRIVATE cxx_std_20)
target_compile_definitions(ViPERDSP PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
if(MSVC)
    # Allow small per-sample filter methods to inline across DSP translation units.
    set_property(TARGET ViPERDSP PROPERTY INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
    target_compile_options(ViPERDSP PRIVATE /utf-8 /bigobj
        "$<$<COMPILE_LANGUAGE:CXX>:/FI${CMAKE_CURRENT_SOURCE_DIR}/Source/DspPlatform.h>")
endif()

# FST provides the VST 2.x ABI. Stage its headers in JUCE's expected layout.
set(fst_root "${CMAKE_CURRENT_BINARY_DIR}/fst-sdk")
foreach(header aeffect.h aeffectx.h)
    configure_file(extern/FST/fst/${header} "${fst_root}/pluginterfaces/vst2.x/${header}" COPYONLY)
endforeach()
# JUCE's host value-initialises MidiKeyName. MSVC requires a sized array here.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS extern/FST/fst/fst.h)
file(READ extern/FST/fst/fst.h fst_header)
string(REPLACE "char keyName[];" "char keyName[kVstMaxNameLen];" fst_header "${fst_header}")
# JUCE's VstSpeakerConfigurationHolder accounts for eight inline speakers in
# sizeof(VstSpeakerArrangement). FST's flexible array would under-allocate.
string(REPLACE "t_fstSpeakerProperties speakers[];" "t_fstSpeakerProperties speakers[8];" fst_header "${fst_header}")
file(GENERATE OUTPUT "${fst_root}/pluginterfaces/vst2.x/fst.h" CONTENT "${fst_header}")
juce_set_vst2_sdk_path("${fst_root}")

# Source order defines the editorLanguage indices saved in projects. Append new languages.
juce_add_binary_data(ViPER4HostLanguages
    NAMESPACE ViPER4HostLanguages
    HEADER_NAME ViPER4HostLanguages.h
    SOURCES
        Assets/Languages/zh-CN.json
        Assets/Languages/en.json
        Assets/Languages/ja.json)

juce_add_plugin(ViPER4Host
    COMPANY_NAME "ViPER4Host"
    BUNDLE_ID "com.viper4host.viper4host"
    PLUGIN_MANUFACTURER_CODE VpHs
    PLUGIN_CODE SkRa
    ICON_BIG Assets/ViPER4Host.svg
    ICON_SMALL Assets/ViPER4Host.svg
    FORMATS Standalone VST VST3
    PRODUCT_NAME "ViPER4Host"
    DESCRIPTION "Stereo effects powered by ViPERDSP"
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(ViPER4Host PRIVATE
    Source/Processor.cpp Source/Parameters.cpp Source/Editor.cpp Source/Correction.cpp Source/Language.cpp)
target_compile_definitions(ViPER4Host PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ViPER4Host PRIVATE
    ViPERDSP ViPER4HostLanguages juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

if(WIN32)
    # Use JUCE's normal standalone window with a separate settings directory.
    target_sources(ViPER4Host_Standalone PRIVATE Source/Standalone.cpp)
    target_compile_definitions(ViPER4Host_Standalone PRIVATE JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1)
    # JUCE 9.0.4 only tracks the icon here. Refresh VERSIONINFO after a version change too.
    get_target_property(juce_code_dir ViPER4Host JUCE_GENERATED_SOURCES_DIRECTORY)
    get_target_property(juce_info ViPER4Host JUCE_INFO_FILE)
    add_custom_command(OUTPUT "${juce_code_dir}/ViPER4Host_resources.rc" APPEND DEPENDS "${juce_info}")
    install(FILES "$<TARGET_FILE:ViPER4Host_Standalone>" DESTINATION Standalone)
    install(FILES "$<TARGET_FILE:ViPER4Host_VST>" DESTINATION VST2)
    install(DIRECTORY "$<GENEX_EVAL:$<TARGET_PROPERTY:ViPER4Host_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
            DESTINATION VST3)
    install(FILES README.md Defaults.md DESTINATION .)
    install(FILES Assets/Preview.png Assets/Presets.png Assets/Equalizer.png Assets/Compressor.png
            Assets/Limiter.png DESTINATION Assets)
    install(FILES extern/ViPERDSP/README.md DESTINATION Notices RENAME ViPERDSP.md)
    install(FILES extern/JUCE/LICENSE.md DESTINATION Notices RENAME JUCE.md)
    install(FILES extern/FST/LICENSE DESTINATION Notices RENAME FST.txt)
    install(FILES extern/FST/README.md DESTINATION Notices RENAME FST.md)
endif()

if(VIPER4HOST_TESTS)
    enable_testing()
    add_executable(ViPER4HostFilterTests Tests/FilterTests.cpp)
    target_link_libraries(ViPER4HostFilterTests PRIVATE ViPER4HostReference ViPERDSP)
    add_test(NAME Filters COMMAND ViPER4HostFilterTests)

    add_executable(ViPER4HostTests Tests/ProcessorTests.cpp)
    target_link_libraries(ViPER4HostTests PRIVATE ViPER4Host)
    target_include_directories(ViPER4HostTests PRIVATE Source $<TARGET_PROPERTY:ViPER4Host,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ViPER4HostTests PRIVATE $<TARGET_PROPERTY:ViPER4Host,COMPILE_DEFINITIONS>)
    add_test(NAME Processor COMMAND ViPER4HostTests)

    juce_add_console_app(ViPER4HostTestHost PRODUCT_NAME "ViPER4HostTestHost")
    target_sources(ViPER4HostTestHost PRIVATE Tests/Host.cpp)
    target_compile_definitions(ViPER4HostTestHost PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST=1 JUCE_PLUGINHOST_VST3=1 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(ViPER4HostTestHost PRIVATE juce::juce_audio_processors juce_vst2_sdk juce::juce_recommended_config_flags)
    foreach(format VST VST3)
        add_test(NAME Load${format} COMMAND ViPER4HostTestHost ${format} "$<GENEX_EVAL:$<TARGET_PROPERTY:ViPER4Host_${format},JUCE_PLUGIN_ARTEFACT_FILE>>")
    endforeach()
    set_tests_properties(Filters Processor LoadVST LoadVST3 PROPERTIES TIMEOUT 45)
endif()
