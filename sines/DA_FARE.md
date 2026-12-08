# Sines: cose da fare

Elenco delle modifiche decise o proposte, da fare una alla volta dopo che ne abbiamo finito di discutere.

## Decise
Nessuna in sospeso.

## Fatte (versione 0.5, 7/12/2026)
- Tutto in inglese: nome del plugin "Sines" (prima "Seni"), interfaccia, nomi dei parametri (ParamNames.h in inglese, sempre entro 14 caratteri), preset (con la tabella dei nomi italiani per gli stati salvati), promemoria, traduzione dal vivo, test e manuale. Decimali con il punto. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato invariati: i progetti salvati si aprono e suonano uguale. Le parole italiane delle righe salvate restano accettate. Chiesto da Gianluca il 7/12/2026.
- Plugin universale per Mac (Apple Silicon e Intel, `CMAKE_OSX_ARCHITECTURES "arm64;x86_64"`) e compilazione automatica su GitHub per Mac, Windows e Linux (`.github/workflows/build.yml`, `ci/build_all.sh`). Chiesto da Gianluca l'8/12/2026. Il suono non cambia.


## Fatte (versione 0.4, 29/11/2026)
- Preset solo nel menu del plugin, come negli altri plugin, deciso con Gianluca il 29/11/2026: all'host si presenta un solo programma e in Ableton sparisce il parametro Program. Ogni parametro che un preset cambia arriva all'host dentro un gesto. Il nome del preset si salva nel progetto e si rivede nel menu, ma non si riapplica. Parametri, identificativi e suono dei progetti salvati non cambiano (72 casi su 72 identici).

## Fatte (versione 0.3, 29/11/2026)
- Parametri in Ableton nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione nella lista (JUCE_FORCE_USE_LEGACY_PARAM_IDS), e nomi entro 14 caratteri con le abbreviazioni comuni (ParamNames.h). Automazioni e mappature fatte con le versioni precedenti vanno rifatte una volta; i valori salvati nel progetto si caricano come prima. Approvato da Gianluca perché i plugin non sono ancora usati in nessun progetto.
- Limitatore di sicurezza in fondo alla catena, uguale a quello degli altri plugin: attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS, mai sopra 0 dBFS. Sotto -1 dBFS il suono resta identico campione per campione.

