#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Presets.h"

#include <atomic>

#ifndef TERRENO_VERSION_LABEL
 #define TERRENO_VERSION_LABEL "0.1"
#endif

class TerrenoProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    TerrenoProcessor();
    ~TerrenoProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Terrain"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // I preset stanno solo nel menu dell'interfaccia: all'host non si espone nessun
    // programma, cosi' l'host non puo' cambiare il preset da solo.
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

    // Thread dei messaggi. False se il testo non e' valido (resta la riga precedente).
    bool setTimesText (const juce::String& text);
    bool setTerrainsText (const juce::String& text);
    juce::String getTimesText() const;
    juce::String getTerrainsText() const;
    terreno::TimeLine getUiTimes() const { return uiTimes; }
    terreno::TerrainLine getUiTerrains() const { return uiTerrains; }
    terreno::Params currentParams() const;
    const terreno::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }
    double currentSampleRate() const { return lastRate.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override { updateLatency(); }
    void updateLatency();

    terreno::Engine engine;
    juce::SpinLock linesLock;
    terreno::TimeLine pendingTimes, uiTimes;
    terreno::TerrainLine pendingTerrains, uiTerrains;
    std::atomic<bool> linesDirty { true };
    std::atomic<int> textsCounter { 0 };
    std::atomic<double> lastRate { 48000.0 };
    double barQ = 4.0;

    std::atomic<float>* pTerrain = nullptr;
    std::atomic<float>* pDepth = nullptr;
    std::atomic<float>* pWalk = nullptr;
    std::array<std::atomic<float>*, terreno::numTerrains> pShape {};
    std::atomic<float>* pRotation = nullptr;
    std::atomic<float>* pShiftX = nullptr;
    std::atomic<float>* pShiftY = nullptr;
    std::atomic<float>* pYSource = nullptr;
    std::atomic<float>* pDelay = nullptr;
    std::atomic<float>* pStereo = nullptr;
    std::atomic<float>* pSpread = nullptr;
    std::atomic<float>* pQuality = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pComp = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pPattern = nullptr;
    std::atomic<float>* pFade = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TerrenoProcessor)
};
