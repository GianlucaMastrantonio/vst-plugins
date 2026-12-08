#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "SafetyLimiter.h"
#include "Presets.h"

#include <atomic>

#ifndef RISONANZE_VERSION_LABEL
 #define RISONANZE_VERSION_LABEL "0.3"
#endif

class RisonanzeProcessor : public juce::AudioProcessor
{
public:
    RisonanzeProcessor();
    ~RisonanzeProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Resonances"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // Dalla 0.3 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
    // nessun programma, cosi' l'host non puo' cambiare il preset da solo.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);       // dal menu dell'interfaccia
    int currentPresetIndex() const;     // ultimo preset scelto, -1 se nessuno
    std::atomic<int> presetCounter { 0 };   // cambia a ogni preset applicato o stato caricato

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread dei messaggi. False se il testo non e' valido (resta la riga precedente).
    bool setTimesText (const juce::String& text);
    bool setChordsText (const juce::String& text);
    juce::String getTimesText() const;
    juce::String getChordsText() const;
    riso::TimeLine getUiTimes() const { return uiTimes; }
    riso::ChordLine getUiChords() const { return uiChords; }
    riso::Params currentParams() const;
    const riso::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    riso::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.4)
    juce::SpinLock linesLock;
    riso::TimeLine pendingTimes, uiTimes;
    riso::ChordLine pendingChords, uiChords;
    std::atomic<bool> linesDirty { true };
    std::atomic<int> textsCounter { 0 };
    double barQ = 4.0;

    std::atomic<float>* pKind = nullptr;
    std::atomic<float>* pDecay = nullptr;
    std::atomic<float>* pBright = nullptr;
    std::atomic<float>* pInput = nullptr;
    std::atomic<float>* pOnChange = nullptr;
    std::atomic<float>* pGlide = nullptr;
    std::atomic<float>* pDry = nullptr;
    std::atomic<float>* pWet = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RisonanzeProcessor)
};
