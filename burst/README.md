# Burst

Effetto di ripetizione ispirato a Beat Repeat di Ableton, ma deterministico e con le fette della raffica di lunghezza variabile, decise da un pattern scritto a mano oppure da una curva. Come funziona e cosa fa ogni parametro è spiegato nel manuale, in `../manuali/burst.pdf` (sorgente `burst.tex`).

Versione interna 0.8 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Raffica", ora si chiama "Burst" (cartella `vst/burst`, manuale `../manuali/burst.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Raffica.vst3" e "Raffica.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Raffica/`. Dal 7/12/2026.

Versione interna 0.7 (29/11/2026). In Ableton il plugin si chiama solo "Burst", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Rfgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.6 la 0.7 cambia una cosa sola: in Ableton i parametri compaiono nell'ordine dell'interfaccia, perché l'identificativo di ogni parametro per l'host ora è la sua posizione nella lista, e i nomi stanno entro 14 caratteri con le abbreviazioni comuni agli altri plugin. Per questo le automazioni e le mappature fatte in Ableton con le versioni precedenti vanno rifatte una volta, mentre i valori salvati nel progetto si caricano come prima. Il suono non cambia. Rispetto alla 0.5 la 0.6 aggiunge il menu Preset in alto a destra, con undici preset in quattro gruppi (Base, Rock, Al contrario e pause, Microsuoni). I preset stanno solo nel menu del plugin e non vengono esposti ad Ableton come programmi. Un preset scrive Interval, Offset, Lunghezza totale, Burst, A fine pattern, il pattern, Prima fetta, Ultima fetta, Forma e Dissolvenza, e non tocca Mix, Avvio, Quantizza avvio e Riferimento. Il nome del preset scelto si salva nel progetto ma non viene mai riapplicato da solo. Parametri, identificativi e suono non cambiano: un progetto salvato con la 0.5 si apre e suona uguale. Rispetto alla 0.4 la 0.5 cambiava solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Burst/`.

## Compilare e installare sul Mac

Una volta sola servono gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi dal Terminale, in questa cartella:

```
./build.sh
```

La prima volta scarica JUCE e ci mette qualche minuto. Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e come Audio Unit. In Ableton serve che i plug-in VST3 di sistema siano attivi (Impostazioni > Plug-in), poi il plugin compare come "Burst", al posto della compilazione precedente.

Alla fine `build.sh` lancia `auval`, il validatore degli Audio Unit di macOS, sul codice del plugin (`aufx Rfgm Gmst`) e scrive se la validazione è riuscita; il log completo è in `~/Library/Caches/Burst/`. Poi copia la compilazione, con i sorgenti, in `vst/compilati/Burst/<versione>_<data-ora>/` con `../archivia.sh`. `./build.sh test` compila ed esegue i test del motore.

## Versioni

In Ableton il plugin si chiama "Burst", senza numero. Nome, file (`Burst.vst3`, `Burst.component`), codice (`Rfgm`, produttore `Gmst`) e identificativo restano fissi: ogni compilazione sostituisce quella installata e tutti i progetti usano l'ultima. La versione interna si scrive in `project()` nel `CMakeLists.txt`, cresce a ogni modifica e si vede in piccolo nell'interfaccia, con la data di compilazione. Per tornare a una compilazione precedente si ricopiano il suo `.vst3` e il suo `.component` da `vst/compilati/Burst/` nelle cartelle dei plugin del Mac.

Le versioni fino alla 0.4 erano plugin separati ("Burst 0.3", "Burst 0.4" e il primo "Burst" con codice `Rffc`): `vst/togli_vecchi.sh` li sposta nel Cestino.

## Verifiche fatte prima della consegna della 0.7 (su Linux)

- Host VST3 di prova: 13 parametri con identificativi 0, 1, 2 e così via nell'ordine dell'interfaccia, più il Bypass in fondo, tutti i nomi entro 14 caratteri, nessun programma esposto.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.7, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in tutti i 72.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Verifiche fatte prima della consegna della 0.6 (su Linux)

- Test del motore con g++ e clang: tutti passati.
- Programma di prova compilato con i sorgenti: nessun programma esposto all'host, nomi dei preset unici, ogni parametro che un preset cambia arriva all'host dentro un gesto, Mix, Avvio, Quantizza avvio e Riferimento non vengono toccati, ogni pattern dei preset è valido parola per parola, Iniziale rimette tutti i valori e il pattern di partenza, il nome del preset si salva nello stato e al caricamento non si riapplica. Livelli con chitarra, batteria, seno puro e voce sintetica a -9 dBFS di picco: nessun preset supera -9,0 dBFS e nessun valore non finito.
- Host VST3 di prova: stessi parametri della 0.5 nello stesso ordine e con gli stessi identificativi, 17 stati salvati con la 0.5 (valori di partenza, valori casuali e pattern con terzine, fette al contrario e di silenzio) danno con la 0.6 un'uscita identica byte per byte.
- pluginval livello 10 (compresi i test dell'interfaccia) e validatore VST3 di Steinberg: tutti passati.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Test del motore: tutti quelli della 0.3 (pattern suonato una volta sola, rampa di tempo durante la raffica, cambio di metro con allineamento alle battute, terzine, fette al contrario e di silenzio con lettura esatta e click), più quelli nuovi della 0.4: somma come numero misto ("6½"), traduzione del pattern parola per parola con gli errori (e accordo con quello che il plugin tiene davvero), Avvio spento (niente catture e segnale pulito nei tre modi di mix, anche spegnendolo durante una raffica), Avvio acceso con quantizza nessuna, 1/16 e 1 battuta e con riferimento brano e avvio (catture esattamente dove previste, anche con Offset e con Interval in battute, e alla partenza del trasporto), limitatore di sicurezza (identico bit per bit sotto -1 dBFS, mai sopra 0 dBFS, canali collegati, ritorno a 1 dopo il rilascio, valori non finiti azzerati).
- pluginval (Tracktion), compilato dai sorgenti, al livello di severità 10 sul VST3, compreso il validatore VST3 di Steinberg: tutti passati. pluginval non fa girare il trasporto, quindi non provoca raffiche.
- Host di prova con trasporto in movimento: nome "Burst 0.4" e versione 0.4.0 visti dall'host, plugin distinto dalla 0.3 e dalla 0.1 installate accanto (identificativi diversi), lettura esatta dei campioni, salvataggio e ripristino dello stato, cambio di metro da 4/4 a 3/4 passando dal VST3, Avvio spento in Gate con segnale pulito, ingresso a +6 dBFS limitato a -1 dBFS, 44,1/48/96 kHz con blocchi da 1 a 1024 campioni e parametri cambiati durante la riproduzione, senza valori non finiti e mai sopra 0 dBFS.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza dipendenze da JUCE.
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto Ableton, collegamento col tempo e col metro dell'host.
- `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, con le abbreviazioni comuni a tutti i plugin.
- `src/PluginEditor.*`: interfaccia.
- `src/Presets.*`: i preset del menu.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione. JUCE 9.0.6, licenza Starter gratuita; SDK VST3 sotto licenza MIT.
- `DA_FARE.md`: modifiche decise, fatte e da discutere.
