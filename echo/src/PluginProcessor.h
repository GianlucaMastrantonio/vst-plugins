#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Presets.h"

#include <atomic>

#ifndef ECO_VERSION_LABEL
 #define ECO_VERSION_LABEL "0.3"
#endif

class EcoProcessor : public juce::AudioProcessor
{
public:
    EcoProcessor();
    ~EcoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Echo"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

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
    bool setTimesText (const juce::String& text);
    bool setHeadsText (const juce::String& text);
    juce::String getTimesText() const;
    juce::String getHeadsText() const;

    eco::TimeLine getUiTimes() const { return uiTimes; }
    eco::HeadsLine getUiHeads() const { return uiHeads; }
    eco::Params currentParams() const;
    const eco::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }
    double hostBpm() const { return lastBpm.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushLines();
    void loadTextsFromState();

    eco::Engine engine;
    juce::SpinLock linesLock;
    eco::TimeLine pendingTimes, uiTimes;
    eco::HeadsLine pendingHeads, uiHeads;
    std::atomic<bool> linesDirty { true };
    std::atomic<int> textsCounter { 0 };
    std::atomic<double> lastBpm { 120.0 };
    double barQ = 4.0;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pTimeMs = nullptr;
    std::atomic<float>* pTime16 = nullptr;
    std::atomic<float>* pHead[eco::numHeads] = {};
    std::atomic<float>* pFeedback = nullptr;
    std::atomic<float>* pWow = nullptr;
    std::atomic<float>* pRandom = nullptr;
    std::atomic<float>* pSat = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EcoProcessor)
};
