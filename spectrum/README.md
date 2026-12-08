# Spectrum

Effetto spettrale con quattro sezioni in catena: fotografie a pattern, armoniche più forti, accordo spettrale e stiramento. Il manuale con tutti i parametri è in `../manuali/spectrum.pdf` (sorgente `../manuali/spectrum.tex`).

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Spettro", ora si chiama "Spectrum" (cartella `vst/spectrum`, manuale `../manuali/spectrum.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Spettro.vst3" e "Spettro.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Spettro/`. Dal 7/12/2026.

Versione interna 0.4 (29/11/2026). In Ableton il plugin si chiama solo "Spectrum", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Spgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.3 la 0.4 cambia due cose. La prima è che in Ableton i parametri compaiono nell'ordine dell'interfaccia, perché l'identificativo di ogni parametro per l'host ora è la sua posizione nella lista, e i nomi stanno entro 14 caratteri con le abbreviazioni comuni agli altri plugin. Per questo le automazioni e le mappature fatte in Ableton con le versioni precedenti vanno rifatte una volta, mentre i valori salvati nel progetto si caricano come prima. La seconda è che in fondo alla catena c'è il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Rispetto alla 0.2 la 0.3 aggiunge il menu Preset in alto a destra, con dieci preset in quattro gruppi (Fotografie, Sines, Accordi, Metallo). I preset stanno solo nel menu del plugin e non vengono esposti ad Ableton come programmi. Un preset scrive i parametri e le righe delle quattro sezioni, e non tocca Qualità, Originale, Effetto, Avvio, Quantizza avvio e Riferimento. Il nome del preset scelto si salva nel progetto ma non viene mai riapplicato da solo. Parametri, identificativi e suono non cambiano: un progetto salvato con la 0.2 si apre e suona uguale. Rispetto alla 0.1 la 0.2 cambiava solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Spectrum/`.

## Compilare e installare sul Mac

```
./build.sh
```

Servono gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). La compilazione avviene in `~/Library/Caches/Spectrum`, fuori da Dropbox. Il plugin viene installato come VST3 e AU in `~/Library/Audio/Plug-Ins`, validato con `auval` e archiviato in `vst/compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.*`: motore audio senza JUCE (STFT, le quattro sezioni, griglia delle fotografie, Avvio, lettura e traduzione dei testi).
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto, latenza dichiarata ad Ableton.
- `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, con le abbreviazioni comuni a tutti i plugin.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia.
- `src/Presets.*`: i preset del menu.
- `tests/test_engine.cpp`: test numerici del motore.
- `DA_FARE.md`: modifiche decise, fatte e da discutere.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Host VST3 di prova: 15 parametri con identificativi 0, 1, 2 e così via nell'ordine dell'interfaccia, più il Bypass in fondo, tutti i nomi entro 14 caratteri, nessun programma esposto.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.4, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 36 casi. Negli altri 36 la versione precedente superava -1 dBFS (fino a +9,03 dBFS) e la 0.4 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Verifiche fatte prima della consegna della 0.3 (su Linux)

- Test del motore con g++ e clang: tutti passati.
- Programma di prova compilato con i sorgenti: nessun programma esposto all'host, nomi dei preset unici, ogni parametro che un preset cambia arriva all'host dentro un gesto, Qualità, Originale, Effetto, Avvio, Quantizza avvio e Riferimento non vengono toccati, ogni elemento delle righe dei preset è valido, Iniziale rimette tutti i valori e le righe di partenza, il nome del preset si salva nello stato e al caricamento non si riapplica. Livelli con chitarra, batteria, seno puro e voce sintetica a -9 dBFS di picco, Originale spento ed Effetto a 0 dB: nessun preset supera -4,1 dBFS e nessun valore non finito.
- Host VST3 di prova: stessi parametri della 0.2 nello stesso ordine e con gli stessi identificativi, 17 stati salvati con la 0.2 (valori di partenza, valori casuali, tempi con terzine e passi saltati, accordi diversi) danno con la 0.3 un'uscita identica byte per byte.
- pluginval livello 10 (compresi i test dell'interfaccia) e validatore VST3 di Steinberg: tutti passati.

## Verifiche fatte prima della consegna della 0.1 (su Linux)

- Test del motore: tutti passati.
- Host di prova sul VST3: ricostruzione identica, fotografie, latenza aggiornata al cambio di qualità, stato, 18 combinazioni di frequenza e blocco.
- pluginval (Tracktion) al livello 10, compreso il validatore VST3 di Steinberg: passato.
