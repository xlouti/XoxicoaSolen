cmake_minimum_required(VERSION 3.22)

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
    if(NOT DEFINED CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Mac architectures")
    endif()
    # 10.15 so the Intel slice loads on Catalina; arm64 slice is raised to 11.0 by the linker.
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.15" CACHE STRING "Minimum macOS version" FORCE)
endif()

project(XoxicoaSolen VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(SOLEN_BUILD_TESTS "Build the offline DSP test, audio demo, and UI snapshot tools" OFF)
set(SOLEN_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout (otherwise fetched from GitHub)")

if(SOLEN_JUCE_DIR)
    add_subdirectory(${SOLEN_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(XoxicoaSolen
    COMPANY_NAME              "Xoxicoa"
    PRODUCT_NAME              "Xoxicoa Solen"
    BUNDLE_ID                 com.xoxicoa.xoxicoasolen
    PLUGIN_MANUFACTURER_CODE  Xoxi
    PLUGIN_CODE               XxSl
    FORMATS                   AU VST3 Standalone
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           Instrument Synth
    AU_MAIN_TYPE              kAudioUnitType_MusicDevice)

set(SOLEN_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_sources(XoxicoaSolen PRIVATE ${SOLEN_SOURCES})
target_include_directories(XoxicoaSolen PRIVATE Source)

set(SOLEN_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_compile_definitions(XoxicoaSolen PUBLIC ${SOLEN_DEFS})

target_link_libraries(XoxicoaSolen
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

if(APPLE)
    target_link_libraries(XoxicoaSolen PUBLIC juce::juce_recommended_lto_flags)
    foreach(solen_fmt AU VST3 Standalone)
        if(TARGET XoxicoaSolen_${solen_fmt})
            add_custom_command(TARGET XoxicoaSolen_${solen_fmt} POST_BUILD
                COMMAND /usr/bin/python3 "${CMAKE_SOURCE_DIR}/cmake/weak_os_workgroup.py"
                        "$<TARGET_FILE:XoxicoaSolen_${solen_fmt}>"
                COMMENT "Weakening os_workgroup imports for macOS 10.15 Catalina")
        endif()
    endforeach()
endif()

if(SOLEN_BUILD_TESTS)
    add_executable(SolenStage1Tests tests/Stage1Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenStage1Tests PRIVATE Source)
    target_compile_definitions(SolenStage1Tests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenStage1Tests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_executable(SolenStage2Tests tests/Stage2Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenStage2Tests PRIVATE Source)
    target_compile_definitions(SolenStage2Tests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenStage2Tests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_executable(SolenStage3Tests tests/Stage3Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenStage3Tests PRIVATE Source)
    target_compile_definitions(SolenStage3Tests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenStage3Tests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_executable(SolenStage4Tests tests/Stage4Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenStage4Tests PRIVATE Source)
    target_compile_definitions(SolenStage4Tests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenStage4Tests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)


    add_executable(SolenStage5Tests tests/Stage5Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenStage5Tests PRIVATE Source)
    target_compile_definitions(SolenStage5Tests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenStage5Tests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_executable(SolenHotfixTests tests/Hotfix101Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenHotfixTests PRIVATE Source)
    target_compile_definitions(SolenHotfixTests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenHotfixTests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_executable(SolenStage6Tests tests/Stage6Tests.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenStage6Tests PRIVATE Source)
    target_compile_definitions(SolenStage6Tests PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenStage6Tests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

    add_executable(SolenUISnapshot tests/UISnapshot.cpp ${SOLEN_SOURCES})
    target_include_directories(SolenUISnapshot PRIVATE Source)
    target_compile_definitions(SolenUISnapshot PRIVATE
        ${SOLEN_DEFS}
        JucePlugin_Name="Xoxicoa Solen")
    target_link_libraries(SolenUISnapshot PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()
