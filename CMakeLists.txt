# Shuttered v1.7.3 · Build 58 · 2026-12-31
cmake_minimum_required(VERSION 3.22)

# C++-Laufzeit fest einbauen -> Benutzer brauchen KEIN "Visual C++ Redistributable"
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# =====================================================================
#  VERSION: nur hier von Hand aendern (Major.Minor.Patch).
#  BUILD: fortlaufende Nummer, wird bei jeder Aenderung um 1 erhoeht.
# =====================================================================
project(HousiShutter VERSION 1.7.3)
#  PHASE: Entwicklungsphase, ein Wort ohne Leerzeichen (z. B. Alpha, Beta, Release)
set(HOUSI_PHASE Beta)
#  UPDATES: GitHub-Repository, in dem die Releases liegen ("besitzer/name").
#  Leer lassen = Update-Suche zeigt "noch nicht eingerichtet".
set(HOUSI_GITHUB_REPO "housi666/Shuttered")
#  BUILD: fortlaufende Build-Nummer (von Hand bzw. mit jeder Aenderung +1)
set(HOUSI_BUILD 58)

message(STATUS "Shuttered v${PROJECT_VERSION} ${HOUSI_PHASE} (Build ${HOUSI_BUILD})")

configure_file(Source/Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h" @ONLY)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/version.txt" "${PROJECT_VERSION}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/build.txt" "${HOUSI_BUILD}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/phase.txt" "${HOUSI_PHASE}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE wird beim ersten Build automatisch von GitHub geladen
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(HousiShutter
    COMPANY_NAME              "Housi Guntern"
    BUNDLE_ID                 "com.housiguntern.shuttered"
    COMPANY_COPYRIGHT         "(c) Housi Guntern - Instagram / TikTok @housi_666"
    COMPANY_WEBSITE           "https://github.com/housi666/Shuttered"
    PLUGIN_MANUFACTURER_CODE  Hous
    PLUGIN_CODE               Hsht
    FORMATS                   VST3 Standalone
    PRODUCT_NAME              "Shuttered"
    VERSION                   ${PROJECT_VERSION}
    ICON_BIG                  "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
    VST3_CATEGORIES           Fx Dynamics
)

# JUCE erzeugt die Dateiversion (Eigenschaften > Details) sonst nur neu, wenn sich das Icon aendert
if(WIN32)
    get_target_property(HOUSI_INFO_FILE HousiShutter JUCE_INFO_FILE)
    get_target_property(HOUSI_GEN_DIR HousiShutter JUCE_GENERATED_SOURCES_DIRECTORY)
    add_custom_command(OUTPUT "${HOUSI_GEN_DIR}/HousiShutter_resources.rc" APPEND DEPENDS "${HOUSI_INFO_FILE}")
endif()

# Schrift "Inter" (SIL Open Font License) wird ins Programm eingebettet
juce_add_binary_data(HousiShutterData SOURCES
    Resources/Fonts/InterRegular.ttf
    Resources/Fonts/InterMedium.ttf
    Resources/Fonts/InterSemiBold.ttf
    Resources/ShutteredSchriftzug.svg
    Resources/HousiLogo.svg
    Rechtstexte.txt
    Rechtstexte_EN.txt
    Resources/Cursors/hand_open.svg
    Resources/Cursors/hand_closed.svg
    Resources/Cursors/hand_point.svg
    Resources/Cursors/hand_point_middle.svg
    Resources/Cursors/crosshair.svg
    Resources/Cursors/hitmarker.svg
)

target_sources(HousiShutter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/EnvelopeView.cpp
    Source/ReaperBridge.cpp
)

target_include_directories(HousiShutter PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}/generated"
    # VST3-Schnittstellen (fuer die Reaper-Anbindung)
    "${juce_SOURCE_DIR}/modules/juce_audio_processors/format_types/VST3_SDK"
)

target_compile_definitions(HousiShutter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(HousiShutter
    PRIVATE
        HousiShutterData
        juce::juce_audio_utils
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
