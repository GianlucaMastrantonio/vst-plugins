// Bande: preset (dalla 0.3).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il suono: numero di bande, distribuzione, frequenza minima e
// massima, profondita', le frequenze a mano e tutte le celle della tabella (tempi,
// attacco, rilascio e volume delle 16 righe). Avvisa l'host di ogni parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia: mix, volume, Avvio, quantizza avvio e
// riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e i testi salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace bande
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Testo di una cella (0 tempi, 1 attacco, 2 rilascio, 3 volume) della riga row (0..15)
// e testo delle frequenze a mano. Dove il preset non dice niente vale il testo di partenza,
// passato in defaultText.
juce::String presetCellText (int index, int row, int cell, const juce::String& defaultText);
juce::String presetCentersText (int index, const juce::String& defaultText);

// Rimette ai valori iniziali i parametri del suono e applica il preset. Ogni parametro
// che cambia valore viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace bande
