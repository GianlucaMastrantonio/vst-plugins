# Grains

Effetto granulare: registra di continuo gli ultimi 8 secondi e ne risuona frammenti brevi sopra l'originale, nel modo Nuvola (a densità) o nel modo Pattern (tre righe di tempi, altezze e posizioni, con la stessa scrittura di Burst e Returns). La 0.2, rispetto alla 0.1, ha aggiunto il filtro contro l'aliasing sui grani trasposti verso l'alto, il limitatore di sicurezza in uscita, le somme scritte come numeri misti ("6½/16") e traduzione, promemoria e Avvio allineati agli altri plugin. Il manuale completo è in `../manuali/grains.pdf`, con il sorgente `grains.tex`.

## Compilare e installare sul Mac

Una volta sola servono gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi dal Terminale, in questa cartella:

```
./build.sh
```

La prima volta scarica JUCE e ci mette qualche minuto. La cartella di compilazione sta in `~/Library/Caches/Grains`, fuori da Dropbox. Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit con il nome "Grains", al posto della compilazione precedente, e alla fine `auval` valida l'Audio Unit e `../archivia.sh` copia plugin e sorgenti in `vst/compilati/Grains/<versione>_<data-ora>/`. `./build.sh test` compila ed esegue i test del motore.

Versione interna 0.5 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Grani", ora si chiama "Grains" (cartella `vst/grains`, manuale `../manuali/grains.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Grani.vst3" e "Grani.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Grani/`. Dal 7/12/2026.

Versione interna 0.4 (27/11/2026). In Ableton il plugin si chiama solo "Grains", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Grgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Le compilazioni, con versione, data e sorgenti, sono in `../compilati/Grains/`.

Rispetto alla 0.3 la 0.4 aggiunge trentuno preset in sei gruppi (Base, Rock, Nuvole, Click e pulsazioni, Altezze, Al contrario), solo nel menu Preset del plugin (l'host non vede programmi): un preset imposta modo, densità, legato, dimensione, forma, posizione, altezza, direzione, casualità e le tre righe, e non tocca Originale, Grains, Congela e Avvio. I nomi dei parametri sono al massimo di 14 caratteri (cambia solo Quant. avvio) e i parametri stanno nell'ordine dell'interfaccia, con l'identificativo uguale alla posizione (`JUCE_FORCE_USE_LEGACY_PARAM_IDS`): un parametro nuovo va sempre in fondo e nessuno si toglie. Con le stesse impostazioni il suono è identico alla 0.3 e uno stato della 0.3 si carica uguale; le automazioni fatte sui parametri della 0.3 vanno rifatte. Rispetto alla 0.2 la 0.3 cambiava solo il nome in Ableton, ora senza numero, e il codice.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio senza JUCE (buffer, grani, anti-aliasing, modi Nuvola e Pattern, Avvio, lettura e traduzione delle righe, limitatore di sicurezza).
- `src/PluginProcessor.*`: parametri (nell'ordine dell'interfaccia), stato salvato nel progetto, preset, collegamento con il tempo di Ableton.
- `src/Presets.*`: i trentuno preset e il menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale in tutti i plugin.
- `src/PluginEditor.*`: interfaccia, con il menu dei preset, il promemoria dei simboli e la traduzione dal vivo sotto ogni riga.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione. JUCE 9.0.6, licenza Starter gratuita; SDK VST3 sotto licenza MIT.

## Verifiche fatte prima della consegna della 0.2 (su Linux)

- Test del motore: tutti passati, con g++ e con clang. Ai test della 0.1 si aggiungono il formato misto "/16", l'anti-aliasing (misure a +7, +12, +24, +36 e +48 semitoni, banda passante, lettura identica alla 0.1 senza trasposizione verso l'alto, margine dalla testa di scrittura) e il limitatore.
- Host di prova sul VST3: 0.1 e 0.2 caricate insieme con identificativi diversi, partenze dei grani al campione esatto a trasporto in moto e fermo, Avvio, stato, anti-aliasing misurato attraverso il plugin, 18 combinazioni di frequenze e blocchi senza valori non finiti e mai sopra 0 dBFS.
- pluginval (Tracktion), compilato dai sorgenti, al livello di severità 10, compreso il validatore VST3 di Steinberg.

## Verifiche fatte prima della consegna della 0.4 (su Linux)

- Test del motore, che non è cambiato: tutti passati, con g++ e con clang (`-Wall -Wextra -Werror`).
- Programma di prova collegato ai sorgenti: nomi al massimo di 14 caratteri; ogni parametro che un preset cambia arriva all'host dentro un gesto, partendo da tre preset diversi; stato con il nome del preset ripristinato e mai riapplicato, ogni riga di ogni preset accettata, Iniziale che rimette valori e righe di partenza, preset che non toccano i comandi della traccia; livelli di tutti i preset su chitarra, voce, batteria e seno con ingresso a -9 dBFS (il più alto -4,35 dBFS); doppioni (coppia più vicina 3,1 dB); carico del processore (il preset più pesante intorno al 3% di un core).
- Host VST3: nessun programma esposto, identificativi 0, 1, 2 e così via nell'ordine dell'interfaccia con il Bypass in fondo, uno stato della 0.3 suonato da 0.3 e 0.4 con sei automazioni identico byte per byte, anche risalvato dalla 0.4 e anche con i valori di partenza.
- pluginval al livello 10, compreso il validatore VST3 di Steinberg.
