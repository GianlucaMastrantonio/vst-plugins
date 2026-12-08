#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "SafetyLimiter.h"
#include "Presets.h"

#include <atomic>

#ifndef DIST_VERSION_LABEL
 #define DIST_VERSION_LABEL "0.3"
#endif

class DistorsioniProcessor : public juce::AudioProcessor
{
public:
    DistorsioniProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Distortions"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.02; }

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

    static juce::String defaultText (distpresets::Text which);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread dei messaggi. False se il testo non e' valido (resta la riga precedente).
    bool setHarmonicsText (const juce::String& text);
    bool setTimesText (const juce::String& text);
    bool setAmountsText (const juce::String& text);
    bool setCurveText (const juce::String& text);
    juce::String getHarmonicsText() const;
    juce::String getTimesText() const;
    juce::String getAmountsText() const;
    juce::String getCurveText() const;
    dist::HarmonicList getUiHarmonics() const { return uiHarmonics; }
    dist::TimeLine getUiTimes() const { return uiTimes; }
    dist::AmountLine getUiAmounts() const { return uiAmounts; }
    dist::Curve getUiCurve() const { return uiCurve; }
    dist::Params currentParams() const;
    const dist::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    dist::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.4)
    juce::SpinLock linesLock;
    dist::HarmonicList pendingHarmonics, uiHarmonics;
    dist::TimeLine pendingTimes, uiTimes;
    dist::AmountLine pendingAmounts, uiAmounts;
    dist::Curve pendingCurve, uiCurve;
    std::atomic<bool> linesDirty { true };
    std::atomic<int> textsCounter { 0 };
    double barQ = 4.0;

    std::atomic<float>* pType = nullptr;
    std::atomic<float>* pAmount = nullptr;
    std::atomic<float>* pThreshold = nullptr;
    std::atomic<float>* pFolds = nullptr;
    std::atomic<float>* pSymmetry = nullptr;
    std::atomic<float>* pColour = nullptr;
    std::atomic<float>* pAmountMode = nullptr;
    std::atomic<float>* pFollow = nullptr;
    std::atomic<float>* pCurveMs = nullptr;
    std::atomic<float>* pSens = nullptr;
    std::atomic<float>* pTone = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pComp = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DistorsioniProcessor)
};
