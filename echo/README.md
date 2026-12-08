# Echo

Echo a nastro con tre testine di lettura, da suonare con poche manopole. La testina 1 legge dopo il Tempo, la 2 dopo il doppio, la 3 dopo il triplo. Il Tempo si scrive in millisecondi oppure in sedicesimi, sincronizzato al brano. Ogni testina si accende da sola e le combinazioni danno ritmi diversi. Il nastro ha wow e flutter, una saturazione dentro il giro di retroazione e un tono che scurisce a ogni ripetizione. La retroazione arriva al 120%: sopra il 100% il suono gira da solo e resta tenuto da un limitatore morbido, senza mai esplodere, e si calma appena si torna sotto il 100%. Una riga facoltativa di tempi e testine cambia le testine accese nel tempo. In fondo ci sono mix, volume e un limitatore di sicurezza che non lascia mai superare 0 dBFS. Avvio con quantizzazione come negli altri plugin.

Versione interna 0.4 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Eco", ora si chiama "Echo" (cartella `vst/echo`, manuale `../manuali/echo.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Eco.vst3" e "Eco.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Eco/`. Dal 7/12/2026.

Versione interna 0.3 (27/11/2026). In Ableton il plugin si chiama solo "Echo", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Ecgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima.

Rispetto alla 0.2 la 0.3 aggiunge trentadue preset in sei gruppi, solo nel menu Preset del plugin (l'host non vede programmi): un preset imposta tempo, testine, retroazione, wow e flutter, casualità, saturazione, tono e le due righe, e non tocca mix, volume e Avvio. I nomi dei parametri sono al massimo di 14 caratteri (Tempo in /16, Quant. avvio) e i parametri stanno nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`): un parametro nuovo va sempre in fondo e nessuno si toglie. Con le stesse impostazioni il suono è identico alla 0.2 e uno stato della 0.2 si carica uguale; le automazioni fatte sui parametri della 0.2 vanno rifatte. Verifiche: test del motore (g++ e clang), programma di prova (nomi, avvisi all'host, stato, livelli dei preset su chitarra, voce, batteria e seno con ingresso a -9 dBFS e mix di partenza: nessuno sopra -3 dBFS), host VST3 (ordine dei parametri, stato della 0.2 identico byte per byte anche risalvato, nessun programma esposto), pluginval livello 10. Rispetto alla 0.1 la 0.2 cambia solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Echo/`.

Il manuale è in `../manuali/echo.pdf` (sorgente `../manuali/echo.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

La prima volta scarica JUCE e ci mette qualche minuto. I file di compilazione stanno in `~/Library/Caches/Echo`, fuori da Dropbox. Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (effetto, tipo `aufx`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (nastro, testine, wow e flutter, saturazione, tono, limitatore del nastro, righe di testo, orologio del brano, Avvio, limitatore di sicurezza).
- `src/PluginProcessor.*`: parametri (nell'ordine dell'interfaccia), righe salvate nel progetto, preset, tempo dell'host.
- `src/Presets.*`: i trentadue preset e il menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con il menu dei preset, il nastro e le testine, la retroazione, le righe con promemoria e traduzione dal vivo, la riga delle testine nel tempo.
- `tests/test_engine.cpp`: test numerici del motore.
- `demo/`: esempi audio su chitarra, voce e batteria sintetiche.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).

## Verifiche fatte prima della consegna della 0.1 (su Linux)

- Test del motore: tutti passati. Ritardi delle testine al campione esatto in ms e in sedicesimi, rampa di tempo senza scalini, decadimento della retroazione come atteso, autooscillazione limitata e stabile, wow e flutter con la profondità misurata, armoniche della saturazione al livello calcolato, tono che scurisce di eco in eco, riga delle testine al campione esatto, slapback, Avvio, limitatore, valori non finiti, stress a 44,1, 96 e 192 kHz.
- pluginval (Tracktion), compilato dai sorgenti, al livello di severità 10 sul VST3, compreso il validatore VST3 di Steinberg: tutti passati.
- Host di prova: ritardi attraverso il VST3 a trasporto in moto e fermo, riga delle testine dallo stato, Avvio spento, autooscillazione, limitatore, salvataggio e ripristino dello stato, 44,1/48/96 kHz con blocchi da 1 a 1024 campioni e parametri casuali.
