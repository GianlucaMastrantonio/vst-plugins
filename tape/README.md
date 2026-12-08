# Tape

Effetto audio: un nastro che cambia velocità a ogni passo di un pattern, con l'altezza che segue la velocità come in un registratore vero. Due righe indipendenti si ripetono per conto loro e scivolano l'una sull'altra: i tempi (`4 2 2 4 4`, con frazioni, terzine e `s` per un passo a nastro fermo) e le velocità (`1 0~ 1~ 2 0.5r`: 1 normale, 0,5 un'ottava sotto, 2 un'ottava sopra, 0 fermo, valori in mezzo fino a 4, `r` al contrario, `~` per arrivarci scivolando, quindi `0~` è una frenata e `1~` una ripartenza). A ogni passo il nastro torna al presente, quindi non accumula ritardo: sotto 1 resta indietro, sopra 1 legge il passato e arriva al presente alla fine del passo. Modo Insert o Mix, scivolata, scivolata minima, dissolvenza ai cambi di passo, anti-aliasing, livello del nastro. Avvio con quantizzazione come negli altri plugin. Latenza zero.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Nastro", ora si chiama "Tape" (cartella `vst/tape`, manuale `../manuali/tape.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Nastro.vst3" e "Nastro.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Nastro/`. Dal 7/12/2026.

Versione interna 0.4 (29/11/2026). In Ableton il plugin si chiama solo "Tape", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Nsgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Rispetto alla 0.3 la 0.4 aggiunge in fondo alla catena il limitatore di sicurezza comune a tutti i plugin (attacco istantaneo, rilascio di 100 ms, soglia a -1 dBFS), così l'uscita non supera mai 0 dBFS. Sotto -1 dBFS il suono resta identico a prima, campione per campione. Parametri e identificativi non cambiano. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Tape/`.

Novità della 0.3, con le stesse impostazioni il suono è identico alla 0.2 e un progetto salvato si apre e suona uguale:
- 32 preset in sette gruppi (Base, Frenate e ripartenze, Altezze, Rock, Al contrario, Pulsazioni e tagli, Tape storto), solo nel menu Preset in alto a destra: all'host non si espone nessun programma. Un preset scrive le due righe, Scivolata, Scivolata minima e Dissolvenza; non tocca Modo, Anti-aliasing, Livello nastro e Avvio. Il nome del preset si salva nello stato e non viene mai riapplicato da solo.
- Nomi dei parametri in Ableton al massimo di 14 caratteri (Scivolata min., Quant. avvio).
- Identificativo di ogni parametro uguale alla sua posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`), con i parametri nell'ordine dell'interfaccia: un parametro nuovo andrà sempre in fondo, nessuno verrà tolto. Automazioni e mappature fatte in Ableton sulla 0.2 vanno rifatte una volta.

Verifiche fatte su Linux: test del motore con g++ e clang; programma di prova (nomi, avvisi all'host dentro i gesti, stato, righe dei preset valide, livelli con ingresso a -9 dBFS: nessun preset sopra -8,6 dBFS, doppioni: coppia più vicina 4,8 dB); host VST3 (nessun programma esposto, ordine dei ParamID, stato della 0.2 con uscita identica byte per byte nella 0.3); pluginval livello 10 con il validatore VST3 di Steinberg.

Rispetto alla 0.1 la 0.2 cambiava solo il nome in Ableton, ora senza numero, e il codice.

Il manuale è in `../manuali/tape.pdf` (sorgente `../manuali/tape.tex`).

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (effetto, tipo `aufx`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Host VST3 di prova: parametri e identificativi uguali alla versione precedente.
- Nove stati salvati con la versione precedente (quello di partenza e otto con valori casuali) ricaricati nella 0.4, con chitarra, batteria, seno puro e voce sintetici a -9 e a +6 dBFS di picco: 72 casi. Uscita identica byte per byte in 36 casi. Negli altri 36 la versione precedente superava -1 dBFS (fino a +6,06 dBFS) e la 0.4 è uguale fino al primo campione sopra soglia, poi il limitatore la tiene a -1 dBFS, mai sopra 0 dBFS.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test) passati.
- Il motore non è cambiato, quindi i suoi test numerici sono quelli della versione precedente.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (righe di testo, nastro circolare di 20 s, lettori con dissolvenza incrociata, lettura Hermite fino a velocità 1 e sinc a banda limitata sopra 1, pattern, Avvio).
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto, tempo dell'host.
- `src/SafetyLimiter.h`: limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin.
- `src/Presets.*`: i preset del menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia con promemoria, traduzione dal vivo delle righe, curva della velocità nel tempo con il passo corrente e ritardo della lettura rispetto al presente, pattern.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
