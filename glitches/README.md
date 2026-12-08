# Glitches

Effetto di errori digitali (salto da CD, loop minuscoli, buchi, bit sgretolati) su una griglia sincronizzata al brano. Quale errore parte a ogni passo lo decide una sequenza scritta, per esempio `salto - - buco loop - bit -`, con una casualità regolabile da zero che sceglie una parte dei passi secondo i pesi.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Errori", ora si chiama "Glitches" (cartella `vst/glitches`, manuale `../manuali/glitches.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Errori.vst3" e "Errori.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Errori/`. Dal 7/12/2026.

Versione interna 0.4 (29/11/2026). In Ableton il plugin si chiama solo "Glitches", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Ergm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.3 la 0.4 aggiunge in fondo alla catena il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Parametri e identificativi non cambiano.

Rispetto alla 0.2 la 0.3 aggiunge trentadue preset in sei gruppi, solo nel menu Preset del plugin (l'host non vede programmi): un preset imposta passo, casualità, dissolvenza, pesi, i comandi dei quattro errori e la sequenza, e non tocca Originale, Glitches e Avvio. I nomi dei parametri sono al massimo di 14 caratteri (Salto framm., Quant. avvio) e i parametri stanno nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`): un parametro nuovo va sempre in fondo e nessuno si toglie. Con le stesse impostazioni il suono è identico alla 0.2 e uno stato della 0.2 si carica uguale; le automazioni fatte sui parametri della 0.2 vanno rifatte. Verifiche: test del motore (g++ e clang), programma di prova (nomi, avvisi all'host, stato, livelli dei preset su chitarra, voce, batteria e seno con ingresso a -9 dBFS), host VST3 (ordine dei parametri, stato della 0.2 identico byte per byte anche risalvato, nessun programma esposto), pluginval livello 10. I preset senza bit restano al picco dell'ingresso; quelli con il bit, come Iniziale, arrivano fino a circa -1 dBFS per i bit invertiti, e Glitches non ha un limitatore. Rispetto alla 0.1 la 0.2 cambia solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Glitches/`.

Il manuale è in `../manuali/glitches.pdf` (sorgente `../manuali/glitches.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit, viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Host VST3 di prova: parametri e identificativi uguali alla versione precedente.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.4, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 56 casi. Negli altri 16 la versione precedente superava -1 dBFS (fino a +8,52 dBFS) e la 0.4 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (griglia, sequenza, casualità, i quattro errori, Avvio).
- `src/PluginProcessor.*`: parametri (nell'ordine dell'interfaccia), stato salvato nel progetto, preset, tempo dell'host.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/Presets.*`: i trentadue preset e il menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con il menu dei preset, promemoria, traduzione dal vivo della sequenza e disegno dei passi.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
