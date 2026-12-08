# Returns

Delay a pattern: l'originale passa sempre intero e le eco arrivano ai tempi scritti nel pattern, in sedicesimi, sincronizzati al tempo di Ableton. Un valore con `r` è un'eco al contrario a pezzi, `t` una terzina, `s` una pausa. Il funzionamento e tutti i parametri sono spiegati nel manuale, `../manuali/returns.pdf` (sorgente `returns.tex`).

La 0.2, rispetto alla 0.1, ha aggiunto la deriva (le eco si spostano piano piano rispetto alla griglia e tornano allineate dopo N battute), il consumo (rumore di nastro e buchi a ogni giro della retroazione), Congela ingresso (il loop gira da solo con la retroazione al 100%), il parametro Avvio con Quantizza avvio e Riferimento, il promemoria e la traduzione dal vivo del pattern, e le somme scritte sempre in sedicesimi con il numero misto (6½/16).

## Versioni

Versione interna 0.6 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Ritorni", ora si chiama "Returns" (cartella `vst/returns`, manuale `../manuali/returns.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Ritorni.vst3" e "Ritorni.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Ritorni/`. Dal 7/12/2026.

Versione interna 0.5 (29/11/2026). In Ableton il plugin si chiama solo "Returns", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Rtgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.4 la 0.5 cambia due cose. La prima è che in Ableton i parametri compaiono nell'ordine dell'interfaccia, perché l'identificativo di ogni parametro per l'host ora è la sua posizione nella lista, e i nomi stanno entro 14 caratteri con le abbreviazioni comuni agli altri plugin. Per questo le automazioni e le mappature fatte in Ableton con le versioni precedenti vanno rifatte una volta, mentre i valori salvati nel progetto si caricano come prima. La seconda è che in fondo alla catena c'è il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Rispetto alla 0.3 la 0.4 aggiunge il menu Preset in alto a destra, con undici preset in cinque gruppi (Base, Al contrario, Rock, Tape, Microsuoni). I preset stanno solo nel menu del plugin e non vengono esposti ad Ableton come programmi. Un preset scrive il pattern, Decadimento, Retroazione, Scurimento, Dissolvenza, Deriva, Ritorno, Consumo, Rumore, Buchi e Casualità, e non tocca Originale, Echo, Congela ingresso, Avvio, Quantizza avvio e Riferimento. Il nome del preset scelto si salva nel progetto ma non viene mai riapplicato da solo. Parametri, identificativi e suono non cambiano: un progetto salvato con la 0.3 si apre e suona uguale. Rispetto alla 0.2 la 0.3 cambiava solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Returns/`. Il numero di versione si cambia in `project()` dentro `CMakeLists.txt` e cresce a ogni modifica.

## Compilare e installare sul Mac

Una volta sola servono gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi dal Terminale, in questa cartella:

```
./build.sh
```

La prima volta scarica JUCE e ci mette qualche minuto. I file di compilazione stanno in `~/Library/Caches/Returns`, fuori da Dropbox. Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e come Audio Unit, e alla fine `auval` controlla l'Audio Unit e scrive se la validazione è riuscita. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza dipendenze da JUCE.
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto, collegamento col tempo dell'host.
- `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, con le abbreviazioni comuni a tutti i plugin.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia e disegno delle eco.
- `src/Presets.*`: i preset del menu.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione. JUCE 9.0.6, licenza Starter gratuita; SDK VST3 sotto licenza MIT.
- `DA_FARE.md`: modifiche decise, fatte e da discutere.

## Verifiche fatte prima della consegna della 0.5 (su Linux)

- Host VST3 di prova: 16 parametri con identificativi 0, 1, 2 e così via nell'ordine dell'interfaccia, più il Bypass in fondo, tutti i nomi entro 14 caratteri, nessun programma esposto.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.5, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 57 casi. Negli altri 15 la versione precedente superava -1 dBFS (fino a +15,09 dBFS) e la 0.5 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Test del motore con g++ e clang: tutti passati.
- Programma di prova compilato con i sorgenti: nessun programma esposto all'host, nomi dei preset unici, ogni parametro che un preset cambia arriva all'host dentro un gesto, Originale, Echo, Congela ingresso, Avvio, Quantizza avvio e Riferimento non vengono toccati, ogni pattern dei preset è valido parola per parola, Iniziale rimette tutti i valori e il pattern di partenza, il nome del preset si salva nello stato e al caricamento non si riapplica. Livelli con chitarra, batteria, seno puro e voce sintetica a -9 dBFS di picco, Originale a 0 dB ed Echo a -6 dB: il picco più alto, -0,6 dBFS, è quello di Iniziale sul seno puro, dove le eco si sommano in fase; con chitarra, batteria e voce nessun preset supera -1,6 dBFS. Nessun valore non finito.
- Host VST3 di prova: stessi parametri della 0.3 nello stesso ordine e con gli stessi identificativi, 17 stati salvati con la 0.3 (valori di partenza, valori casuali e pattern con terzine, eco al contrario e pause) danno con la 0.4 un'uscita identica byte per byte.
- pluginval livello 10 (compresi i test dell'interfaccia) e validatore VST3 di Steinberg: tutti passati.

## Verifiche fatte prima della consegna della 0.2 (su Linux)

- Test del motore: tutti passati (risposta all'impulso al campione esatto, pause, retroazione, scurimento, reverse con ingresso a rampa, click, cambi di tempo, cambio di pattern, loop e stop del trasporto, stress) più quelli nuovi della 0.2 (deriva esatta entro mezzo campione, ritorno senza salti, consumo deterministico, congelamento stabile per 60 giri senza far entrare l'ingresso, Avvio con e senza quantizzazione, traduzione e formato delle somme).
- pluginval (Tracktion), compilato dai sorgenti, al livello di severità 10 sul VST3, compreso il validatore VST3 di Steinberg: tutti passati.
- Host di prova: risposta all'impulso attraverso il VST3 a trasporto in moto e fermo, salvataggio e ripristino dello stato, 44,1/48/96 kHz con blocchi da 1 a 1024 campioni e parametri cambiati durante la riproduzione, senza valori non finiti; congelamento attraverso il VST3 con il loop costante; 0.1 e 0.2 riconosciute come plugin distinti.
