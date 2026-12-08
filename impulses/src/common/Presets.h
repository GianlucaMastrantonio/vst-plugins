// Impulsi / Risposta: preset (dalla 0.4).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il suono (i sei suoni, casualita', Intona, saturazione e le
// sequenze; in Risposta anche la quantizzazione) e avvisa l'host di ogni parametro che
// cambia. Non tocca i comandi che dipendono dalla traccia: scelta del suono, Avvio,
// uscita, ascolto (sensibilita', distanza minima, soglia forte), originale ed elettronica.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace impulsi
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// which: 0 sequenza di Impulsi, 1 attacchi deboli, 2 attacchi forti (Risposta).
juce::String presetSequence (int index, int which);

// Rimette ai valori iniziali i parametri del suono e applica il preset. Ogni parametro
// che cambia valore viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index, bool risposta);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato. Gli stati fino alla 0.3 avevano l'indice
// "program" (0..3): lo converte nel nome, senza applicare niente.
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace impulsi
