// Accenti: preset (dalla 0.3).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il suono: i tre simboli (attacco, coda, lunghezza), la durata
// dell'attacco e le due righe (tempi e accenti), e avvisa l'host di ogni parametro che
// cambia. Non tocca i comandi che dipendono dalla traccia: soglia, precisione, mix,
// volume, Avvio, quantizza avvio e riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace accenti
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

juce::String presetTimes (int index);          // riga dei tempi
juce::String presetAccents (int index);        // riga degli accenti

// Rimette ai valori iniziali i parametri del suono e applica il preset. Ogni parametro
// che cambia valore viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace accenti
