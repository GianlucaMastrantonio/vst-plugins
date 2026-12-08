#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Presets.h"

#include <atomic>

#ifndef GRANI_VERSION_LABEL
 #define GRANI_VERSION_LABEL "0.4"
#endif

class GraniProcessor : public juce::AudioProcessor
{
public:
    GraniProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); limiter.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Grains"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.6; }

    // Dalla 0.4 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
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

    // Thread dei messaggi (interfaccia). Riga 0 = tempi, 1 = altezze, 2 = posizioni.
    // Restituisce false se il testo non e' valido (resta la riga precedente).
    bool setLineText (int line, const juce::String& text);
    juce::String getLineText (int line) const;
    grani::Lines getUiLines() const { return uiLines; }
    grani::Params currentParams() const;
    const grani::Engine& getEngine() const { return engine; }   // solo per il disegno
    double getSampleRateForView() const { return viewSampleRate.load(); }
    double getBarQForView() const { return viewBarQ.load(); }   // battuta in quarti, dal metro

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void pushLines();

    grani::Engine engine;
    grani::SafetyLimiter limiter;
    std::atomic<double> viewSampleRate { 48000.0 };
    std::atomic<double> viewBarQ { 4.0 };

    juce::SpinLock linesLock;
    grani::Lines pendingLines;
    std::atomic<bool> linesDirty { false };
    grani::Lines uiLines;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pDensity = nullptr;
    std::atomic<float>* pSize = nullptr;
    std::atomic<float>* pLegato = nullptr;
    std::atomic<float>* pShape = nullptr;
    std::atomic<float>* pPosition = nullptr;
    std::atomic<float>* pPitch = nullptr;
    std::atomic<float>* pDirection = nullptr;
    std::atomic<float>* pRandom = nullptr;
    std::atomic<float>* pFreeze = nullptr;
    std::atomic<float>* pDry = nullptr;
    std::atomic<float>* pWet = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;
    double barQ = 4.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GraniProcessor)
};
