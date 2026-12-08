# Terrain: cose da fare

Elenco delle modifiche decise o proposte, da fare una alla volta dopo che ne abbiamo finito di discutere.

## Decise
Nessuna in sospeso.

## Fatte (versione 0.3, 7/12/2026)
- Tutto in inglese: nome del plugin "Terrain" (prima "Terreno"), interfaccia, nomi dei parametri (ParamNames.h in inglese, sempre entro 14 caratteri), preset (con la tabella dei nomi italiani per gli stati salvati), promemoria, traduzione dal vivo, test e manuale. Decimali con il punto. Codice, BUNDLE_ID, identificativi e ordine dei parametri e etichetta dello stato invariati: i progetti salvati si aprono e suonano uguale. Le parole italiane delle righe salvate restano accettate. Chiesto da Gianluca il 7/12/2026.
- Plugin universale per Mac (Apple Silicon e Intel, `CMAKE_OSX_ARCHITECTURES "arm64;x86_64"`) e compilazione automatica su GitHub per Mac, Windows e Linux (`.github/workflows/build.yml`, `ci/build_all.sh`). Chiesto da Gianluca l'8/12/2026. Il suono non cambia.


## Fatte (versione 0.2, 29/11/2026)
- `~` nella riga dei terreni con lo stesso significato che ha in Tape, deciso con Gianluca il 29/11/2026: `N~` vuol dire "ci arrivo scivolando", partendo dal terreno con cui è finito il passo prima (dal terreno del menu quando il pattern parte, dal suono pulito dopo una pausa). Esempio: Tempi `4 4 8`, Terreni `1 3 5~` = un quarto su Onde, un quarto su Creste, poi mezza battuta che scivola da Creste a Rumore. Righe di partenza, preset, promemoria, traduzione, disegno, test, README e manuale aggiornati. Il plugin non era usato in nessun progetto.

## Fatte (versione 0.1, 29/11/2026): specifica della prima versione, discussa con Gianluca il 28-29/11/2026
Le scelte fatte dove la specifica non decideva sono elencate nel README.

Effetto audio, codice `Trgm`, nome in Ableton "Terrain", nella cartella del produttore "Gianluca Mastrantonio", con le regole della regola 8 (identificativi dei parametri legati alla posizione, nuovi parametri solo in fondo, nomi di 14 caratteri al massimo, zip dei sorgenti prima di ogni modifica, archiviazione delle compilazioni, manuale con figure).

### Idea
Il suono non passa attraverso un filtro ma cammina su una superficie. Due coordinate ricavate dal segnale individuano un punto (x, y) e l'uscita è l'altezza del terreno in quel punto. Il timbro dipende quindi dal tocco e dalla nota in modo imprevedibile ma ripetibile.

### Coordinate
- x è il segnale, y è il segnale ritardato di qualche millisecondo, con un controllo del ritardo in millisecondi. In questo modo note diverse esplorano zone diverse del terreno.
- Come opzione y può essere l'inviluppo del segnale (volume medio), che fa scorrere il punto lentamente mentre la nota cresce e muore.

### Terreni
Sei superfici matematiche, ognuna con un solo controllo di forma:
1. Onde: somma di seni in x e y; controllo densità delle onde.
2. Gradini: terrazze a livelli; controllo numero di gradini.
3. Creste: pieghe affilate; controllo affilatura.
4. Spirale: onda che gira attorno al centro; controllo giri.
5. Rumore: superficie irregolare ma liscia, fissa nel tempo e non casuale; controllo scala dei dettagli.
6. Piano inclinato: quasi piatto con una sola collina, colore leggero; controllo altezza della collina.

Due controlli comuni a tutti i terreni, entrambi automatizzabili: rotazione del terreno e spostamento del centro. Il terreno disegnato a mano (per esempio da un'immagine) non entra nella prima versione.

### Rapporto tra suono pulito e terreno
- Uscita = x + Profondità × forma(x, y), dove la forma vale zero al centro ed è piatta lì vicino. In silenzio l'uscita è zero, senza componente continua; le note deboli passano quasi pulite e il terreno morde quando si suona forte; con Profondità a zero il plugin è trasparente.
- Cammino: guadagno in ingresso, decide quanto lontano arriva il punto.
- Compensa livello, acceso di serie: riporta l'uscita al volume dell'ingresso, così Cammino cambia il timbro e non il volume. Spento, più Cammino vuol dire anche più forte.

### Pattern
- Due righe, come in Resonances. Tempi: durate dei passi con la scrittura comune (sedicesimi, frazioni, `t`, `s`, solo i simboli che hanno senso qui). Terreni: il terreno di ogni passo con un numero da 1 a 6; `~` vuol dire arrivarci scivolando invece di cambiare di colpo, come in Tape (corretto nella 0.2: nella 0.1 voleva dire scivolare verso il terreno successivo). Esempio: Tempi `4 4 8`, Terreni `1 3 5~`.
- Numeri e non lettere per i terreni, perché le iniziali (S di Spirale, R di Rumore) entrerebbero in conflitto con la scrittura comune.
- Con il pattern spento resta un solo terreno, scelto da un menu.
- Promemoria e traduzione dal vivo sotto ogni riga, con gli errori spiegati a parole, come negli altri plugin.

### Stereo
Menu con due modi:
- Canali separati, di serie: ogni canale cammina sul terreno con il proprio ritardo. Un controllo "allarga" ruota di poco il terreno di un canale rispetto all'altro, così anche una chitarra mono si apre in stereo.
- Stereo come coordinate: x è il canale sinistro e y il destro, senza ritardo. Il percorso dipende dall'immagine stereo. L'uscita è mono, oppure stereo con la rotazione di "allarga".

### Qualità e latenza
- Sovracampionamento 2×, 4×, 8×, di serie 4×, con filtri a fase minima per avere una latenza praticamente nulla e poter suonare dal vivo.

### Comune agli altri plugin
Mix, Avvio con Quantizza avvio e Riferimento, limitatore di sicurezza a 0 dBFS, menu dei preset solo dentro il plugin (non esposti come programmi), con "Iniziale" per primo e preset utili per chitarra, batteria e seni.

### Disegno
- Mappa quadrata del terreno, con l'altezza a colori (scuro per le valli, chiaro per le creste) e sopra la scia del punto negli ultimi istanti, che si dissolve. La mappa ruota e si sposta con i controlli e si trasforma quando il terreno scivola verso il successivo. Con Stereo come coordinate la scia diventa una figura alla Lissajous.
- Sotto, la riga del pattern come negli altri plugin: passi con la loro durata, numero del terreno, sfumature disegnate come rampe, linea di riproduzione.
