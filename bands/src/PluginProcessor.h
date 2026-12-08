#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Presets.h"

#include <atomic>

#ifndef BANDE_VERSION_LABEL
 #define BANDE_VERSION_LABEL "0.3"
#endif

enum class Cell { times = 0, attack = 1, release = 2, volume = 3 };

class BandeProcessor : public juce::AudioProcessor
{
public:
    BandeProcessor();
    ~BandeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Bands"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    // Dalla 0.3 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
    // nessun programma, cosi' l'host non puo' cambiare il preset da solo.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }   // non vuoto (validatore VST3)
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);       // dal menu dell'interfaccia
    int currentPresetIndex() const;     // ultimo preset scelto, -1 se nessuno
    std::atomic<int> presetCounter { 0 };   // cambia a ogni preset applicato o stato caricato

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread dei messaggi. False se il testo non e' valido (resta il valore precedente).
    bool setCellText (int row, Cell c, const juce::String& text);
    juce::String getCellText (int row, Cell c) const;
    bool setCentersText (const juce::String& text);
    juce::String getCentersText() const;
    static juce::String defaultCellText (int row, Cell c);
    static juce::String defaultCentersText();

    bande::Rows getUiRows() const { return uiRows; }
    std::vector<double> getUiCenters() const { return uiCenters; }
    bande::Params currentParams() const;
    const bande::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }
    double sampleRateForView() const { return currentSr; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String key (int row, Cell c);
    bool parseCell (int row, Cell c, const juce::String& text, bande::BandRow& r) const;
    void pushRows();
    void loadTextsFromState();

    bande::Engine engine;
    juce::SpinLock linesLock;
    bande::Rows pendingRows, uiRows;
    std::vector<double> pendingCenters, uiCenters;
    std::atomic<bool> linesDirty { true };
    std::atomic<int> textsCounter { 0 };
    double barQ = 4.0;
    double currentSr = 48000.0;

    std::atomic<float>* pBands = nullptr;
    std::atomic<float>* pDist = nullptr;
    std::atomic<float>* pFmin = nullptr;
    std::atomic<float>* pFmax = nullptr;
    std::atomic<float>* pDepth = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandeProcessor)
};
