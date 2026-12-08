#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "SafetyLimiter.h"

#include <atomic>

#ifndef SENI_VERSION_LABEL
 #define SENI_VERSION_LABEL "0.2"
#endif

class SeniProcessor : public juce::AudioProcessor
{
public:
    SeniProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Sines"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }

    // I preset stanno solo nel menu del plugin (dalla 0.4): all'host si presenta un solo
    // programma, cosi' Ableton non puo' cambiarli da solo.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }   // non vuoto (validatore VST3)
    void changeProgramName (int, const juce::String&) override {}

    // Menu dei preset. Applicare un preset avvisa l'host di ogni parametro che cambia.
    // Il nome si salva nello stato ma al caricamento il preset non si riapplica.
    static int numMenuPresets();
    static juce::String menuPresetName (int index);
    void applyMenuPreset (int index);
    int currentMenuPreset() const { return currentPreset; }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Thread dei messaggi. False se il testo non e' valido (resta la riga precedente).
    bool setPartialsText (const juce::String& text);
    bool setTimesText (const juce::String& text);
    bool setAccentsText (const juce::String& text);
    juce::String getPartialsText() const;
    juce::String getTimesText() const;
    juce::String getAccentsText() const;
    seni::PartialMode currentMode() const;
    seni::PartialList getUiPartials() const { return currentMode() == seni::PartialMode::harmonics ? uiHarm : uiInt; }
    seni::TimeLine getUiTimes() const { return uiTimes; }
    seni::AccentLine getUiAccents() const { return uiAccents; }
    seni::Params currentParams() const;
    const seni::Engine& getEngine() const { return engine; }
    int linesVersion() const { return linesCounter.load(); }   // cambia quando un preset riscrive le righe

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyPreset (int index);

    seni::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.3)
    juce::SpinLock linesLock;
    seni::PartialList pendingHarm, pendingInt, uiHarm, uiInt;
    seni::TimeLine pendingTimes, uiTimes;
    seni::AccentLine pendingAccents, uiAccents;
    std::atomic<bool> linesDirty { true };
    int lastMode = -1;
    std::atomic<int> linesCounter { 0 };
    int currentPreset = 0;   // indice del preset scelto nel menu, -1 se nessuno

    std::vector<seni::MidiEvent> midiEvents;
    double barQ = 4.0;

    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pInharm = nullptr;
    std::atomic<float>* pWidth = nullptr;
    std::atomic<float>* pAttack = nullptr;
    std::atomic<float>* pDecay = nullptr;
    std::atomic<float>* pSustain = nullptr;
    std::atomic<float>* pRelease = nullptr;
    std::atomic<float>* pTilt = nullptr;
    std::atomic<float>* pClick = nullptr;
    std::atomic<float>* pQuasi = nullptr;
    std::atomic<float>* pSub = nullptr;
    std::atomic<float>* pSubLevel = nullptr;
    std::atomic<float>* pVoice = nullptr;
    std::atomic<float>* pGlide = nullptr;
    std::atomic<float>* pVel = nullptr;
    std::atomic<float>* pDepth = nullptr;
    std::atomic<float>* pFall = nullptr;
    std::atomic<float>* pLevel = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeniProcessor)
};
