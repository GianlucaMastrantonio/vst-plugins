#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "SafetyLimiter.h"
#include "Presets.h"

#include <atomic>

#ifndef SPETTRO_VERSION_LABEL
 #define SPETTRO_VERSION_LABEL "0.3"
#endif

class SpettroProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    SpettroProcessor();
    ~SpettroProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Spectrum"; }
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

    // Thread dei messaggi. False se il testo non e' valido (resta quello precedente).
    bool setTimesText (const juce::String& text);
    bool setChordText (const juce::String& text);
    juce::String getTimesText() const;
    juce::String getChordText() const;
    spettro::TimeLine getUiTimes() const { return uiTimes; }
    spettro::Chord getUiChord() const { return uiChord; }
    spettro::Params currentParams() const;
    const spettro::Engine& getEngine() const { return engine; }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void updateLatency();

    spettro::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.4)
    juce::SpinLock textLock;
    spettro::TimeLine pendingTimes;
    spettro::Chord pendingChord;
    std::atomic<bool> timesDirty { false }, chordDirty { false };
    spettro::TimeLine uiTimes;
    spettro::Chord uiChord;
    bool prepared = false;

    std::atomic<float>* pPhotoOn = nullptr;
    std::atomic<float>* pPhotoMix = nullptr;
    std::atomic<float>* pPhotoGlide = nullptr;
    std::atomic<float>* pStrongOn = nullptr;
    std::atomic<float>* pStrongN = nullptr;
    std::atomic<float>* pChordOn = nullptr;
    std::atomic<float>* pChordAmount = nullptr;
    std::atomic<float>* pStretchOn = nullptr;
    std::atomic<float>* pStretch = nullptr;
    std::atomic<float>* pQuality = nullptr;
    std::atomic<float>* pDry = nullptr;
    std::atomic<float>* pWet = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;
    double barQ = 4.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpettroProcessor)
};
