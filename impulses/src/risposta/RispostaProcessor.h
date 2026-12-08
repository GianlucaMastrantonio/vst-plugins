// Risposta: effetto che ascolta il piano e risponde con i suoni del motore comune.
#pragma once

#include "../common/SoundParams.h"
#include "../common/Presets.h"
#include "Detector.h"
#include "../sounds/Avvio.h"
#include "../sounds/Output.h"

#ifndef RISPOSTA_DISPLAY_NAME
 #define RISPOSTA_DISPLAY_NAME "Response"
#endif

class RispostaProcessor : public juce::AudioProcessor
{
public:
    RispostaProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return RISPOSTA_DISPLAY_NAME; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    // Dalla 0.4 i preset stanno solo nel menu dell'interfaccia: all'host non si espone
    // nessun programma, cosi' l'host non puo' cambiare il preset da solo.
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }   // il validatore VST3 vuole un nome
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);       // dal menu dell'interfaccia
    int currentPresetIndex() const;     // ultimo preset scelto, -1 se nessuno

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    impulsi::SequenceSlot sequenceWeak, sequenceStrong;

    // Ultimo attacco, per l'interfaccia.
    std::atomic<int>   lastCount { 0 };
    std::atomic<float> lastPeakDb { -120.0f }, lastFreq { 0.0f };
    std::atomic<bool>  lastStrong { false };
    std::atomic<int>   lastSound { -2 };
    std::atomic<bool>  uiRunning { true }, uiPending { false };   // Avvio, per l'interfaccia
    std::atomic<int>   presetCounter { 0 };

    static double velocityFromPeak (double peakDb) { return juce::jlimit (0.05, 1.0, (peakDb + 48.0) / 48.0); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* left, float* right, int n);

    impulsi::Engine engine;
    impulsi::SoundParamReader reader;
    impulsi::Settings settings;
    risposta::Detector detector;
    risposta::DetectorSettings detSettings;

    std::atomic<float>* pSens = nullptr;
    std::atomic<float>* pMinDist = nullptr;
    std::atomic<float>* pQuant = nullptr;
    std::atomic<float>* pStrong = nullptr;
    std::atomic<float>* pDry = nullptr;
    std::atomic<float>* pWet = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;
    std::atomic<float>* pSaturation = nullptr;
    impulsi::StartGate gate;
    impulsi::SafetyLimiter limiter;

    // ritardo dell'originale (= latenza)
    std::vector<float> delayL, delayR;
    int delayPos = 0, delayLen = 1;

    struct Scheduled { int64_t time; impulsi::Trigger trigger; };
    std::array<Scheduled, 64> queue {};
    int queueCount = 0;

    std::vector<float> wetL, wetR;
    int64_t sampleCounter = 0;
    bool wasPlaying = false, playing = false, refStart = false;
    double ppq = 0.0, bpm = 120.0;
    double sr = 48000.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RispostaProcessor)
};
