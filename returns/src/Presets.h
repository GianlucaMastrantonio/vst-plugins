// Ritorni: preset (dalla 0.4).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta le eco: il pattern, Decadimento, Retroazione, Scurimento,
// Dissolvenza, Deriva, Ritorno, Consumo, Rumore, Buchi e Casualita'. Avvisa l'host di
// ogni parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia: Originale, Eco, Congela ingresso,
// Avvio, Quantizza avvio e Riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e il pattern salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ritornipresets
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Pattern del preset.
juce::String presetPattern (int index);

// Imposta i parametri delle eco. Ogni parametro che cambia valore viene comunicato
// all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace ritornipresets
