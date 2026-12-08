# Impulses e Response

Due plugin ispirati ai dischi di Alva Noto con Ryuichi Sakamoto, costruiti sullo stesso motore di suoni. Impulses è uno strumento MIDI. Response è un effetto da mettere sulla traccia del piano (o della chitarra), che ascolta gli attacchi e risponde con gli stessi suoni. I manuali sono in `../manuali/impulses.pdf` e `../manuali/response.pdf` (sorgenti `.tex` accanto).

Versione interna 0.6 (7/12/2026). I due plugin sono in inglese: fino al 7/12/2026 si chiamavano "Impulsi" e "Risposta", ora si chiamano "Impulses" e "Response", e sono in inglese anche interfaccia, nomi dei parametri, preset, promemoria, traduzione e manuali (`../manuali/impulses.tex` e `response.tex`). I suoni "rumore" e "raffica" ora si chiamano "noise" e "burst"; nelle sequenze i nomi italiani restano validi. Codici (`Imgm`, `Rsgm`), BUNDLE_ID, identificativi dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce i plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Impulsi" e "Risposta" con `../togli_vecchi.sh`. Le compilazioni fino alla 0.5 sono in `../compilati/Impulsi/` e `../compilati/Risposta/`. Dal 7/12/2026.

Versione interna 0.5 (27/11/2026). Rispetto alla 0.4 cambia una cosa sola: per l'host l'identificativo di ogni parametro è la sua posizione nella lista (`JUCE_FORCE_USE_LEGACY_PARAM_IDS=1` in `CMakeLists.txt`), con il Bypass in fondo, così Ableton mostra i parametri nell'ordine dell'interfaccia. Un parametro nuovo va sempre in fondo alla lista e nessun parametro si toglie (regola 8). Con le stesse impostazioni il suono è identico alla 0.4 e uno stato della 0.4 si apre e suona uguale; le automazioni e le mappature fatte sui parametri della 0.4 vanno rifatte.

La 0.4, rispetto alla 0.3, ha aggiunto:

- trenta preset in sei gruppi (Base, Rock, Sines puri, Click e glitch, Bassi, Raffiche), gli stessi nei due plugin, in `src/common/Presets.cpp`;
- i preset stanno solo nel menu Preset del plugin: all'host non si espone nessun programma, così Ableton non può più rimettere Iniziale da solo; il nome del preset scelto si salva nello stato ma al caricamento non si riapplica;
- applicare un preset avvisa l'host di ogni parametro che cambia, con inizio e fine del gesto;
- nomi dei parametri per l'host al massimo di 14 caratteri (`src/common/ParamNames.h`) e parametri elencati nell'ordine dell'interfaccia.

Con le stesse impostazioni il suono è identico alla 0.3, e uno stato della 0.3 si apre e suona uguale. La 0.3, rispetto alla 0.2, ha cambiato solo i nomi in Ableton, ora senza numero, e i codici. La 0.2, rispetto alla 0.1, ha aggiunto:

- promemoria fisso sotto ogni sequenza e traduzione dal vivo parola per parola, con le parole non valide in rosso e il motivo;
- "s" da sola è una pausa, come negli altri plugin;
- Avvio, Quantizza avvio e Riferimento, come negli altri plugin;
- ping fino a 16 kHz (prima 12 kHz) e digitale fino a 12 kHz (prima 8 kHz), senza alias;
- Saturazione sull'elettronica (a 0 % il suono è quello della 0.1);
- preset: Iniziale e tre preset "rock";
- in Response la quantizzazione ha anche 1/8;
- limitatore di sicurezza in fondo alla catena: l'uscita non supera mai 0 dBFS.

Con le impostazioni di partenza la 0.2 suona come la 0.1.

## Versioni

In Ableton i due plugin si chiamano "Impulses" e "Response", senza numero, nella cartella del produttore Gianluca Mastrantonio. Nomi, file (`Impulses.vst3`, `Response.vst3` e i `.component`), codici (`Imgm` e `Rsgm`, produttore `Gmst`) e identificativi restano fissi: ogni compilazione sostituisce quella installata e tutti i progetti usano l'ultima. La versione interna si scrive in `CMakeLists.txt`, nelle righe `IMPULSI_VERSION_MAJOR` e `IMPULSI_VERSION_MINOR`, cresce a ogni modifica e si vede in piccolo nell'interfaccia, con la data di compilazione. Per tornare a una compilazione precedente si ricopiano i suoi `.vst3` e `.component` da `vst/compilati/Impulses/` e `vst/compilati/Response/` nelle cartelle dei plugin del Mac.

Le versioni 0.1 e 0.2 erano plugin separati ("Impulses 0.1", "Impulses 0.2" e così via): `vst/togli_vecchi.sh` li sposta nel Cestino.

## Compilare e installare sul Mac

Una volta sola servono gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi dal Terminale, in questa cartella:

```
./build.sh
```

La prima volta scarica JUCE e ci mette qualche minuto. La cartella di compilazione sta in `~/Library/Caches/Impulses`, fuori da Dropbox. I due plugin vengono installati in `~/Library/Audio/Plug-Ins` come VST3 e come Audio Unit, al posto della compilazione precedente, alla fine `auval` valida i due Audio Unit e `../archivia.sh` copia plugin e sorgenti in `../compilati/Impulses/<versione>_<data-ora>/` e `../compilati/Response/<versione>_<data-ora>/`. `./build.sh test` compila ed esegue i test dei motori.

## Struttura

- `src/sounds/`: motore dei sei suoni, sequenza, traduzione e casualità (`SoundEngine.*`), saturazione e limitatore (`Output.*`), Avvio (`Avvio.h`), senza dipendenze da JUCE.
- `src/risposta/Detector.*`: riconoscimento degli attacchi e dell'altezza, senza JUCE; `Quantize.h`: quantizzazione alla griglia.
- `src/common/`: parametri comuni (`SoundParams.*`), nomi per l'host (`ParamNames.h`), preset e menu dei preset (`Presets.*`), sequenze salvate nel progetto, tabella dei suoni e traduzione dal vivo nell'interfaccia.
- `src/impulsi/`, `src/risposta/`: i due plugin.
- `tests/`: test dei suoni e del riconoscimento su un piano sintetico (`synth_piano.h`); `test_uscita.cpp` per le novità della 0.2.

## Verifiche fatte prima della consegna della 0.2 (su Linux)

- Test dei motori: tutti passati con g++ e clang, compresi i nuovi (pausa "s", traduzione, eventi silenziosi dell'Avvio, digitale e ping senza alias, saturazione, limitatore, Avvio).
- Confronto con il motore della 0.1: con gli stessi valori l'uscita è identica campione per campione (casualità 0, 40 e 100 %, a 44.1, 48 e 96 kHz), salvo il digitale sopra 4 kHz, che è la parte cambiata.
- pluginval (Tracktion), compilato dai sorgenti, al livello di severità 10 sui due VST3, compreso il validatore VST3 di Steinberg: tutti passati.
- Host di prova con 0.1 e 0.2 caricati insieme: identificativi diversi, tutte le prove della 0.1 ripetute sulla 0.2, uscita identica alla 0.1 con le impostazioni di partenza, Avvio (1/16, 1 battuta, nessuna; brano e avvio; spento), limitatore, preset, intervalli nuovi, quantizzazione 1/8.

## Verifiche fatte prima della consegna della 0.5 (su Linux)

- Test dei motori: tutti passati (i motori non sono cambiati).
- Host di prova VST3, comando `ordine`: nella 0.5 i ParamID sono 0, 1, 2, … nell'ordine della lista, il Bypass è l'ultimo, e i nomi seguono l'ordine dell'interfaccia (45 parametri in Impulses, 49 in Response, Bypass compreso); la stessa prova sulla 0.4 dà errore, come deve.
- Uno stato della 0.4, aperto nella 0.4, nella 0.5 e risalvato dalla 0.5, suona identico campione per campione, con sei automazioni applicate per nome; con i valori di partenza l'uscita è identica.
- Preset: avvisi all'host dentro un gesto, nome ripristinato, preset non riapplicato: tutto come nella 0.4.
- pluginval al livello 10 sui due VST3, compreso il validatore VST3 di Steinberg: tutti passati.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Test dei motori: tutti passati con g++ e clang.
- Host di prova VST3 con la 0.3 e la 0.4: il problema del programma riprodotto sulla 0.3 (l'host rimanda il programma 0 e il preset torna Iniziale); la 0.4 non espone programmi; i ParamID sono gli stessi della 0.3, salvo il parametro "Program" che non c'è piu'; uno stato della 0.3, aperto nella 0.3, nella 0.4 e risalvato dalla 0.4, suona identico campione per campione, con sei automazioni applicate per ParamID; con i valori di partenza l'uscita è identica.
- Preset: ogni parametro che cambia viene comunicato all'host dentro un gesto; il nome si ripristina, il preset non si riapplica, uno stato della 0.3 mostra il nome del suo preset; tutte le sequenze dei preset sono valide; ogni preset suonato e misurato (picco, rms, spettro) in Impulses e in Response.
- pluginval al livello 10 sui due VST3, compreso il validatore VST3 di Steinberg: tutti passati.
