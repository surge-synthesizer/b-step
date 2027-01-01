cmake_minimum_required(VERSION 3.15)

set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_OSX_DEPLOYMENT_TARGET 10.15 CACHE STRING "Build for 10.15")
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(BUILD_SHARED_LIBS)
    message(WARNING "Overriding BUILD_SHARED_LIBS=ON: B-Step always links its libraries statically")
    set(BUILD_SHARED_LIBS OFF)
endif()

string(TIMESTAMP DAY_OF_YEAR "%j")
string(TIMESTAMP YEAR "%Y")
math(EXPR PART3 "(${YEAR}-2025)*366 + ${DAY_OF_YEAR}")

project(B-Step VERSION 3.0.0.${PART3} LANGUAGES C CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

message(STATUS "B-Step CMake Build: Version=${PROJECT_VERSION} BuildType=${CMAKE_BUILD_TYPE}")
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

if (CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang"
        AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 21)
    message(STATUS "Silencing #warning on AppleClang ${CMAKE_CXX_COMPILER_VERSION}")
    string(APPEND CMAKE_CXX_FLAGS " -Wno-#warnings")
    string(APPEND CMAKE_OBJCXX_FLAGS " -Wno-#warnings")
endif ()

# gcc can use mm0 as scratch without emms, leaving x87 broken for the next plugin
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64")
    message(STATUS "Disabling MMX on x86-64 gcc")
    add_compile_options(-mno-mmx)
endif()

option(ENABLE_ASAN "Enable Address Sanitizer" OFF)
option(ENABLE_TSAN "Enable Thread Sanitizer" OFF)
option(COPY_PLUGIN_AFTER_BUILD "Copy plugin after build is complete" OFF)
option(BSTEP_BUILD_TESTS "Build B-Step test suite" OFF)

include(libs/sst/sst-plugininfra/cmake/git-version-functions.cmake)
version_from_versionfile_or_git()
message(STATUS "DISPLAY_VERSION=${GIT_IMPLIED_DISPLAY_VERSION}; COMMIT_HASH=${GIT_COMMIT_HASH}; BRANCH=${GIT_BRANCH}")

add_subdirectory(libs)
version_from_versionfile_or_git()

if(ENABLE_ASAN AND ENABLE_TSAN)
    message(FATAL_ERROR "Cannot enable both AddressSanitizer and ThreadSanitizer at the same time")
endif()

if(ENABLE_ASAN)
    message(STATUS "Building with AddressSanitizer enabled")

    if(MSVC)
        add_compile_options(/fsanitize=address)
        message(STATUS "Note: For MSVC, you may need to set _NO_DEBUG_HEAP=1 environment variable")
    else()
        add_compile_options(-fsanitize=address -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address)
    endif()
endif()

if(ENABLE_TSAN)
    if(WIN32)
        message(WARNING "ThreadSanitizer is not supported on Windows. Disabling TSAN.")
        set(ENABLE_TSAN OFF)
    else()
        message(STATUS "Building with ThreadSanitizer enabled")
        add_compile_options(-fsanitize=thread -fno-omit-frame-pointer)
        add_link_options(-fsanitize=thread)

        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            message(STATUS "Setting optimization level for ThreadSanitizer")
            add_compile_options(-O1)
        endif()
    endif()
endif()

set(ENABLE_ASIO OFF)
set(SSTPI_ASIOSDK "${CMAKE_SOURCE_DIR}/libs/sst/sst-plugininfra/libs/asiosdk")

if(EXISTS "${CMAKE_SOURCE_DIR}/libs/sst/sst-plugininfra/libs/asiosdk")
    if(WIN32)
        message(STATUS "ASIO SDK located in sst-plugininfra. Enabling!")
        add_compile_definitions(JUCE_ASIO=1)
        set(ENABLE_ASIO ON)
    else()
        message(STATUS "ASIO is only available on Windows!")
        add_compile_definitions(JUCE_ASIO=0)
    endif()
else()
    message(STATUS "ASIO SDK not found! Disabling ASIO support.")
endif()

add_compile_definitions(JUCE_WEB_BROWSER=0)
add_compile_definitions(JUCE_USE_CURL=0)

list(APPEND BSTEP_JUCE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND BSTEP_JUCE_FORMATS AU)
endif()
if(UNIX AND NOT APPLE)
    list(APPEND BSTEP_JUCE_FORMATS LV2)
endif()

# hosts find saved sessions by the codes, ids and names here
juce_add_plugin(B-Step
    COMPANY_NAME "Surge Synth Team"
    COMPANY_COPYRIGHT "Copyright Thomas Arndt and Authors in Github, 2010-2026"
    COMPANY_WEBSITE "https://surge-synth-team.org"
    BUNDLE_ID "org.surge-synth-team.bstep"
    LV2URI "https://surge-synthesizer.github.io/lv2/b-step"
    PLUGIN_MANUFACTURER_CODE "VmbA"
    PLUGIN_CODE "bPlg"
    AU_EXPORT_PREFIX "bstepAU"
    PLUGIN_NAME "B-Step Sequencer"
    DESCRIPTION "Step Sequencer"
    FORMATS ${BSTEP_JUCE_FORMATS}
    ICON_BIG "${CMAKE_SOURCE_DIR}/resources/Images/b-step-appicon.png"
    PRODUCT_NAME "B-Step"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT TRUE
    COPY_PLUGIN_AFTER_BUILD ${COPY_PLUGIN_AFTER_BUILD}
    VST3_AUTO_MANIFEST FALSE
)

set(BSTEP_SOURCES
    ${CMAKE_SOURCE_DIR}/src/AppInstanceStore.cpp
    ${CMAKE_SOURCE_DIR}/src/AppParameterList.cpp
    ${CMAKE_SOURCE_DIR}/src/AppStyleEditor.cpp
    ${CMAKE_SOURCE_DIR}/src/AppStyles.cpp
    ${CMAKE_SOURCE_DIR}/src/Controller.cpp
    ${CMAKE_SOURCE_DIR}/src/ControllerMidiLearn.cpp
    ${CMAKE_SOURCE_DIR}/src/CoreDatastructure.cpp
    ${CMAKE_SOURCE_DIR}/src/CoreLaunchpad.cpp
    ${CMAKE_SOURCE_DIR}/src/CoreSequencer.cpp
    ${CMAKE_SOURCE_DIR}/src/DoYouKnow.cpp
    ${CMAKE_SOURCE_DIR}/src/MenuBarLeft.cpp
    ${CMAKE_SOURCE_DIR}/src/MenuBarRight.cpp
    ${CMAKE_SOURCE_DIR}/src/MIDIIO.cpp
    ${CMAKE_SOURCE_DIR}/src/MIDILearn.cpp
    ${CMAKE_SOURCE_DIR}/src/Parameter.cpp
    ${CMAKE_SOURCE_DIR}/src/Paths.cpp
    ${CMAKE_SOURCE_DIR}/src/PluginProcessor.cpp
    ${CMAKE_SOURCE_DIR}/src/SliderValuePopup.cpp
    ${CMAKE_SOURCE_DIR}/src/ticker.cpp
    ${CMAKE_SOURCE_DIR}/src/UI_Button.cpp
    ${CMAKE_SOURCE_DIR}/src/UI_Label.cpp
    ${CMAKE_SOURCE_DIR}/src/UI_Slider.cpp
    ${CMAKE_SOURCE_DIR}/src/UI_Tools.cpp
    ${CMAKE_SOURCE_DIR}/src/UiChordEditorChordOffset.cpp
    ${CMAKE_SOURCE_DIR}/src/UiChordEditorStringOffset.cpp
    ${CMAKE_SOURCE_DIR}/src/UiColumn16.cpp
    ${CMAKE_SOURCE_DIR}/src/UiColumnWrapper.cpp
    ${CMAKE_SOURCE_DIR}/src/UiDualAudioPlayer.cpp
    ${CMAKE_SOURCE_DIR}/src/UiDualDownload.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorAbout.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorChords.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorClipboard.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorFileManager.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorInputPopup.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorKeyboard.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorMidiLearn.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorRightMainwindows.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/UiEditorSetup.cpp
    ${CMAKE_SOURCE_DIR}/src/UIEditorToolbar.cpp
    ${CMAKE_SOURCE_DIR}/src/UiFileView.cpp
    ${CMAKE_SOURCE_DIR}/src/UIHtmlView.cpp
    ${CMAKE_SOURCE_DIR}/src/UiLeftsideCC.cpp
    ${CMAKE_SOURCE_DIR}/src/UiLeftsideLabel.cpp
    ${CMAKE_SOURCE_DIR}/src/UiLeftsideLabelModel.cpp
    ${CMAKE_SOURCE_DIR}/src/UiLeftsideModelLabel.cpp
    ${CMAKE_SOURCE_DIR}/src/UiLeftsideStartStopPause.cpp
    ${CMAKE_SOURCE_DIR}/src/UiLookAndFeel.cpp
    ${CMAKE_SOURCE_DIR}/src/UiMainWindow.cpp
    ${CMAKE_SOURCE_DIR}/src/UiMessageBox.cpp
    ${CMAKE_SOURCE_DIR}/src/UiNotificationAnimation.cpp
    ${CMAKE_SOURCE_DIR}/src/UiQuestionIsYourFriend.cpp
    ${CMAKE_SOURCE_DIR}/src/UiSettings.cpp
    ${CMAKE_SOURCE_DIR}/src/UiTextImExport.cpp
)

target_sources(B-Step PRIVATE ${BSTEP_SOURCES})

target_include_directories(B-Step PRIVATE
    src
    $<$<BOOL:${ENABLE_ASIO}>:${SSTPI_ASIOSDK}/common>
)

add_library(bstep-deps INTERFACE)

target_link_libraries(bstep-deps INTERFACE
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
    BinaryData

    version_information

    sst-plugininfra
)

target_link_libraries(B-Step PRIVATE bstep-deps)

target_compile_definitions(B-Step PRIVATE
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_CHECK_MEMORY_LEAKS=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_USE_LAME_AUDIO_FORMAT=1
    JUCE_USE_MP3AUDIOFORMAT=1
    FIXMEPORT=jassertfalse
    $<$<PLATFORM_ID:Linux>:JUCE_JACK=1>
)

# warnings the old code still trips, see issue 6
set(BSTEP_LEGACY_WARNINGS
    -Wno-deprecated-declarations
    -Wno-deprecated-enum-float-conversion
    -Wno-delete-non-virtual-dtor
    -Wno-reorder
    -Wno-unused-but-set-variable
    -Wno-unused-variable
)

if(MSVC)
    target_compile_options(B-Step PRIVATE /W2)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(B-Step PRIVATE
        -Wall
        -Werror
        -Wno-language-extension-token
        -Wno-macro-redefined
        -Wno-unused-function
        -Wno-unused-lambda-capture -Wno-unused-private-field
        ${BSTEP_LEGACY_WARNINGS}
    )
else()
    target_compile_options(B-Step PRIVATE
            -Wall -Werror -Wno-unused-function
            "$<$<COMPILE_LANGUAGE:CXX>:${BSTEP_LEGACY_WARNINGS}>"
            $<$<COMPILE_LANGUAGE:C,OBJC>:-Wno-maybe-uninitialized> # for juce
    )
    if(${CMAKE_CXX_COMPILER_VERSION} LESS 13)
        target_compile_options(B-Step PRIVATE
               -Wno-use-after-free # gcc12.2 just gets this wrong
               -Wno-restrict # gcc12 false positive inside std::string at -O3
        )
    endif()
    if(${CMAKE_CXX_COMPILER_VERSION} GREATER 13)
        target_compile_options(B-Step PRIVATE
                -Wno-maybe-uninitialized # gcc14 complains about juce_Var semi-correctly
        )
    endif()
endif()

# the sure in the id is a typo which saved sessions rely on
clap_juce_extensions_plugin(TARGET B-Step
    CLAP_ID "org.sure-synth-team.bstep"
    CLAP_FEATURES "note-effect" sequencer "step sequencer")

add_subdirectory(assets)

include(basic_installer)

if(BSTEP_BUILD_TESTS)
    add_subdirectory(src/tests)
endif()
