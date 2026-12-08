#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Presets.h"

#include <atomic>

// Nome e versione visibili, dati dal CMakeLists (fuori dal plugin, per esempio nei
// programmi di prova, valgono i valori di riserva).
#ifndef RAFFICA_VERSION_LABEL
 #define RAFFICA_VERSION_LABEL "0.6"
#endif
#ifdef JucePlugin_Name
 #define RAFFICA_NAME JucePlugin_Name
#else
 #define RAFFICA_NAME "Burst"
#endif

class RafficaProcessor : public juce::AudioProcessor
{
public:
    RafficaProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return RAFFICA_NAME; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Dalla 0.6 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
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
    raffica::Pattern getUiPattern() const { return uiPattern; }
    raffica::Params currentParams (double barQ = 4.0) const;
    bool getShowPlayback() const;
    void setShowPlayback (bool show);

    // Metro comunicato dall'host (4/4 finche' non arriva).
    int getMeterNumerator() const   { return meterNumerator.load(); }
    int getMeterDenominator() const { return meterDenominator.load(); }
    const raffica::UiState& getUiState() const { return engine.ui; }

    static const juce::StringArray& intervalNames();
    static double intervalToQ (int index, double barQ);
    static int intervalBars (int index);

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    raffica::Engine engine;
    raffica::SafetyLimiter limiter;

    juce::SpinLock patternLock;
    raffica::Pattern pendingPattern;
    std::atomic<bool> patternDirty { false };
    raffica::Pattern uiPattern;

    std::atomic<float>* pInterval = nullptr;
    std::atomic<float>* pOffset = nullptr;
    std::atomic<float>* pTotal = nullptr;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pPatternEnd = nullptr;
    std::atomic<float>* pStart = nullptr;
    std::atomic<float>* pEnd = nullptr;
    std::atomic<float>* pShape = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pFade = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    double barQ = 4.0;
    std::atomic<int> meterNumerator { 4 }, meterDenominator { 4 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RafficaProcessor)
};
