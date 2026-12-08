# Fragments: cose da fare

Elenco delle modifiche decise o proposte, da fare una alla volta dopo che ne abbiamo finito di discutere.

## Decise
Nessuna in sospeso.

## Fatte (versione 0.6, 7/12/2026)
- Tutto in inglese: nome del plugin "Fragments" (prima "Frammenti"), interfaccia, nomi dei parametri (ParamNames.h in inglese, sempre entro 14 caratteri), preset (con la tabella dei nomi italiani per gli stati salvati), promemoria, traduzione dal vivo, test e manuale. Decimali con il punto. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato invariati: i progetti salvati si aprono e suonano uguale. Le parole italiane delle righe salvate restano accettate. Chiesto da Gianluca il 7/12/2026.
- Plugin universale per Mac (Apple Silicon e Intel, `CMAKE_OSX_ARCHITECTURES "arm64;x86_64"`) e compilazione automatica su GitHub per Mac, Windows e Linux (`.github/workflows/build.yml`, `ci/build_all.sh`). Chiesto da Gianluca l'8/12/2026. Il suono non cambia. Per compilare su Windows: `std::ptrdiff_t` al posto di `ssize_t`.


## Fatte (versione 0.5, 29/11/2026)
- Limitatore di sicurezza in fondo alla catena, uguale a quello degli altri plugin: attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS, mai sopra 0 dBFS. Sotto -1 dBFS il suono resta identico campione per campione.

## Proposte, da discutere
Nessuna.
