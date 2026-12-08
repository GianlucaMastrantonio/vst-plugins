# Sines

Strumento MIDI additivo: ogni nota è un gruppo di seni puri, scritti in una riga come armoniche (`1 2 3 5`) o come intervalli (`0 12 19`), ognuno con il suo volume. Larghezza stereo senza panorama (sinistra e destra stonate di pochi decimi di hertz), attacco da istantaneo a lento con click d'attacco, "quasi puro" che aggiunge seconda e terza armonica ai seni gravi, sub una o due ottave sotto, pulsazione di volume scritta come sequenza di tempi e accenti, sincronizzata al brano. Polifonico, con portamento in mono. I seni si fermano a 16 kHz, senza aliasing.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Seni", ora si chiama "Sines" (cartella `vst/sines`, manuale `../manuali/sines.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Seni.vst3" e "Seni.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Seni/`. Dal 7/12/2026.

Versione interna 0.4 (29/11/2026). In Ableton il plugin si chiama solo "Sines", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Sngm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.2 la 0.3 cambia due cose. La prima è che in Ableton i parametri compaiono nell'ordine dell'interfaccia, perché l'identificativo di ogni parametro per l'host ora è la sua posizione nella lista, e i nomi stanno entro 14 caratteri con le abbreviazioni comuni agli altri plugin. Per questo le automazioni e le mappature fatte in Ableton con le versioni precedenti vanno rifatte una volta, mentre i valori salvati nel progetto si caricano come prima. La seconda è che in fondo alla catena c'è il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. La 0.2, rispetto alla 0.1, cambiava solo il nome in Ableton, ora senza numero, e il codice. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Sines/`.

Il manuale è in `../manuali/sines.pdf` (sorgente `../manuali/sines.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (strumento, tipo `aumu`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Versione 0.4 (29/11/2026)

I preset non vengono più presentati ad Ableton come programmi: restano solo nel menu del plugin, come negli altri plugin, e in Ableton sparisce il parametro Program (`getNumPrograms()` = 1, nome del programma uguale al nome del plugin perché il validatore VST3 lo vuole non vuoto). Ogni parametro che un preset cambia arriva all'host dentro un gesto. Il nome del preset scelto si salva nello stato (proprietà `preset`) e si rivede nel menu, ma non si riapplica; gli stati fino alla 0.3, che salvavano il numero di programma (`program`), mostrano il preset corrispondente. Gli altri parametri, i loro identificativi e il suono non cambiano.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Host VST3: gli stessi 21 parametri con gli stessi identificativi e nomi della 0.3, più il Bypass in fondo; nessun programma esposto, il parametro Program non c'è più.
- Nove stati salvati con la 0.3 (quello di partenza e otto con valori casuali) ricaricati nella 0.4, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi su 72 con uscita identica campione per campione.
- Test del motore compilati con g++ e clang: passati (il motore non è cambiato).
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.

## Verifiche fatte prima della consegna della 0.3 (su Linux)

- Host VST3 di prova: 21 parametri con identificativi 0, 1, 2 e così via nell'ordine dell'interfaccia, più il Bypass e il Program in fondo, tutti i nomi entro 14 caratteri. Sines espone ancora ad Ableton i suoi 5 preset come programmi, vedi DA_FARE.md.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.3, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 56 casi. Negli altri 16 la versione precedente superava -1 dBFS (fino a +5,50 dBFS) e la 0.3 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (righe di testo, voci, seni, inviluppi, sub, pulsazione, Avvio).
- `src/PluginProcessor.*`: parametri, preset, stato salvato nel progetto, MIDI e tempo dell'host.
- `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, con le abbreviazioni comuni a tutti i plugin.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con promemoria, traduzione dal vivo delle righe, disegno dei seni e della pulsazione.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
