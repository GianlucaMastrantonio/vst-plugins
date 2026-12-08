#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine.h"
#include "SafetyLimiter.h"
#include "Presets.h"

#include <mutex>

class FrammentiProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    FrammentiProcessor();
    ~FrammentiProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Fragments"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Preset solo nel menu del plugin: l'host non vede programmi e non puo' rimettere
    // un preset da solo (vedi Presets.h).
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return getName(); }   // non vuoto (validatore VST3)
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ------------------------------------------------ thread dei messaggi
    juce::String loadFile (const juce::File& f);          // "" se riuscito, altrimenti il motivo
    bool hasSample() const { return sample != nullptr; }
    std::shared_ptr<const frammenti::SampleData> getSample() const { return sample; }
    const std::vector<frammenti::SliceDef>& getDefs() const { return defs; }

    // Sostituisce la tabella (ordinata per tasto). Con saveUndo la tabella
    // precedente si puo' ripristinare con undo().
    void setDefs (std::vector<frammenti::SliceDef> d, bool saveUndo);
    void propose (double sensitivity);
    bool canUndo() const { return undoValid; }
    void undo();

    // Valori nuovi: bordi agganciati allo zero e limitati al suono.
    frammenti::SliceDef newSlice (double startMs, double endMs) const;
    double snapMs (double ms) const;

    // ------------------------------------------------ preset (thread dei messaggi)
    // Applica il preset alla tabella (si annulla con undo). Restituisce "" se riuscito,
    // altrimenti il motivo (per esempio nessun suono caricato): in quel caso non cambia niente.
    juce::String applyPreset (int index);
    int currentPresetIndex() const;              // dal nome salvato nello stato, -1 se nessuno
    std::atomic<int> presetCounter { 0 };        // cresce a ogni preset applicato o stato caricato

    const frammenti::Engine& getEngine() const { return engine; }
    juce::AudioProcessorValueTreeState apvts;

    static juce::String version() { return FRAMMENTI_VERSION_LABEL; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void rebuild();
    void timerCallback() override;

    frammenti::Engine engine;
    safety::SafetyLimiter limiter;   // limitatore di sicurezza in fondo alla catena (dalla 0.5)
    std::shared_ptr<const frammenti::SampleData> sample;
    std::vector<frammenti::SliceDef> defs;

    juce::String presetName;         // preset scelto (si salva nello stato, mai riapplicato)
    juce::String undoPresetName;
    bool undoValid = false;
    std::shared_ptr<const frammenti::SampleData> undoSample;
    std::vector<frammenti::SliceDef> undoDefs;

    std::recursive_mutex dataLock;   // tabella e suono (lo stato puo' essere letto da un altro thread)
    int uidCounter = 0;
    std::mutex programLock;
    std::unique_ptr<frammenti::Program> live;
    std::vector<std::unique_ptr<frammenti::Program>> retired;
    frammenti::RenderCache cache;
    uint64_t genCounter = 0;

    std::atomic<float>* pVolume = nullptr;
    std::vector<frammenti::MidiNote> notes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FrammentiProcessor)
};
