# Burst: cose da fare

Elenco delle modifiche decise o proposte, da fare una alla volta dopo che ne abbiamo finito di discutere.

## Decise
Nessuna in sospeso.

## Fatte (versione 0.8, 7/12/2026)
- Tutto in inglese: nome del plugin "Burst" (prima "Raffica"), interfaccia, nomi dei parametri (ParamNames.h in inglese, sempre entro 14 caratteri), preset (con la tabella dei nomi italiani per gli stati salvati), promemoria, traduzione dal vivo, test e manuale. Decimali con il punto. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato invariati: i progetti salvati si aprono e suonano uguale. Le parole italiane delle righe salvate restano accettate. Chiesto da Gianluca il 7/12/2026.
- Plugin universale per Mac (Apple Silicon e Intel, `CMAKE_OSX_ARCHITECTURES "arm64;x86_64"`) e compilazione automatica su GitHub per Mac, Windows e Linux (`.github/workflows/build.yml`, `ci/build_all.sh`). Chiesto da Gianluca l'8/12/2026. Il suono non cambia.


## Fatte (versione 0.7, 29/11/2026)
- Parametri in Ableton nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione nella lista (JUCE_FORCE_USE_LEGACY_PARAM_IDS), e nomi entro 14 caratteri con le abbreviazioni comuni (ParamNames.h). Automazioni e mappature fatte con le versioni precedenti vanno rifatte una volta, mentre i valori salvati nel progetto si caricano come prima. Approvato da Gianluca perché i plugin non sono ancora usati in nessun progetto.

## Fatte (versione 0.6, 28/11/2026)
- Menu Preset in alto a destra, come negli altri plugin: undici preset in quattro gruppi, solo nel menu del plugin e non esposti ad Ableton come programmi. Un preset scrive cattura, raffica, pattern e dissolvenza e non tocca Mix, Avvio, Quantizza avvio e Riferimento. Il nome del preset si salva nel progetto e non si riapplica da solo. Suono e parametri dei progetti salvati non cambiano.

## Fatte (versione 0.4, 26/11/2026)
- Promemoria fisso sotto il pattern: numeri = sedicesimi, 1/2 frazioni, t terzina, r al contrario, s silenzio.
- Traduzione dal vivo del pattern, parola per parola, mentre si scrive: per esempio "fetta 1⅓/16 in terzina", "silenzio 2/16". Le parole che il plugin ignora sono in rosso con il motivo a parole ("'2q': lettera 'q' non riconosciuta, usa t, r o s in fondo al numero").
- Avvio, automatizzabile, con "quantizza avvio" (nessuna, 1/16, 1 battuta; di serie 1/16) e "riferimento" (brano, avvio; di serie brano). Avvio di serie acceso. Con Avvio spento non ci sono catture, la raffica in corso si spegne con una dissolvenza (almeno 10 ms) e passa il segnale pulito, anche nel modo Gate. Con riferimento avvio la griglia di Interval e Offset riparte dal momento dell'attivazione (e dalla partenza del trasporto o da un salto di posizione).
- Somme e durate sempre come numero misto seguito da "/16": "somma 6½/16 su 16/16", mai "13/2".
- Limitatore di sicurezza in fondo alla catena, come in Vowels e Bands: mai sopra 0 dBFS, trasparente sotto -1 dBFS.
- Versione 0.4: nome "Burst 0.4", file "Burst 0_4", codice `Rf04`, BUNDLE_ID con la versione; tolta la riga JUCE_DISPLAY_SPLASH_SCREEN dal CMakeLists.

## Fatte (25/11/2026, versione 0.3)
- Fette al contrario con il suffisso `r`: `Nr` rilegge al contrario la registrazione dal punto di cattura, combinabile con terzine e frazioni (`2tr`, `2rt`, `1/2r`). Si rovescia solo ciò che è già registrato: se la fetta è più lunga, mantiene la sua durata, suona al contrario il materiale disponibile e poi tace, con avviso sotto il pattern e fetta rossa nel disegno. La `r` sulla prima fetta viene ignorata e segnalata. Nel disegno le fette al contrario sono tratteggiate con una freccia verso sinistra. Nel modo Curva il reverse non c'è.
- Fette di silenzio con il suffisso `s`: `Ns` occupa N sedicesimi senza suono (silenzio in Insert e Gate, solo il brano in Mix), combinabile con terzine e frazioni (`2ts`, `1/2s`); con `r` vale il silenzio. Permesso anche sulla prima fetta, con la registrazione che continua. Nel disegno le fette di silenzio sono vuote e scure, e contano nella somma.
- Ogni versione è un plugin distinto installato accanto alle precedenti: nome "Burst 0.3", file "Burst 0_3", codice `Rf03` e BUNDLE_ID con la versione, tutti ricavati da `project(VERSION)` nel CMakeLists; `build.sh` installa senza toccare le versioni vecchie e lancia `auval` sul codice della versione.

## Fatte (25/11/2026, versione 0.2, confluita nella 0.3)
- Rinominare Gate in "Lunghezza totale", con identificativo `totalLength`.
- Riga informativa sotto Interval, aggiornata dal metro di Ableton, per esempio "metro 3/4 · Interval = 8/16 · 1 battuta = 12/16".
- Cambi di velocità (BPM) durante una raffica: calcolare le fette in posizione musicale invece che in campioni, così seguono anche le rampe di tempo.
- Cambi di metro: contare le catture in battute dall'inizio della battuta comunicato da Ableton, invece che dall'inizio del brano, così restano allineate dopo un cambio di metro.
- Contatore sotto il pattern, per esempio "somma 8/16 su 16/16": verde quando la somma è uguale alla lunghezza totale o la divide esattamente, arancione negli altri casi.
- Selettore "a fine pattern" con due scelte. "Ripeti" è il comportamento attuale. "Segnale normale" suona il pattern una volta sola e poi, fino alla lunghezza totale, si comporta come a raffica finita: torna il brano in Insert e in Mix, silenzio nel modo Gate. Se la somma supera la lunghezza totale, il pattern viene tagliato in entrambi i casi.
- Disegno durante la riproduzione: durante la raffica si accende la fetta che suona e scorre un cursore; fra una raffica e l'altra il disegno si spegne e una scritta dice quanto manca alla prossima cattura. Con fette molto corte l'illuminazione può saltare qualche fetta (aggiornamento circa 30 volte al secondo).
- Terzine nel pattern con il suffisso `t`: `Nt` vale N sedicesimi in terzina, cioè N × 2/3 (`1t` terzina di sedicesimi, `2t` di crome, `4t` di semiminime). Le frazioni come `4/3` restano valide.
- Il contatore mostra la somma come frazione quando non è intera, per esempio "somma 16/3 su 16/16".
- Interruttore "mostra riproduzione" nell'angolo del disegno, per spegnere fetta illuminata, cursore e conto alla rovescia. Salvato nel progetto Ableton, non automatizzabile.
- Manuali dei plugin in `vst/manuali/`, un file per plugin (`raffica.md`), scritti per la versione con le modifiche di questo elenco. Il README rimanda al manuale per i parametri. Aggiunto `vst/manuali/` all'indice e alla regola 8 di `regole-di-lavoro.md`.

## Proposte, da discutere
- Disegno della raffica: scurire la parte tagliata dalla cattura successiva quando la lunghezza totale supera Interval.
