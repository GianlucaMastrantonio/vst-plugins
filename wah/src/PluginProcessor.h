#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "SafetyLimiter.h"
#include "Presets.h"

#include <atomic>

#ifndef WAH_VERSION_LABEL
 #define WAH_VERSION_LABEL "0.3"
#endif

class WahProcessor : public juce::AudioProcessor,
                     private juce::Timer
{
public:
    WahProcessor();
    ~WahProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Wah"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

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
    bool setLevelsText (const juce::String& text);
    bool setNotesText (const juce::String& text);
    bool setAccentsText (const juce::String& text);
    bool setCurveText (const juce::String& text);
    juce::String getTimesText() const;
    juce::String getLevelsText() const;
    juce::String getNotesText() const;
    juce::String getAccentsText() const;
    juce::String getCurveText() const;
    wah::TimeLine getUiTimes() const { return uiTimes; }
    wah::PosLine getUiLevels() const { return uiLevels; }
    wah::PosLine getUiNotes() const { return uiNotes; }
    wah::AccentLine getUiAccents() const { return uiAccents; }
    wah::Curve getUiCurve() const { return uiCurve; }
    wah::Params currentParams() const;
    const wah::Engine& getEngine() const { return engine; }
    int textsVersion() const { return textsCounter.load(); }
    double sampleRateForView() const { return currentSr; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void updateLatency();

    wah::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.4)
    juce::SpinLock linesLock;
    wah::TimeLine pendingTimes, uiTimes;
    wah::PosLine pendingLevels, uiLevels, pendingNotes, uiNotes;
    wah::AccentLine pendingAccents, uiAccents;
    wah::Curve pendingCurve, uiCurve;
    std::atomic<bool> linesDirty { true };
    std::atomic<int> textsCounter { 0 };
    double barQ = 4.0;
    double currentSr = 48000.0;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pMotion = nullptr;
    std::atomic<float>* pPedal = nullptr;
    std::atomic<float>* pClosed = nullptr;
    std::atomic<float>* pOpen = nullptr;
    std::atomic<float>* pReso = nullptr;
    std::atomic<float>* pAccent = nullptr;
    std::atomic<float>* pGlide = nullptr;
    std::atomic<float>* pRatio = nullptr;
    std::atomic<float>* pCurveOn = nullptr;
    std::atomic<float>* pCurveMs = nullptr;
    std::atomic<float>* pCurveDepth = nullptr;
    std::atomic<float>* pSens = nullptr;
    std::atomic<float>* pMix = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WahProcessor)
};
