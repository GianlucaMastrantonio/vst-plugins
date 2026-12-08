cmake_minimum_required(VERSION 3.22)

# Versione interna dei due plugin. In Ableton si chiamano solo "Impulses" e "Response":
# nomi, codici e identificativi restano fissi e ogni compilazione sostituisce quella
# installata. La versione cresce a ogni modifica e si vede in piccolo nell'interfaccia.
set(IMPULSI_VERSION_MAJOR 0)
set(IMPULSI_VERSION_MINOR 6)

set(IMPULSI_VERSION "${IMPULSI_VERSION_MAJOR}.${IMPULSI_VERSION_MINOR}")
string(TIMESTAMP IMPULSI_BUILD_DATE "%d/%m/%Y")

project(Impulses VERSION ${IMPULSI_VERSION}.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
    # Dall'8/12/2026 plugin universali: un solo file per Mac Apple Silicon e Intel.
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

set(JUCE_DIR "" CACHE PATH "Cartella di JUCE gia' scaricata (opzionale)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(juce)
endif()

set(PLUGIN_FORMATS VST3)
if(APPLE)
    list(APPEND PLUGIN_FORMATS AU)
endif()

set(COMMON_SOURCES
    src/sounds/SoundEngine.cpp
    src/sounds/Output.cpp
    src/common/SoundParams.cpp
    src/common/Presets.cpp
    src/common/SoundTable.cpp)

function(configure_plugin target)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
        # Dalla 0.5 l'identificativo di ogni parametro per l'host e' la sua posizione nella lista
        # (0, 1, 2, ...), cosi' Ableton li mostra nell'ordine dell'interfaccia. Un parametro nuovo va
        # sempre in fondo alla lista e nessun parametro si toglie (regola 8).
        JUCE_FORCE_USE_LEGACY_PARAM_IDS=1)
    target_link_libraries(${target}
        PRIVATE
            juce::juce_audio_processors
            juce::juce_gui_basics
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

# ---------------------------------------------------------------- Impulses (strumento)
juce_add_plugin(Impulses
    COMPANY_NAME "Gianluca Mastrantonio"
    BUNDLE_ID "it.mastrantonio.plugin.impulsi"
    PLUGIN_MANUFACTURER_CODE Gmst
    PLUGIN_CODE Imgm
    FORMATS ${PLUGIN_FORMATS}
    PLUGIN_NAME "Impulses"
    PRODUCT_NAME "Impulses"
    DESCRIPTION "Impulses"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD TRUE)
target_sources(Impulses PRIVATE ${COMMON_SOURCES}
    src/impulsi/ImpulsiProcessor.cpp
    src/impulsi/ImpulsiEditor.cpp)
target_compile_definitions(Impulses PRIVATE IMPULSI_DISPLAY_NAME="Impulses"
    IMPULSI_VERSION_LABEL="${IMPULSI_VERSION}" IMPULSI_BUILD_DATE="${IMPULSI_BUILD_DATE}")
configure_plugin(Impulses)

# ---------------------------------------------------------------- Response (effetto)
juce_add_plugin(Response
    COMPANY_NAME "Gianluca Mastrantonio"
    BUNDLE_ID "it.mastrantonio.plugin.risposta"
    PLUGIN_MANUFACTURER_CODE Gmst
    PLUGIN_CODE Rsgm
    FORMATS ${PLUGIN_FORMATS}
    PLUGIN_NAME "Response"
    PRODUCT_NAME "Response"
    DESCRIPTION "Response"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)
target_sources(Response PRIVATE ${COMMON_SOURCES}
    src/risposta/Detector.cpp
    src/risposta/RispostaProcessor.cpp
    src/risposta/RispostaEditor.cpp)
target_compile_definitions(Response PRIVATE RISPOSTA_DISPLAY_NAME="Response"
    IMPULSI_VERSION_LABEL="${IMPULSI_VERSION}" IMPULSI_BUILD_DATE="${IMPULSI_BUILD_DATE}")
configure_plugin(Response)

# Codici per build.sh (auval) e per le verifiche.
file(WRITE ${CMAKE_BINARY_DIR}/plugin_codes.txt
    "VERSION=${IMPULSI_VERSION}\nIMPULSI_CODE=Imgm\nRISPOSTA_CODE=Rsgm\nMANUFACTURER=Gmst\n")

# Test (senza JUCE): cmake --build build --target impulsi_tests
add_executable(test_sounds EXCLUDE_FROM_ALL tests/test_sounds.cpp src/sounds/SoundEngine.cpp)
add_executable(test_risposta EXCLUDE_FROM_ALL tests/test_risposta.cpp src/risposta/Detector.cpp)
add_executable(test_uscita EXCLUDE_FROM_ALL tests/test_uscita.cpp src/sounds/SoundEngine.cpp src/sounds/Output.cpp)
add_custom_target(impulsi_tests DEPENDS test_sounds test_risposta test_uscita)
