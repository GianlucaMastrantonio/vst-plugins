# Bands

Effetto audio: divide il suono in 8 o 16 bande strette e dà a ogni banda il suo ritmo. Ogni banda ha una riga di tempi in sedicesimi (`3 3 2`, con frazioni `1/2`, terzine `2t` e pause `4s`): a ogni passo che non è una pausa la banda si apre con un attacco e si richiude con un rilascio. Le righe hanno lunghezze diverse e si ripetono per conto loro, così le bande formano una poliritmia. Le bande sono distribuite in modo uniforme in ottave fra una frequenza minima e una massima, oppure con i centri scritti a mano. Per ogni banda: attacco e rilascio in ms, volume in dB. Profondità (quanto si chiude una banda chiusa), mix, volume e un limitatore di sicurezza sempre acceso che non lascia mai superare 0 dBFS. Avvio con quantizzazione come negli altri plugin.

Il banco di filtri è una STFT (finestra di Hann, passo un quarto della finestra) con maschere che sommano esattamente a 1: con tutte le bande aperte a 0 dB l'uscita è il suono originale, identico, ritardato della latenza. La latenza è di 4096 campioni fino a 50 kHz (85 ms a 48 kHz), 8192 fino a 100 kHz, 16384 oltre; il plugin la dichiara all'host, che la compensa.

Versione interna 0.4 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Bande", ora si chiama "Bands" (cartella `vst/bands`, manuale `../manuali/bands.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Bande.vst3" e "Bande.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Bande/`. Dal 7/12/2026.

Versione interna 0.3 (27/11/2026). In Ableton il plugin si chiama solo "Bands", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Bngm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima.

Rispetto alla 0.2 la 0.3 aggiunge trenta preset in sei gruppi, solo nel menu Preset del plugin (l'host non vede programmi): un preset imposta numero di bande, distribuzione, frequenze, profondità, frequenze a mano e tutte le celle della tabella, e non tocca mix, volume e Avvio. I nomi dei parametri sono al massimo di 14 caratteri e i parametri stanno nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`): un parametro nuovo va sempre in fondo e nessuno si toglie. Con le stesse impostazioni il suono è identico alla 0.2 e uno stato della 0.2 si carica uguale; le automazioni fatte sui parametri della 0.2 vanno rifatte. Verifiche: test del motore (g++ e clang), host VST3 (ordine dei parametri, stato della 0.2 identico byte per byte anche risalvato, nessun programma esposto), pluginval livello 10. Rispetto alla 0.1 la 0.2 cambia solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Bands/`.

Il manuale è in `../manuali/bands.pdf` (sorgente `../manuali/bands.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (effetto, tipo `aufx`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (STFT, maschere delle bande, inviluppi, righe di testo, orologio del pattern sul tempo del suono che esce, Avvio, limitatore).
- `src/PluginProcessor.*`: parametri (nell'ordine dell'interfaccia), righe e frequenze a mano salvate nel progetto, preset, tempo dell'host, latenza.
- `src/Presets.*`: i trenta preset e il menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con il menu dei preset, le bande sull'asse delle frequenze, la tabella delle righe, le corsie dei pattern, promemoria e traduzione dal vivo.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
