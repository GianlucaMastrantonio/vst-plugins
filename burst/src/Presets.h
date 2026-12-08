// Raffica: preset (dalla 0.6).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta la cattura e la raffica: Interval, Offset, Lunghezza totale,
// Raffica (Pattern o Curva), A fine pattern, il pattern, Prima fetta, Ultima fetta,
// Forma e Dissolvenza. Avvisa l'host di ogni parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia: Mix, Avvio, Quantizza avvio,
// Riferimento e "mostra riproduzione".
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e il pattern salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace rafficapresets
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Pattern del preset.
juce::String presetPattern (int index);

// Imposta i parametri della cattura e della raffica. Ogni parametro che cambia valore
// viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace rafficapresets
