# Arpeggio: cose da fare

## Fatte (versione 0.5, 7/12/2026)
- Tutto in inglese: interfaccia, nomi dei parametri (ParamNames.h in inglese, sempre entro 14 caratteri), preset (con la tabella dei nomi italiani per gli stati salvati), promemoria, traduzione dal vivo, test e manuale. Decimali con il punto. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato invariati: i progetti salvati si aprono e suonano uguale. Le parole italiane delle righe salvate restano accettate. Chiesto da Gianluca il 7/12/2026.
- Plugin universale per Mac (Apple Silicon e Intel, `CMAKE_OSX_ARCHITECTURES "arm64;x86_64"`) e compilazione automatica su GitHub per Mac, Windows e Linux (`.github/workflows/build.yml`, `ci/build_all.sh`). Chiesto da Gianluca l'8/12/2026. Il suono non cambia.


## Fatte (versione 0.2)
- Altri stili nel modo ordine: converge (dall'esterno al centro), diverge (dal centro all'esterno), converge e diverge, come suonate (ordine di pressione), accordo intero a ogni passo, casuali (ogni passo, senza ripetere la nota precedente, una volta sola e poi fisso), con il solito controllo di casualità da 0 a 100%.
- Offset: sposta la nota di partenza di un certo numero di passi, un valore per riga nel modo per nota e uno nel modo ordine.
- Groove: swing regolabile sugli ottavi o sui sedicesimi.
- Ripartenza, come opzione accanto a "girano sempre": "riparte con la nota" (il pattern ricomincia a ogni nota nuova) e "riparte ogni N" (a un intervallo scelto).
- Ripetizioni: quante volte gira il pattern, infinito come valore predefinito; con 1 o 2 si imita una pennata.
- Trasposizione a ogni giro: distanza in semitoni o in gradi della scala e numero di passi, in salita o in discesa.
- Velocity che si muove verso un valore: tempo di decadimento, valore di arrivo, opzione per ripartire quando riparte il pattern.
