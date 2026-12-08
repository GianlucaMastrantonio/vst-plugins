// Distorsioni: preset (dalla 0.3).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il suono: tipo, quantita', soglia del crossover, pieghe,
// simmetria, colore della fase, tono, quantita' nel tempo, segue la nota, durata della
// curva, e i testi delle armoniche, dei tempi, delle quantita' dei passi e della curva
// (quelli che il preset non dice tornano ai testi di partenza). Avvisa l'host di ogni
// parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia: mix, compensazione, volume,
// sensibilita' degli attacchi, Avvio, quantizza avvio e riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e i testi salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace distpresets
{

enum Text { harmonics = 0, times = 1, amounts = 2, curve = 3 };

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Testo del preset (armoniche, tempi, quantita' dei passi, curva). Dove il preset non
// dice niente vale il testo di partenza, passato in defaultText.
juce::String presetText (int index, Text which, const juce::String& defaultText);

// Rimette ai valori iniziali i parametri del suono e applica il preset. Ogni parametro
// che cambia valore viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace distpresets
