cmake_minimum_required(VERSION 3.22)

project(Sines VERSION 0.5.0 LANGUAGES C CXX)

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

set(SENI_FORMATS VST3)
if(APPLE)
    list(APPEND SENI_FORMATS AU)
endif()

# In Ableton il plugin si chiama solo "Sines": nome, codice e identificativo restano
# fissi e ogni compilazione sostituisce quella installata. La versione interna, scritta
# in project() qui sopra, cresce a ogni modifica e si vede in piccolo nell'interfaccia.
set(SENI_LABEL "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
set(SENI_CODE  "Sngm")
string(TIMESTAMP SENI_BUILD_DATE "%d/%m/%Y")
message(STATUS "Sines ${SENI_LABEL}: codice ${SENI_CODE}")
# Per build.sh: codice e versione.
file(WRITE "${CMAKE_BINARY_DIR}/sines_version.txt" "${SENI_CODE} ${SENI_LABEL}\n")

juce_add_plugin(Sines
    COMPANY_NAME "Gianluca Mastrantonio"
    BUNDLE_ID "it.mastrantonio.plugin.seni"
    PLUGIN_MANUFACTURER_CODE Gmst
    PLUGIN_CODE ${SENI_CODE}
    FORMATS ${SENI_FORMATS}
    PLUGIN_NAME "Sines"
    PRODUCT_NAME "Sines"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Sines PRIVATE
    src/Engine.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(Sines PUBLIC
    SENI_VERSION_LABEL="${SENI_LABEL}"
    SENI_BUILD_DATE="${SENI_BUILD_DATE}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    # Dalla 0.3 l'identificativo di ogni parametro per l'host e' la sua posizione nella lista,
    # cosi' Ableton li mostra nell'ordine dell'interfaccia. Parametri nuovi sempre in fondo.
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0)

target_link_libraries(Sines
    PRIVATE
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test del motore (senza JUCE): cmake --build build --target sines_tests
add_executable(sines_tests EXCLUDE_FROM_ALL tests/test_engine.cpp src/Engine.cpp)
