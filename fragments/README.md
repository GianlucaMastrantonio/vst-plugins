# Fragments

Strumento MIDI che taglia un suono, pensato per la voce, in un massimo di 64 slice. Ogni slice ha il suo tasto e si legge avanti o indietro, trasposto in semitoni e centesimi, anche mantenendo la voce (formanti ferme, con PSOLA). Dentro lo slice si può scegliere una porzione da ripetere in tre versi, per una durata scritta in sedicesimi e sincronizzata al brano (fine "a colpo") oppure finché il tasto è premuto, anche con il pedale di sustain (fine "con la nota"). Gli slice possono sovrapporsi e suonano in polifonia. Il suono si carica trascinandolo sulla finestra o con "carica", e una copia resta nel progetto.

Versione interna 0.6 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Frammenti", ora si chiama "Fragments" (cartella `vst/fragments`, manuale `../manuali/fragments.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Frammenti.vst3" e "Frammenti.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Frammenti/`. Dal 7/12/2026.

Versione interna 0.5 (29/11/2026). In Ableton il plugin si chiama solo "Fragments", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Frgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.4 la 0.5 aggiunge in fondo alla catena il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Parametri e identificativi non cambiano. La 0.2 ha cambiato il nome in Ableton, ora senza numero, e il codice. La 0.3 ha aggiunto la colonna "fine" (a colpo o con la nota) e il pedale di sustain.

La 0.4 aggiunge trentaquattro preset in sette gruppi, solo nel menu Preset del plugin (l'host non vede programmi). Fragments ha un solo parametro, il Volume, quindi un preset lavora sulla tabella degli slice e non tocca mai il suono caricato né il Volume: i sei gruppi dei modi di suonare tengono tasto, inizio e fine di ogni slice e riscrivono il resto (verso, trasposizione, voce, porzione, ripete, durata, giro, fine, se riparte, volume, attacco, rilascio, alcuni in giro da uno slice all'altro); il gruppo "Nuova divisione (riscrive gli slice)" divide il suono in parti uguali o agli attacchi. Ogni preset si annulla con "annulla"; il nome si salva nello stato e non si riapplica al caricamento; l'host viene avvisato che lo stato è cambiato. Il Volume ha l'identificativo uguale alla posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`): Volume 0, Bypass 1; un parametro nuovo va sempre in fondo e nessuno si toglie. Con le stesse impostazioni il suono è identico alla 0.3 e uno stato della 0.3 si carica uguale; un'automazione del Volume fatta sulla 0.3 va rifatta. Verifiche: test del motore (g++ e clang), programma di prova (nomi, avvisi all'host, stato, livelli dei preset su chitarra, voce e batteria caricate a -9 dBFS e suonate da una clip a crome: nessun preset sopra -4 dBFS), host VST3 (ordine dei parametri, stato della 0.3 identico byte per byte anche risalvato, nessun programma esposto), pluginval livello 10. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Fragments/`.

Il manuale è in `../manuali/fragments.pdf` (sorgente `../manuali/fragments.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (strumento, tipo `aumu`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Verifiche fatte prima della consegna della 0.5 (su Linux)

- Host VST3 di prova: parametri e identificativi uguali alla versione precedente, con un suono di prova in FLAC e sei slice a +9 dB aggiunti agli stati.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.5, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 48 casi. Negli altri 24 la versione precedente superava -1 dBFS (fino a +5,91 dBFS) e la 0.5 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (slice, lettura avanti e indietro, porzioni ripetute, voci, PSOLA, proposta automatica degli slice, lettura dei numeri scritti nella tabella).
- `src/PluginProcessor.*`: suono caricato, tabella degli slice, preset, stato salvato nel progetto con la copia del suono (FLAC 24 bit) e il nome del preset, MIDI e tempo dell'host.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/Presets.*`: i trentaquattro preset e il menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: finestra con il menu dei preset, forma d'onda, barre degli slice e tabella.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
