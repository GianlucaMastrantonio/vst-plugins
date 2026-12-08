# Arpeggio

Strumento MIDI: riceve note e produce note, a tempo con il brano. L'uscita audio è muta. Due modi.

Per nota: ogni nota tenuta prende una riga di una tabella (fino a 8). Ogni riga ha quattro colonne che si ripetono per conto loro e si sfasano fra loro: tempi (`4`, `3`, `2 2 4s`, con frazioni, terzine `t` e pause `s`), altezze (semitoni dalla nota: `0 7 12`), accenti (`>` forte, `.` debole, `-` normale) e durata (percentuale del passo, `~` lega alla successiva). Le righe girano sempre, agganciate al brano: una nota che arriva suona dal colpo successivo della sua riga. Numerazione per altezza (1 = la più grave, riassegnamento alla battuta o subito) oppure per ordine di arrivo. Tieni, resta nella scala, massimo note.

Ordine: una sola riga che suona le note tenute nell'ordine scritto (`1 3 2 4`, `su`, `giù`, `su-giù`, `converge`, `diverge`, `con-div`, `premute`, `accordo`, `caso`, `caso-nuova`, `caso-fisso`, `r` capovolge), con le stesse colonne.

Dalla 0.2: colonna offset (da quale passo parte la riga, o da quale posizione l'ordine), casualità per gli stili casuali con seme fisso, swing su ottavi o sedicesimi, ripartenza (sempre, con la nota, ogni N battute o sedicesimi), ripetizioni (infinite di partenza; con 1 si imita una pennata), trasposizione a ogni giro in semitoni o in gradi della scala, velocity che va verso un valore in un tempo dato. Con le impostazioni di partenza la 0.2 suona come la 0.1.

Avvio con quantizzazione e riferimento come negli altri plugin. Nessuna nota resta appesa: cambi di modo, di righe, stop, salti, Avvio spento.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese, e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Dal 7/12/2026.

Versione interna 0.4 (27/11/2026). In Ableton il plugin si chiama solo "Arpeggio", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Argm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Arpeggio/`.

Novità della 0.4, con le stesse impostazioni le note che escono sono identiche alla 0.3:
- 33 preset in sei gruppi (Base, Pulsazioni, Poliritmi, Rock, Ordine e caso, Movimento), solo nel menu Preset del plugin: all'host non si espone nessun programma, il nome del preset si salva nello stato ma non si riapplica mai da solo. Un preset imposta modo, righe, riga dell'ordine e controlli del giro; non tocca Tieni, scala, Avvio, Quantizza avvio e Riferimento.
- Nomi dei parametri di al massimo 14 caratteri (`src/ParamNames.h`, abbreviazioni comuni a tutti i plugin).
- Identificativo di ogni parametro uguale alla sua posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`), parametri nell'ordine dell'interfaccia: Ableton li mostra in quell'ordine. Un parametro nuovo va sempre in fondo e nessuno si toglie. Le automazioni fatte sulla 0.3 vanno rifatte.

Verifiche della 0.4 su Linux: test del motore (165 controlli, motore invariato), prova dei preset (note con accordo tenuto e sequenza di accordi, nessuna nota appesa, nessun doppione), avvisi all'host, stato, ordine dei ParamID, uno stato della 0.3 dà le stesse note nella 0.4, pluginval livello 10.

Il manuale è in `../manuali/arpeggio.pdf` (sorgente `../manuali/arpeggio.tex`), con la procedura per Ableton: Arpeggio su una traccia MIDI, un'altra traccia con "MIDI da: traccia > Arpeggio".

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (strumento, tipo `aumu`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. In Ableton l'uscita MIDI di un plugin funziona con il VST3. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore, senza JUCE (righe di testo, note tenute e numerazione, righe che girano sempre, colonne sfasate, scala, modo ordine e stili, offset, swing, ripartenza, ripetizioni, trasposizione, velocity, note in uscita contate per altezza, Avvio).
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto, tempo dell'host, MIDI in ingresso e in uscita.
- `src/Presets.*`: i preset (dalla 0.4); `src/ParamNames.h`: nomi dei parametri per l'host.
- `src/PluginEditor.*`: interfaccia con la tabella delle righe, nota di ogni riga dal vivo, promemoria e traduzione della riga scelta, anteprima di due battute.
- `tests/test_engine.cpp`: test numerici del motore (165 controlli).
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
