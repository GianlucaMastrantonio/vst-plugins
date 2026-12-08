// Impulsi: strumento MIDI con i sei suoni del motore comune.
#pragma once

#include "../common/SoundParams.h"
#include "../common/Presets.h"
#include "../sounds/Avvio.h"
#include "../sounds/Output.h"

#ifndef IMPULSI_DISPLAY_NAME
 #define IMPULSI_DISPLAY_NAME "Impulses"
#endif

class ImpulsiProcessor : public juce::AudioProcessor
{
public:
    ImpulsiProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); limiter.reset(); wasPlaying = false; }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return IMPULSI_DISPLAY_NAME; }
    bool acceptsMidi() const override { return true; }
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
    impulsi::SequenceSlot sequence;
    std::atomic<int> lastSound { -2 };  // per l'interfaccia; -2 = nessun evento ancora
    std::atomic<bool> uiRunning { true }, uiPending { false };   // Avvio, per l'interfaccia
    std::atomic<int> presetCounter { 0 };                        // cambia a ogni preset applicato

    // Tasto MIDI -> suono nel modo Tasti (Do click, Re ping, Mi sub, Fa rumore, Sol digitale,
    // La raffica; gli altri tasti non suonano). Ottava: 0 per la nota 60 (Do3 in Ableton).
    static int soundForKey (int note);
    static int octaveForKey (int note) { return note / 12 - 5; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    impulsi::Engine engine;
    impulsi::SoundParamReader reader;
    impulsi::Settings settings;
    std::atomic<float>* pChoice = nullptr;
    std::atomic<float>* pOutput = nullptr;
    std::atomic<float>* pRun = nullptr;
    std::atomic<float>* pStartQuant = nullptr;
    std::atomic<float>* pReference = nullptr;
    std::atomic<float>* pSaturation = nullptr;
    bool wasPlaying = false;
    impulsi::StartGate gate;
    impulsi::SafetyLimiter limiter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImpulsiProcessor)
};
