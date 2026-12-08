cmake_minimum_required(VERSION 3.22)

project(Fragments VERSION 0.6.0 LANGUAGES C CXX)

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

set(FRAMMENTI_FORMATS VST3)
if(APPLE)
    list(APPEND FRAMMENTI_FORMATS AU)
endif()

# In Ableton il plugin si chiama solo "Fragments": nome, codice e identificativo restano
# fissi e ogni compilazione sostituisce quella installata. La versione interna, scritta
# in project() qui sopra, cresce a ogni modifica e si vede in piccolo nell'interfaccia.
set(FRAMMENTI_LABEL "${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}")
set(FRAMMENTI_CODE  "Frgm")
string(TIMESTAMP FRAMMENTI_BUILD_DATE "%d/%m/%Y")
message(STATUS "Fragments ${FRAMMENTI_LABEL}: codice ${FRAMMENTI_CODE}")
# Per build.sh: codice e versione.
file(WRITE "${CMAKE_BINARY_DIR}/fragments_version.txt" "${FRAMMENTI_CODE} ${FRAMMENTI_LABEL}\n")

juce_add_plugin(Fragments
    COMPANY_NAME "Gianluca Mastrantonio"
    BUNDLE_ID "it.mastrantonio.plugin.frammenti"
    PLUGIN_MANUFACTURER_CODE Gmst
    PLUGIN_CODE ${FRAMMENTI_CODE}
    FORMATS ${FRAMMENTI_FORMATS}
    PLUGIN_NAME "Fragments"
    PRODUCT_NAME "Fragments"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Fragments PRIVATE
    src/Engine.cpp
    src/Presets.cpp
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(Fragments PUBLIC
    FRAMMENTI_VERSION_LABEL="${FRAMMENTI_LABEL}"
    FRAMMENTI_BUILD_DATE="${FRAMMENTI_BUILD_DATE}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=1               # identificativo del parametro = posizione (ordine dell'interfaccia in Ableton)
    JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=1)   # il pedale di sustain (CC64) arriva anche al VST3

target_link_libraries(Fragments
    PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test del motore (senza JUCE): cmake --build build --target fragments_tests
add_executable(fragments_tests EXCLUDE_FROM_ALL tests/test_engine.cpp src/Engine.cpp)
