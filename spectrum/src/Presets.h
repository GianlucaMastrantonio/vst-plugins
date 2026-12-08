// Spettro: preset (dalla 0.3).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta le quattro sezioni: Fotografie, Miscela, Passaggio, la riga
// dei tempi, Armoniche piu' forti e quante, Accordo spettrale, la sua quantita' e
// l'accordo, Stiramento e quanto stirare. Avvisa l'host di ogni parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia: Qualita' (cambia la latenza),
// Originale, Effetto, Avvio, Quantizza avvio e Riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e le righe salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace spettropresets
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Righe del preset.
juce::String presetTimes (int index);
juce::String presetChord (int index);

// Imposta i parametri delle quattro sezioni. Ogni parametro che cambia valore viene
// comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace spettropresets
