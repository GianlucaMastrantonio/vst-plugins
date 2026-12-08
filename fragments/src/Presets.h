// Preset di Frammenti (dalla 0.4). Stanno solo nel menu del plugin: l'host non vede
// programmi (getNumPrograms() = 1), cosi' non puo' rimettere un preset da solo.
//
// Frammenti ha un solo parametro (Volume): il suono sta nel suono caricato e nella
// tabella degli slice. Per questo un preset lavora sulla tabella, e NON tocca mai:
//   - il suono caricato;
//   - il Volume.
// Ci sono due tipi di preset.
//   Modi di suonare (tutti i gruppi tranne l'ultimo): tengono gli slice che ci sono,
//     con i loro bordi (inizio e fine) e i loro tasti, e riscrivono il modo di suonarli:
//     verso, trasposizione, voce, porzione da ripetere, ripete, durata, giro, fine,
//     se riparte, volume dello slice, attacco e rilascio. Alcuni valori cambiano da
//     uno slice all'altro, in giro (per esempio la trasposizione 0, 7, 12, 19).
//   Nuova divisione (l'ultimo gruppo): riscrive la lista degli slice sul suono caricato
//     (parti uguali o attacchi), uno per tasto da Do3 in su, con i valori di partenza.
// Ogni preset si puo' annullare con "annulla", come la proposta degli slice.
// Nello stato si salva il nome del preset scelto, mai riapplicato da solo.
#pragma once

#include "Engine.h"

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace frammentipresets
{

int numPresets();
juce::String presetName (int index);          // "" fuori dai limiti
juce::String presetGroup (int index);
juce::String presetDescription (int index);
bool rewritesSlices (int index);              // true per il gruppo Nuova divisione
int presetIndex (const juce::String& name);   // -1 se non c'e'

// Aggancio al passaggio per lo zero (lo fa il processore, sul suono caricato).
using Snap = std::function<double (double ms)>;

// Modi di suonare: tabella nuova con gli stessi slice (tasto, inizio, fine, uid) e il
// modo di suonare del preset. lengthMs e' la lunghezza del suono.
std::vector<frammenti::SliceDef> applyMode (int index, const std::vector<frammenti::SliceDef>& defs, const Snap& snap);

// Nuova divisione: lista nuova di slice sul suono.
std::vector<frammenti::SliceDef> divide (int index, const frammenti::SampleData& sample, const Snap& snap);

// Menu dei preset: i gruppi sono intestazioni, id = indice + 1.
void fillPresetBox (juce::ComboBox& box);

} // namespace frammentipresets
