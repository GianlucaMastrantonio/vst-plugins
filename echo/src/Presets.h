// Eco: preset (dalla 0.3).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il suono: tempo (in ms o in sedicesimi), le tre testine,
// retroazione, wow e flutter, casualita', saturazione, tono, e le due righe dei tempi e
// delle testine (quelle che il preset non dice tornano vuote, come all'inizio). Avvisa
// l'host di ogni parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia: mix, volume, Avvio, quantizza avvio
// e riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e le righe salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace ecopresets
{

enum Text { times = 0, heads = 1 };

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Riga del preset (tempi o testine). Dove il preset non dice niente vale il testo di
// partenza, passato in defaultText.
juce::String presetText (int index, Text which, const juce::String& defaultText);

// Rimette ai valori iniziali i parametri del suono e applica il preset. Ogni parametro
// che cambia valore viene comunicato all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace ecopresets
