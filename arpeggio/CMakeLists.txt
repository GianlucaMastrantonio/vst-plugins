cmake_minimum_required(VERSION 3.22)

project(Arpeggio VERSION 0.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Su Mac: plugin universale (Apple Silicon e Intel), compatibile da macOS 11.
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
    # Dall'8/12/2026 plugin universali: un solo file per Mac Apple Silicon e Intel.
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

# JUCE: se JUCE_DIR punta a una copia locale si usa quella, altrimenti si scarica
# la versione fissata qui sotto.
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

set(ARPEGGIO_FORMATS VST3)
if(APPLE)
    list(APPEND ARPEGGIO_FORMATS AU)
endif()

# In Ableton il plugin si chiama solo "Arpeggio": nome, codice e identificativo restano
# fissi e ogni compilazione sostituisce quella installata. La versione interna, scritta
# in project() qui sopra, cresce a ogni modifica e si vede in piccolo nell'interfaccia.
set(ARPEGGIO_LABEL "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
set(ARPEGGIO_CODE  "Argm")
string(TIMESTAMP ARPEGGIO_BUILD_DATE "%d/%m/%Y")
message(STATUS "Arpeggio ${ARPEGGIO_LABEL}: codice ${ARPEGGIO_CODE}")
# Per build.sh: codice e versione.
file(WRITE "${CMAKE_BINARY_DIR}/arpeggio_version.txt" "${ARPEGGIO_CODE} ${ARPEGGIO_LABEL}\n")

juce_add_plugin(Arpeggio
    COMPANY_NAME "Gianluca Mastrantonio"
    BUNDLE_ID "it.mastrantonio.plugin.arpeggio"
    PLUGIN_MANUFACTURER_CODE Gmst
    PLUGIN_CODE ${ARPEGGIO_CODE}
    FORMATS ${ARPEGGIO_FORMATS}
    PLUGIN_NAME "Arpeggio"
    PRODUCT_NAME "Arpeggio"
    # Strumento con ingresso e uscita MIDI e uscita audio muta: in Ableton si mette su una
    # traccia MIDI e un'altra traccia prende le note con "MIDI da: <traccia> > Arpeggio".
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Generator
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Arpeggio PRIVATE
    src/Engine.cpp
    src/Presets.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(Arpeggio PUBLIC
    ARPEGGIO_VERSION_LABEL="${ARPEGGIO_LABEL}"
    ARPEGGIO_BUILD_DATE="${ARPEGGIO_BUILD_DATE}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    # Dalla 0.4: l'identificativo di ogni parametro per l'host e' la sua posizione nella
    # lista, cosi' Ableton mostra i parametri nell'ordine dell'interfaccia. Un parametro
    # nuovo va sempre in fondo alla lista e nessun parametro si toglie.
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1)

target_link_libraries(Arpeggio
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test del motore (senza JUCE): cmake --build build --target arpeggio_tests
add_executable(arpeggio_tests EXCLUDE_FROM_ALL tests/test_engine.cpp src/Engine.cpp)
