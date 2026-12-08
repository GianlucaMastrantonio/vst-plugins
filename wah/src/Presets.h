// Wah: preset (dalla 0.3).
//
// I preset stanno solo nel menu "Preset" in cima all'interfaccia e non vengono esposti
// all'host come programmi (getNumPrograms() = 1): cosi' l'host non puo' cambiarli da
// solo. Un preset imposta il filtro e le righe: Posizioni, Chiuso, Aperto, Risonanza,
// Accento, Scivolata, Rapporto, Curva per nota, Durata curva, Profondita' curva, le
// righe dei tempi, delle posizioni, delle note e degli accenti e la curva. Avvisa
// l'host di ogni parametro che cambia.
// Non tocca i comandi che dipendono dalla traccia o dal modo di suonare: Movimento,
// Pedale, Sensibilita' attacchi, Mix, Volume, Avvio, Quantizza avvio e Riferimento.
// Il nome del preset scelto si salva nello stato, ma al caricamento valgono sempre i
// parametri e le righe salvati: il preset non viene mai riapplicato da solo.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace wahpresets
{

int numPresets();
juce::String presetName (int index);
juce::String presetGroup (int index);
juce::String presetDescription (int index);   // una riga, per il manuale
int presetIndex (const juce::String& name);    // -1 se non c'e'

// Righe del preset.
juce::String presetTimes (int index);
juce::String presetLevels (int index);
juce::String presetNotes (int index);
juce::String presetAccents (int index);
juce::String presetCurve (int index);

// Imposta i parametri del filtro. Ogni parametro che cambia valore viene comunicato
// all'host con begin/endChangeGesture.
void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index);

// Riempie il menu dei preset con i gruppi come intestazioni (id = indice + 1).
void fillPresetBox (juce::ComboBox& box);

// Nome del preset salvato nello stato ("" se nessuno).
juce::String presetNameFromState (const juce::ValueTree& state);
void storePresetName (juce::ValueTree& state, const juce::String& name);

} // namespace wahpresets
