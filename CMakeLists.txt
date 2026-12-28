cmake_minimum_required(VERSION 3.22)
project(ViPER4Host VERSION 1.0.0 LANGUAGES C CXX)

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
# Upstream sets GCC-only -O3 -flto even for MSVC. Let CMake select the optimisation flags.
set_property(TARGET ViPERDSP PROPERTY COMPILE_OPTIONS "")
target_compile_features(ViPERDSP PRIVATE cxx_std_20)
target_compile_definitions(ViPERDSP PRIVATE _USE_MATH_DEFINES _CRT_SECURE_NO_WARNINGS)
if(MSVC)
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
juce_add_binary_data(SakuraArt SOURCES Assets/Sakura.svg)

juce_add_plugin(ViPER4Host
    COMPANY_NAME "ViPER4Host"
    BUNDLE_ID "com.viper4host.sakura"
    PLUGIN_MANUFACTURER_CODE VpHs
    PLUGIN_CODE SkRa
    ICON_BIG Assets/Sakura.svg
    ICON_SMALL Assets/Flower.svg
    FORMATS Standalone VST VST3
    PRODUCT_NAME "ViPER4Host Sakura"
    DESCRIPTION "Sakura stereo effects powered by ViPERDSP"
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(ViPER4Host PRIVATE
    Source/Processor.cpp Source/Parameters.cpp Source/Editor.cpp)
target_compile_definitions(ViPER4Host PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(ViPER4Host PRIVATE
    ViPERDSP SakuraArt juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

if(WIN32)
    install(FILES "$<TARGET_FILE:ViPER4Host_Standalone>" DESTINATION Standalone)
    install(FILES "$<TARGET_FILE:ViPER4Host_VST>" DESTINATION VST2)
    install(DIRECTORY "$<GENEX_EVAL:$<TARGET_PROPERTY:ViPER4Host_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
            DESTINATION VST3)
    install(FILES README.md DESTINATION .)
    install(FILES Assets/Preview.png DESTINATION Assets)
    install(FILES extern/ViPERDSP/README.md DESTINATION Notices RENAME ViPERDSP.md)
    install(FILES extern/JUCE/LICENSE.md DESTINATION Notices RENAME JUCE.md)
    install(FILES extern/FST/LICENSE DESTINATION Notices RENAME FST.txt)
    install(FILES extern/FST/README.md DESTINATION Notices RENAME FST.md)
endif()

option(SAKURA_TESTS "Build processor tests and a JUCE host for the actual plug-ins" OFF)
if(SAKURA_TESTS)
    enable_testing()
    add_executable(SakuraTests Tests/ProcessorTests.cpp)
    target_link_libraries(SakuraTests PRIVATE ViPER4Host)
    target_include_directories(SakuraTests PRIVATE Source $<TARGET_PROPERTY:ViPER4Host,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SakuraTests PRIVATE $<TARGET_PROPERTY:ViPER4Host,COMPILE_DEFINITIONS>)
    add_test(NAME Processor COMMAND SakuraTests)

    juce_add_console_app(SakuraHost PRODUCT_NAME "SakuraHost")
    target_sources(SakuraHost PRIVATE Tests/Host.cpp)
    target_compile_definitions(SakuraHost PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JUCE_PLUGINHOST_VST=1 JUCE_PLUGINHOST_VST3=1 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(SakuraHost PRIVATE juce::juce_audio_processors juce_vst2_sdk juce::juce_recommended_config_flags)
    foreach(format VST VST3)
        add_test(NAME Load${format} COMMAND SakuraHost ${format} "$<GENEX_EVAL:$<TARGET_PROPERTY:ViPER4Host_${format},JUCE_PLUGIN_ARTEFACT_FILE>>")
    endforeach()
    set_tests_properties(Processor LoadVST LoadVST3 PROPERTIES TIMEOUT 45)
endif()
