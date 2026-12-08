// Arpeggio: preset (dalla 0.4).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il pattern: il modo, le righe della tabella (tempi, altezze,
// accenti, durata, offset), la riga dell'ordine, e i controlli del giro (numerazione,
// massimo note, ripartenza, ripetizioni, trasposizione, swing, velocity, casualita').
// Avvisa l'host di ogni parametro che cambia, dentro un gesto.
// Non tocca i comandi che dipendono dalla traccia o dal brano: Tieni, Resta nella scala,
// Tonica e Scala, Avvio, Quantizza avvio e Riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e le righe salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace arpeggio
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Testo di una cella per il preset: row 0..7 righe, 8 riga dell'ordine; col come Column
// (0 tempi, 1 altezze, 2 accenti, 3 durata, 4 ordine, 5 offset). False se il preset non
// la scrive: allora vale il testo di partenza del plugin.
bool presetText (int index, int row, int col, juce::String& out);

// Identificativi dei parametri che un preset imposta (gli altri non li tocca).
const juce::StringArray& presetParameterIds();

// Porta ai valori di partenza i parametri del pattern e applica quelli del preset. Ogni
// parametro che cambia valore viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace arpeggio
