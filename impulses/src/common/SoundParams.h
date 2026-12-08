// Impulsi / Risposta: parametri JUCE comuni ai due plugin (suoni, pesi, casualita').
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "../sounds/SoundEngine.h"

#include <array>
#include <atomic>

namespace impulsi
{

// Identificativi: "<suono>_dur", "_pitch", "_chr", "_level", "_pan", "_weight".
juce::String paramId (int sound, const char* what);

void addSoundParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);
void addRandomParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

// Dalla 0.2: Avvio ("run"), Quantizza avvio ("startQuant"), Riferimento ("reference")
// e Saturazione ("saturation", solo sull'elettronica).
void addStartParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout);
void addSaturationParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout);

class SoundParamReader
{
public:
    void init (juce::AudioProcessorValueTreeState& apvts);
    void read (Settings& out) const;  // thread audio, senza allocazioni

private:
    std::array<std::array<std::atomic<float>*, 5>, numSounds> p {};
    std::array<std::atomic<float>*, numSounds> w {};
    std::atomic<float>* randomness = nullptr;
    std::atomic<float>* tune = nullptr;
};

// Una sequenza testuale salvata nello stato del plugin e passata al thread audio
// senza bloccarlo (stesso schema del pattern di Raffica).
// Nota sotto i comandi dell'Avvio, come negli altri plugin. events: "le note nuove" o "gli attacchi nuovi".
juce::String startNote (bool run, int startQuant, bool refStart, const char* events);

class SequenceSlot
{
public:
    SequenceSlot (juce::AudioProcessorValueTreeState& state, juce::Identifier property, juce::String defaultText);

    bool setText (const juce::String& text);   // thread dei messaggi; false se non valida
    juce::String getText() const;
    void restoreFromState();                   // dopo setStateInformation
    void markDirty() { dirty = true; }

    // Thread audio: se c'e' una sequenza nuova la copia nel motore.
    void pushTo (Engine& engine, int slot);
    const Sequence& uiSequence() const { return ui; }

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::Identifier prop;
    juce::String def;
    juce::SpinLock lock;
    Sequence pending, ui;
    std::atomic<bool> dirty { false };
};

} // namespace impulsi
