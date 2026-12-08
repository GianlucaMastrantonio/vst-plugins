#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "SafetyLimiter.h"
#include "Presets.h"

#include <atomic>

#ifndef RITORNI_VERSION_LABEL
 #define RITORNI_VERSION_LABEL "0.4"
#endif

class RitorniProcessor : public juce::AudioProcessor
{
public:
    RitorniProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Returns"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    // Dalla 0.4 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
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

    // Thread dei messaggi (interfaccia).
    bool setPatternText (const juce::String& text);
    juce::String getPatternText() const;
    ritorni::Pattern getUiPattern() const { return uiPattern; }
    ritorni::Params currentParams() const;
    const ritorni::Engine& getEngine() const { return engine; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    ritorni::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.5)

    juce::SpinLock patternLock;
    ritorni::Pattern pendingPattern;
    std::atomic<bool> patternDirty { false };
    ritorni::Pattern uiPattern;

    std::atomic<float>* pDecay = nullptr;
    std::atomic<float>* pFeedback = nullptr;
    std::atomic<float>* pDark = nullptr;
    std::atomic<float>* pDry = nullptr;
    std::atomic<float>* pWet = nullptr;
    std::atomic<float>* pFade = nullptr;
    std::atomic<float>* pDrift = nullptr;
    std::atomic<float>* pReturn = nullptr;
    std::atomic<float>* pWear = nullptr;
    std::atomic<float>* pWearNoise = nullptr;
    std::atomic<float>* pWearHoles = nullptr;
    std::atomic<float>* pRandom = nullptr;
    std::atomic<float>* pFreeze = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;
    double barQ = 4.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RitorniProcessor)
};
