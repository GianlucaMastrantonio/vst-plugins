# Resonances

Effetto audio: un banco di risonatori molto intonati che fa suonare qualunque cosa entri (batteria, rumore, respiro, chitarra) sulle note scritte. Due righe indipendenti si ripetono per conto loro e scivolano l'una sull'altra: i tempi (`4 4 2 2 4`, con frazioni, terzine e `s` per un passo muto) e le note (`La2 Do3+Mi3+La3 ~Sol2`, nomi italiani o inglesi, accordi fino a 4 note con `+`, `~` per arrivare scivolando dalla nota prima). Due tipi di risonanza: corda, con armoniche intere, e campana, con modi inarmonici. Si regolano decadimento, brillantezza, ingresso, cosa succede al cambio di nota (lascia suonare o smorza), scivolata, livello dell'originale e della risonanza. Avvio con quantizzazione come negli altri plugin. Latenza zero.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Risonanze", ora si chiama "Resonances" (cartella `vst/resonances`, manuale `../manuali/resonances.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Risonanze.vst3" e "Risonanze.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Risonanze/`. Dal 7/12/2026.

Versione interna 0.4 (29/11/2026). In Ableton il plugin si chiama solo "Resonances", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Rzgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.3 la 0.4 cambia due cose. La prima è che in Ableton i parametri compaiono nell'ordine dell'interfaccia, perché l'identificativo di ogni parametro per l'host ora è la sua posizione nella lista, e i nomi stanno entro 14 caratteri con le abbreviazioni comuni agli altri plugin. Per questo le automazioni e le mappature fatte in Ableton con le versioni precedenti vanno rifatte una volta, mentre i valori salvati nel progetto si caricano come prima. La seconda è che in fondo alla catena c'è il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Rispetto alla 0.2 la 0.3 aggiunge il menu Preset in alto a destra, con dieci preset in cinque gruppi (Base, Rock, Campane, Scivolate, Microsuoni). I preset stanno solo nel menu del plugin e non vengono esposti ad Ableton come programmi. Un preset scrive Tipo, Decadimento, Brillantezza, Al cambio di nota, Scivolata e le due righe, e non tocca Ingresso, Originale, Risonanza, Avvio, Quantizza avvio e Riferimento. Il nome del preset scelto si salva nel progetto ma non viene mai riapplicato da solo. La scritta della latenza si sposta accanto alla versione, per fare posto al menu. Parametri, identificativi e suono non cambiano: un progetto salvato con la 0.2 si apre e suona uguale. Rispetto alla 0.1 la 0.2 cambiava solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Resonances/`.

Il manuale è in `../manuali/resonances.pdf` (sorgente `../manuali/resonances.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (effetto, tipo `aufx`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (righe di testo, corda a guida d'onda, campana modale, voci, pattern, Avvio).
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto, tempo dell'host.
- `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, con le abbreviazioni comuni a tutti i plugin.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con promemoria, traduzione dal vivo delle righe, note di adesso su tastiera e asse delle frequenze, pattern.
- `src/Presets.*`: i preset del menu.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
- `DA_FARE.md`: modifiche decise, fatte e da discutere.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Host VST3 di prova: 11 parametri con identificativi 0, 1, 2 e così via nell'ordine dell'interfaccia, più il Bypass in fondo, tutti i nomi entro 14 caratteri, nessun programma esposto.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.4, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 54 casi. Negli altri 18 la versione precedente superava -1 dBFS (fino a +9,54 dBFS) e la 0.4 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Verifiche fatte prima della consegna della 0.3 (su Linux)

- Test del motore con g++ e clang: tutti passati.
- Programma di prova compilato con i sorgenti: nessun programma esposto all'host, nomi dei preset unici, ogni parametro che un preset cambia arriva all'host dentro un gesto, Ingresso, Originale, Risonanza, Avvio, Quantizza avvio e Riferimento non vengono toccati, ogni elemento delle righe dei preset è valido, Iniziale rimette tutti i valori e le righe di partenza, il nome del preset si salva nello stato e al caricamento non si riapplica. Livelli con chitarra, batteria, seno puro e voce sintetica a -9 dBFS di picco, Ingresso, Originale e Risonanza a 0 dB: nessun preset supera il picco di Iniziale, +2,6 dBFS (originale più risonanza limitata a 1), e nessun valore non finito.
- Host VST3 di prova: stessi parametri della 0.2 nello stesso ordine e con gli stessi identificativi, 17 stati salvati con la 0.2 (valori di partenza, valori casuali, accordi, scivolate e passi muti) danno con la 0.3 un'uscita identica byte per byte.
- pluginval livello 10 (compresi i test dell'interfaccia) e validatore VST3 di Steinberg: tutti passati.
