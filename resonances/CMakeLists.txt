cmake_minimum_required(VERSION 3.22)

project(Resonances VERSION 0.5.0 LANGUAGES C CXX)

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

set(RISONANZE_FORMATS VST3)
if(APPLE)
    list(APPEND RISONANZE_FORMATS AU)
endif()

# In Ableton il plugin si chiama solo "Resonances": nome, codice e identificativo restano
# fissi e ogni compilazione sostituisce quella installata. La versione interna, scritta
# in project() qui sopra, cresce a ogni modifica e si vede in piccolo nell'interfaccia.
set(RISONANZE_LABEL "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
set(RISONANZE_CODE  "Rzgm")
string(TIMESTAMP RISONANZE_BUILD_DATE "%d/%m/%Y")
message(STATUS "Resonances ${RISONANZE_LABEL}: codice ${RISONANZE_CODE}")
# Per build.sh: codice e versione.
file(WRITE "${CMAKE_BINARY_DIR}/resonances_version.txt" "${RISONANZE_CODE} ${RISONANZE_LABEL}\n")

juce_add_plugin(Resonances
    COMPANY_NAME "Gianluca Mastrantonio"
    BUNDLE_ID "it.mastrantonio.plugin.risonanze"
    PLUGIN_MANUFACTURER_CODE Gmst
    PLUGIN_CODE ${RISONANZE_CODE}
    FORMATS ${RISONANZE_FORMATS}
    PLUGIN_NAME "Resonances"
    PRODUCT_NAME "Resonances"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Fx Filter
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Resonances PRIVATE
    src/Engine.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/Presets.cpp)

target_compile_definitions(Resonances PUBLIC
    RISONANZE_VERSION_LABEL="${RISONANZE_LABEL}"
    RISONANZE_BUILD_DATE="${RISONANZE_BUILD_DATE}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    # Dalla 0.4 l'identificativo di ogni parametro per l'host e' la sua posizione nella lista,
    # cosi' Ableton li mostra nell'ordine dell'interfaccia. Parametri nuovi sempre in fondo.
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)

target_link_libraries(Resonances
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test del motore (senza JUCE): cmake --build build --target resonances_tests
add_executable(resonances_tests EXCLUDE_FROM_ALL tests/test_engine.cpp src/Engine.cpp)
