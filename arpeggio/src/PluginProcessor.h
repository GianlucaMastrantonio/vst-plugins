#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Presets.h"

#include <atomic>

#ifndef ARPEGGIO_VERSION_LABEL
 #define ARPEGGIO_VERSION_LABEL "0.4"
#endif

// Colonne di testo di una riga. La riga dell'ordine ha in piu' la colonna "ordine".
enum class Column { times = 0, pitches = 1, accents = 2, durations = 3, order = 4, offset = 5 };
constexpr int numColumns = 6;
inline bool rowHasColumn (int row, Column c) { return c != Column::order || row == arpeggio::maxRows; }
constexpr int orderRowIndex = arpeggio::maxRows;   // indice della riga dell'ordine nei testi

class ArpeggioProcessor : public juce::AudioProcessor
{
public:
    ArpeggioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { resetRequested = true; }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Arpeggio"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Dalla 0.4 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
    // nessun programma, cosi' l'host non puo' cambiare il preset da solo.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);       // dal menu dell'interfaccia
    int currentPresetIndex() const;     // ultimo preset scelto, -1 se nessuno
    std::atomic<int> presetCounter { 0 };   // cambia a ogni preset applicato o stato caricato

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread dei messaggi. row 0..7 per le righe, orderRowIndex per la riga dell'ordine.
    // False se il testo non e' valido: resta la riga precedente.
    bool setText (int row, Column c, const juce::String& text);
    juce::String getText (int row, Column c) const;
    arpeggio::Row getUiRow (int row) const { return row == orderRowIndex ? uiOrder.row : uiRows[(size_t) row]; }
    arpeggio::OrderLine getUiOrder() const { return uiOrder.order; }

    arpeggio::Params currentParams() const;
    const arpeggio::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }
    double currentBarQ() const { return lastBarQ.load(); }

    juce::AudioProcessorValueTreeState apvts;

    static juce::String version() { return ARPEGGIO_VERSION_LABEL; }
    static juce::String defaultText (int row, Column c);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushRow (int row);

    arpeggio::Engine engine;
    juce::SpinLock linesLock;
    std::array<arpeggio::Row, arpeggio::maxRows> uiRows {}, pendingRows {};
    arpeggio::OrderRow uiOrder, pendingOrder;
    std::atomic<int> dirtyRows { 0x1ff };
    std::atomic<int> textsCounter { 0 };
    std::atomic<double> lastBarQ { 4.0 };
    std::atomic<bool> resetRequested { false };
    double barQ = 4.0;

    std::vector<arpeggio::MidiEvent> inEvents, outEvents;
    juce::MidiBuffer outBuffer;
    std::array<bool, 128> keysDown {};
    std::array<bool, 128> pendingOffs {};   // note da spegnere al primo blocco dopo prepareToPlay

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pNumbering = nullptr;
    std::atomic<float>* pReassign = nullptr;
    std::atomic<float>* pMax = nullptr;
    std::atomic<float>* pLatch = nullptr;
    std::atomic<float>* pScaleOn = nullptr;
    std::atomic<float>* pTonic = nullptr;
    std::atomic<float>* pScaleType = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;
    std::atomic<float>* pRandomness = nullptr;
    std::atomic<float>* pSwing = nullptr;
    std::atomic<float>* pSwingGrid = nullptr;
    std::atomic<float>* pRestart = nullptr;
    std::atomic<float>* pRestartEvery = nullptr;
    std::atomic<float>* pRestartUnit = nullptr;
    std::atomic<float>* pRepetitions = nullptr;
    std::atomic<float>* pTranspSteps = nullptr;
    std::atomic<float>* pTranspDist = nullptr;
    std::atomic<float>* pVelTime = nullptr;
    std::atomic<float>* pVelTarget = nullptr;
    std::atomic<float>* pVelRestart = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpeggioProcessor)
};
