# Accents

Effetto audio: un transient shaper a pattern. Riconosce ogni colpo che entra e gli dà un accento preso da un pattern a tempo con il brano: `>` forte, `.` debole, `-` normale. Ogni accento ha il suo attacco, la sua coda e la sua lunghezza, che chiude il colpo dopo quel tempo (libera lo lascia intero). Due righe indipendenti si ripetono per conto loro e scivolano l'una sull'altra: i tempi (`2`, `1`, `2 2 2 1s 1`, con frazioni, terzine e `s` per un passo azzerato) e gli accenti (`> . - .`, anche attaccati: `>..>..>.`). Soglia del riconoscimento, durata dell'attacco, mix, volume. Precisione: 2 ms di anticipo per prendere l'attacco dal primo campione, con 2 ms di latenza dichiarata solo quando è accesa. Avvio con quantizzazione come negli altri plugin.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Accenti", ora si chiama "Accents" (cartella `vst/accents`, manuale `../manuali/accents.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Accenti.vst3" e "Accenti.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Accenti/`. Dal 7/12/2026.

Versione interna 0.4 (29/11/2026). In Ableton il plugin si chiama solo "Accents", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Acgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.3 la 0.4 aggiunge in fondo alla catena il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Parametri e identificativi non cambiano.

Rispetto alla 0.2 la 0.3 aggiunge trenta preset in sei gruppi, solo nel menu Preset del plugin (l'host non vede programmi), nomi dei parametri al massimo di 14 caratteri e parametri nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`): un parametro nuovo va sempre in fondo e nessuno si toglie. Con le stesse impostazioni il suono è identico alla 0.2 e uno stato della 0.2 si carica uguale; le automazioni fatte sui parametri della 0.2 vanno rifatte. Verifiche: test del motore, host VST3 (ordine dei parametri, stato della 0.2 identico byte per byte, nessun programma esposto), pluginval livello 10. Rispetto alla 0.1 la 0.2 cambia solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Accents/`.

Il manuale è in `../manuali/accents.pdf` (sorgente `../manuali/accents.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (effetto, tipo `aufx`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Host VST3 di prova: parametri e identificativi uguali alla versione precedente.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.4, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 25 casi. Negli altri 47 la versione precedente superava -1 dBFS (fino a +26,05 dBFS) e la 0.4 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (righe di testo, riconoscimento dei colpi con passa alto a 1 kHz e due inseguitori, forma di ogni colpo, passi azzerati, anticipo di 2 ms con cambio di latenza in dissolvenza, pattern, Avvio).
- `src/PluginProcessor.*`: parametri (nell'ordine dell'interfaccia), stato salvato nel progetto, preset, tempo dell'host, latenza dichiarata.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/Presets.*`: i trenta preset e il menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con la tabella degli accenti, promemoria e traduzione dal vivo delle righe, accenti sui passi nel tempo, forma d'onda di ingresso e uscita con i colpi riconosciuti, pattern.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
