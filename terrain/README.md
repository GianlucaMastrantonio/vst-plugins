# Terrain

Effetto audio: il suono cammina su una superficie. Il segnale e la sua versione ritardata di qualche millisecondo (oppure il suo inviluppo, oppure il canale destro) sono le due coordinate di un punto, e l'uscita è il suono pulito più l'altezza del terreno sotto il punto: `uscita = g x + Profondità × 0,5 × forma(u, v)`. La forma vale zero al centro ed è piatta lì vicino, quindi in silenzio l'uscita è zero e le note deboli passano quasi pulite, mentre quelle forti fanno mordere il terreno. Sei terreni matematici (Onde, Gradini, Creste, Spirale, Rumore, Piano inclinato), ognuno con un controllo di forma, più rotazione e spostamento comuni. Cammino è il guadagno delle coordinate, Compensa livello riporta l'uscita al volume dell'ingresso. Due modi stereo (canali separati con Allarga, oppure sinistro e destro come coordinate). Pattern a due righe: tempi (`4 4 8`, con frazioni, terzine e `s` per una pausa in cui passa il suono pulito) e terreni (`1 3 5~`, numeri da 1 a 6, `~` per arrivarci scivolando dal terreno di prima, come in Tape). Sovracampionamento 2×, 4× o 8× con filtri a fase minima, latenza di pochi campioni dichiarata all'host. Avvio con quantizzazione, limitatore di sicurezza e menu dei preset come negli altri plugin.

Versione interna 0.3 (7/12/2026). Il plugin è in inglese: fino al 7/12/2026 si chiamava "Terreno", ora si chiama "Terrain" (cartella `vst/terrain`, manuale `../manuali/terrain.tex`), e sono in inglese anche interfaccia, nomi dei parametri in Ableton, preset, promemoria, traduzione dal vivo e manuale. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato restano quelli di prima, quindi Ableton riconosce il plugin e i progetti salvati si aprono e suonano uguale; i nomi italiani dei preset salvati vengono mostrati in inglese. I decimali si scrivono con il punto. Prima di installare la nuova versione si tolgono i vecchi "Terreno.vst3" e "Terreno.component" con `../togli_vecchi.sh`. Le compilazioni fino alla versione precedente sono in `../compilati/Terreno/`. Dal 7/12/2026.

Versione interna 0.2 (29/11/2026). In Ableton il plugin si chiama solo "Terrain", nella cartella del produttore Gianluca Mastrantonio, con il codice fisso `Trgm`: ogni compilazione sostituisce quella installata e i progetti usano sempre l'ultima. Le compilazioni, con versione, data e sorgenti, vanno in `../compilati/Terrain/`. La specifica decisa con Gianluca è in `DA_FARE.md`.

Il manuale è in `../manuali/terrain.pdf` (sorgente `../manuali/terrain.tex`, con le mappe delle figure in `../manuali/terreno.dat`).

## Scelte fatte dove la specifica non decideva

- Scale: `u = 4 g x` (con Cammino a 0 dB una chitarra a -12 dBFS arriva a circa un'unità dal centro), forma moltiplicata per 0,5 (Profondità 100% aggiunge al massimo mezzo fondo scala), zona quasi pulita con la finestra `r² / (r² + 0,3²)`, Spostamento 1 = due unità, mappa da -2,5 a 2,5. La forma è misurata rispetto all'altezza sotto il centro, così il terreno spostato non dà un livello costante.
- Un controllo di forma per ogni terreno (sei parametri), non uno solo condiviso: quando il pattern cambia terreno, ognuno tiene la sua forma. Gradini va da 2 a 24 gradini con lo spigolo smussato sul 20% del gradino, contro l'aliasing; Spirale da 0,3 a 4 giri per unità.
- Pattern acceso o spento con il parametro Pattern (di partenza spento, con le righe `4 4 8` e `1 3 5~` già pronte). Con il pattern spento suona il terreno del menu Terrain.
- `s` nei tempi è una pausa del terreno: passa il suono pulito (non il silenzio). La riga dei terreni avanza di uno a ogni passo che non è una pausa, come le velocità in Tape; le due righe possono avere lunghezze diverse.
- `~` (prima o dopo il numero) ha il significato che ha in Tape (dalla 0.2): il passo ci arriva scivolando, in modo lineare per tutta la sua durata, partendo dal terreno con cui è finito il passo prima. Un passo finisce sempre sul suo terreno. Per il primo passo il terreno di prima è l'ultimo della riga, ma quando il pattern parte (accensione del pattern o di Avvio, primo blocco dopo il caricamento) è il terreno del menu, come in Tape dove all'inizio la velocità di prima vale 1. Dopo una pausa si parte dal suono pulito, come in Tape dopo un passo fermo si riparte da 0. Dopo un salto di posizione si parte dai terreni che stavano suonando. I cambi senza `~` sfumano nel tempo di Dissolvenza (0-50 ms, di partenza 3 ms; a 0 il taglio è netto); anche la pausa entra ed esce con la Dissolvenza. Un cambio dal menu Terrain, con il pattern spento, sfuma in almeno 5 ms.
- Inviluppo: attacco 5 ms, rilascio 150 ms, poi moltiplicato per Cammino come il segnale.
- Ritardo da 0,05 a 20 ms (di partenza 1 ms), letto con interpolazione di Hermite sul segnale sovracampionato e levigato in 50 ms, quindi si muove senza clic.
- Allarga da 0° a 90°: il terreno del canale sinistro ruota di metà dell'angolo in un verso, quello del destro nell'altro.
- Coordinate: la forma è la stessa nei due canali e ogni canale tiene il proprio suono pulito; con una traccia mono si torna ai canali separati.
- Compensa livello: potenze medie su 300 ms, guadagno levigato in 250 ms, fermo quando l'ingresso è sotto -60 dBFS (niente pompaggi nelle code), tra -24 e +12 dB. In più un parametro Volume (-24..+12 dB) come in Distortions.
- Filtri: IIR polifase a semibanda (come hiir), 100 dB di attenuazione, bande di transizione 0,04, 0,25 e 0,35 per i tre stadi. La latenza dichiarata è il ritardo di fase a 1 kHz arrotondato (a 48 kHz: 3 campioni a 2×, 5 a 4×, 5 a 8×), e il suono pulito è ritardato degli stessi campioni: con Profondità 0 l'uscita è l'ingresso ritardato, identico bit per bit.
- Valori di partenza: Profondità 70%, Cammino 0 dB, forme 40/30/50/40/40/60%, Qualità 4×, Mix 100%, compensazione accesa.
- Avvio spento e attesa dell'avvio: passa il suono pulito; l'effetto entra ed esce in 5 ms (o nella Dissolvenza, se più lunga).
- Preset: non toccano Qualità, Mix, Compensa livello, Volume, Avvio, Quantizza avvio e Riferimento.
- Categoria VST3 `Fx Distortion`, codice `Trgm`, identificativo `it.mastrantonio.plugin.terreno`.

## Versioni

- 0.2 (29/11/2026): `~` nella riga dei terreni come in Tape, cioè "ci arrivo scivolando dal terreno di prima" (nella 0.1 era "parto da qui e scivolo verso il terreno seguente"). Righe di partenza `1 3 5~`; preset Sfumature lente (menu su Spirale, così il giro parte già scivolando) e Tre tre due (tempi `3 3 1 1`, terreni `2 3 4 2~`) aggiornati per dare lo stesso risultato musicale. Promemoria, traduzione dal vivo e rampe del disegno seguono il verso nuovo. Parametri e identificativi invariati; le righe salvate con la 0.1 si leggono ancora, ma una `~` scivola nel verso nuovo.
- 0.1 (29/11/2026): prima versione.

## Verifiche fatte su Linux (0.2)

- Test del motore compilati con g++ e clang, 120 controlli, tutti passati: quelli della 0.1 più la scivolata nel verso nuovo (un quarto Onde, un quarto Creste, poi Creste che scivola a Rumore, metà esatta a metà passo e arrivo su Rumore; partenza dal terreno del menu e, al giro dopo, dall'ultimo passo; partenza dal suono pulito dopo una pausa).
- Programma di prova sui preset: passato con le righe nuove.
- Host VST3: 25 parametri con gli stessi identificativi e nomi della 0.1, nessun programma esposto.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test passati).

## Verifiche fatte su Linux (0.1)

- Test del motore (`tests/test_engine.cpp`) compilati con g++ e clang, 110 controlli: righe e traduzioni, altezze dei terreni finite e tra -1 e 1, filtri (guadagno piatto entro 0,01 dB fino a 20 kHz, immagine a 33 kHz a -121 dB), silenzio esatto con tutti i terreni e modi, trasparenza bit per bit con Profondità 0, nessuna componente continua, aliasing (sinusoide a 1 kHz e -12 dBFS a 4×: sotto -65 dB per tutti i terreni sotto i 18 kHz), valori finiti e mai sopra 0 dBFS con ingresso a +6 dBFS e valori non finiti, uscita identica con blocchi da 1, 7, 64 e 1024 campioni a 44,1, 48 e 96 kHz, inizi dei passi e sfumature del pattern, pausa e Avvio spento con suono pulito esatto, cambi di terreno senza salti, compensazione (volume entro 0,5 dB, guadagno fermo su un suono costante, meno di 0,03 dB ogni 5 ms su note pizzicate), stereo.
- Programma di prova sui preset: nessun programma esposto, ogni cambio dentro un gesto, righe valide, Iniziale rimette i valori di partenza, comandi della traccia non toccati, nome del preset salvato e non riapplicato, livelli su chitarra, batteria, seno e voce a -9 dBFS di picco (volume medio uguale all'ingresso, picchi fino a -1 dBFS, fermati dal limitatore).
- Host VST3: 25 parametri con identificativi 0-24 nell'ordine dell'interfaccia, nomi entro 14 caratteri, stati casuali con uscita ripetibile.
- pluginval al livello 10 e validatore VST3 di Steinberg (47 test passati).
- Consumo: a 48 kHz in stereo circa 2,5-4,7% di un core a 4× e 4,5-7,7% a 8×.

## Compilare e installare sul Mac

Servono una volta sola gli strumenti da riga di comando di Xcode (`xcode-select --install`) e CMake (`brew install cmake`). Poi, in questa cartella:

```
./build.sh
```

oppure, dalla cartella `vst/`, `./compila_tutti.sh terreno`. Il plugin viene installato in `~/Library/Audio/Plug-Ins` come VST3 e Audio Unit (effetto, tipo `aufx`), viene validato con `auval` e una copia (plugin e sorgenti) viene archiviata in `../compilati/`. `./build.sh test` compila ed esegue i test del motore.

## Struttura

- `src/Engine.h`, `src/Engine.cpp`: motore audio, senza JUCE (righe di testo, terreni, filtri di sovracampionamento, ritardo e inviluppo, pattern, compensazione, Avvio, limitatore).
- `src/PluginProcessor.*`: parametri, stato salvato nel progetto, tempo dell'host, latenza.
- `src/Presets.*`: i preset del menu; `src/ParamNames.h`: nomi dei parametri al massimo di 14 caratteri, uguale negli altri plugin più l'abbreviazione di "affilatura".
- `src/PluginEditor.*`: interfaccia con la mappa del terreno e la scia, promemoria e traduzione dal vivo delle righe, pattern.
- `tests/test_engine.cpp`: test numerici del motore.
- `CMakeLists.txt`, `build.sh`: compilazione (JUCE 9.0.6, licenza Starter; SDK VST3 sotto licenza MIT).
