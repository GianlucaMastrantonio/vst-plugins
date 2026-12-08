// Grani: motore DSP del granulare, indipendente da JUCE.
//
// Il motore registra di continuo gli ultimi 8 secondi dell'ingresso (salvo con il
// congelamento) e ne preleva grani: frammenti brevi con un inviluppo, trasposti per
// ricampionamento, avanti o al contrario, che si sommano all'originale.
//
// Due modi di emissione:
// - Nuvola: un grano ogni 1/densita' secondi, non sincronizzato al brano.
// - Pattern: i grani partono su una griglia musicale scritta come in Raffica
//   ("2 1 1 2r 2s": numeri in sedicesimi, frazioni, t = terzina, r = al contrario,
//   s = pausa). Due righe in piu' danno a ogni grano l'altezza (semitoni) e la
//   posizione (sedicesimi indietro); le tre righe scorrono ciascuna per conto suo.
//
// Grani trasposti verso l'alto (velocita' di lettura sopra 1): la lettura e' filtrata
// contro l'aliasing. Fino a 2x si legge il buffer con un'interpolazione a seno
// cardinale (sinc) con finestra di Kaiser, la cui frequenza di taglio scende con la
// velocita'; oltre si legge una copia del buffer filtrata e dimezzata 1, 2 o 3 volte
// (filtri a mezza banda), cosi' il costo per grano resta limitato. Fino a 1x (grani
// non trasposti o trasposti in giu') la lettura e' quella della 0.1 (Hermite).
// In fondo alla catena, nel plugin, un limitatore di sicurezza (SafetyLimiter).
//
// La griglia del modo Pattern e' contata dall'inizio del brano. L'indice del grano
// nelle righe delle altezze e delle posizioni dipende solo dalla posizione nel brano,
// quindi lo stesso punto del brano da' sempre lo stesso grano.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace grani
{

constexpr int    maxChannels  = 2;
constexpr int    maxSteps     = 32;     // valori per riga
constexpr int    maxGrains    = 64;     // grani contemporanei
constexpr double bufferSeconds = 8.0;
constexpr double minValue16   = 0.125;  // 1/128 di nota
constexpr double maxValue16   = 16.0;
constexpr double maxSum16     = 64.0;
constexpr double maxPitchSt   = 36.0;   // per valore della riga, piu' l'altezza globale
constexpr double maxPos16     = 64.0;   // posizione massima di un valore della riga
constexpr int    viewBins     = 400;    // risoluzione del disegno del buffer
constexpr int    aaLevels     = 3;      // copie dimezzate per l'anti-aliasing (velocita' fino a 16x)
constexpr int    aaHalfWidth  = 12;     // semilarghezza della sinc, in campioni d'uscita
constexpr double aaCutoff     = 0.48;   // taglio della sinc, in cicli per campione d'uscita
constexpr int    hbTaps       = 63;     // filtro a mezza banda delle copie dimezzate
constexpr double limThreshDb  = -1.0;   // limitatore di sicurezza: soglia
constexpr double limReleaseS  = 0.1;    // limitatore di sicurezza: rilascio

enum class Mode      { cloud = 0, pattern = 1 };
enum class Shape     { soft = 0, sharp = 1 };
enum class Direction { forward = 0, reverse = 1 };
enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

struct Step
{
    double len16   = 4.0;
    bool   reverse = false;
    bool   rest    = false;
};

struct TimeLine
{
    std::array<Step, maxSteps> steps {};
    int size = 0;
};

struct ValueLine
{
    std::array<double, maxSteps> values {};
    int size = 0;
};

struct Lines
{
    TimeLine  times;
    ValueLine pitches;    // semitoni
    ValueLine positions;  // sedicesimi indietro
};

// "2 1 1 2r 2s", "1/2r 4", "2tr": come in Raffica e Ritorni. Valori limitati a
// [minValue16, maxValue16], somma troncata a maxSum16. False se non resta niente.
bool parseTimes (const std::string& text, TimeLine& out);
// "0 7 12 -5", "+3.5": semitoni con decimali, limitati a [-maxPitchSt, maxPitchSt].
bool parsePitches (const std::string& text, ValueLine& out);
// "0 4 8", "1/2", "2t": sedicesimi indietro, limitati a [0, maxPos16].
bool parsePositions (const std::string& text, ValueLine& out);

// Cosa il plugin capisce di ogni parola di una riga, per la traduzione dal vivo
// sotto i campi di testo. ok = false: parola ignorata, con il motivo in 'what'.
struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};
std::vector<TokenInfo> describeTimes (const std::string& text);
std::vector<TokenInfo> describePitches (const std::string& text);
std::vector<TokenInfo> describePositions (const std::string& text);

double timesSum16 (const TimeLine& t);
int    grainsPerTimeCycle (const TimeLine& t);   // valori che non sono pause
// Grani dopo cui le tre righe tornano tutte allineate (mcm); 0 se non ci sono grani.
long long fullCycleGrains (const Lines& l);
// Sedicesimi come testo: numero intero o misto, con le frazioni scritte come
// simboli: "8", "6½", "5⅓", "⅔" (senza "/16", da aggiungere dopo). Solo se manca il
// simbolo: "6 1/12". Valori non esatti: due decimali con la virgola.
std::string formatSixteenths (double v16);

struct Params
{
    Mode      mode       = Mode::pattern;
    double    density    = 20.0;   // grani al secondo (Nuvola)
    double    sizeMs     = 80.0;   // 5 .. 500
    bool      legato     = false;  // Pattern: ogni grano dura fino al passo successivo
    Shape     shape      = Shape::soft;
    double    positionMs = 0.0;    // quanto indietro, in ms (si somma alla riga)
    double    pitchSt    = 0.0;    // trasposizione globale (si somma alla riga)
    Direction direction  = Direction::forward;
    double    randomness = 0.0;    // 0 .. 1
    bool      freeze     = false;
    double    dryGain    = 1.0;
    double    wetGain    = 0.7;
    // Avvio: spento = nessun grano nuovo (quelli in corso finiscono da soli).
    // All'accensione si riparte, agganciati alla suddivisione scelta.
    bool       run        = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool       refStart   = false;   // false: tempi dall'inizio del brano; true: dall'accensione
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;
    double bpm     = 120.0;
    double barQ    = 4.0;   // durata della battuta in quarti (dal metro)
};

// Un grano appena partito (per i test).
struct SpawnInfo
{
    int    sample;      // campione nel blocco
    double delay;       // campioni dietro la testa di scrittura (inizio della lettura)
    double rate;        // velocita' di lettura (con segno: negativa = al contrario)
    int    length;      // durata in campioni
};

// Limitatore di sicurezza in fondo alla catena: attacco istantaneo, rilascio di
// 100 ms, canali collegati. Sotto la soglia (-1 dBFS) il guadagno resta 1 e il suono
// non cambia; l'uscita non supera mai 0 dBFS. Valori non finiti diventano zero.
class SafetyLimiter
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* const* io, int numChannels, int numSamples);
    double minGain() const { return gMin; }   // guadagno piu' basso dall'ultimo reset

private:
    double thr = 0.891, rel = 0.0, g = 1.0, gMin = 1.0;
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();

    // Nel thread audio, senza allocare.
    void setLines (const Lines& l) { lines = l; ++linesVersion; }

    void process (float* const* io, int numChannels, int numSamples,
                  const Params& p, const Transport& t);

    // Per i test.
    const std::vector<SpawnInfo>& lastSpawns() const { return spawns; }
    int64_t written() const { return writeCount; }
    int activeGrains() const;
    int droppedGrains() const { return dropped; }
    bool isRunning() const { return running; }
    // Per i test: false = lettura della 0.1 anche in trasposizione verso l'alto.
    void setAntiAliasing (bool on) { antiAlias = on; }
    // Campioni di margine dalla testa di scrittura per un grano a velocita' |rate|.
    static double aaMargin (double absRate);

    // Per il disegno (letti dal thread dell'interfaccia).
    float viewPeak (int bin) const { return peaks[(size_t) bin].load (std::memory_order_relaxed); }
    int   viewHead() const { return peakHead.load (std::memory_order_relaxed); }
    // Avvio, per l'interfaccia: acceso e partito, oppure in attesa del punto agganciato.
    bool  viewRunning() const { return uiRunning.load (std::memory_order_relaxed); }
    bool  viewPending() const { return uiPending.load (std::memory_order_relaxed); }
    // Posizione di lettura di ogni grano attivo, in secondi dietro la testa (< 0 = inattivo).
    float viewGrain (int i) const { return grainView[(size_t) i].load (std::memory_order_relaxed); }

private:
    struct Grain
    {
        bool    active = false;
        double  start  = 0.0;   // posizione assoluta (in campioni scritti) da cui si legge
        double  rate   = 1.0;   // con segno
        int     length = 0;
        int     age    = 0;
        int     pre    = 0;     // campioni di attesa prima di partire (casualita' sui tempi)
        double  delay  = 0.0;   // campioni dietro la testa al momento della partenza
        bool    reverse = false;
        int     fadeIn = 0, fadeOut = 0;  // per forma tagliente e legato
        bool    hann   = true;
        double  gain   = 1.0;
        int     level  = -1;    // -1: Hermite; 0..aaLevels: lettura filtrata su quella copia
        double  lrate  = 1.0;   // |velocita'| sulla copia (fra 1 e 2)
    };

    double nextRandom();      // [0, 1)
    double randomSigned() { return 2.0 * nextRandom() - 1.0; }
    void spawn (const Params& p, int sampleInBlock, double delaySamples, double pitchSt,
                bool reverse, int length, int fadeIn, int fadeOut, bool hann, double gain, int pre);
    void spawnPattern (const Params& p, int n, int64_t stepGlobal, double spq);
    void spawnCloud (const Params& p, int n);
    float readAt (int ch, double absPos) const;
    // Lettura filtrata (sinc) di tutti i canali nella posizione absPos (campioni del buffer
    // originale) dalla copia 'level', con velocita' 'lrate' su quella copia.
    void readFiltered (int level, double absPos, double lrate, int numChannels, double* out) const;
    void writeLevels (int64_t n);   // dopo la scrittura del campione n nel buffer originale

    double sr = 48000.0;
    int channels = 2;
    int size = 0;                 // lunghezza utile del buffer circolare
    int cap = 0;                  // lunghezza fisica (size piu' un margine per la sinc)
    int64_t writeCount = 0;       // campioni scritti dall'inizio (fermo col congelamento)
    std::array<std::vector<float>, maxChannels> buf;
    std::array<Grain, maxGrains> grains;

    // Anti-aliasing: copie dimezzate (indice 1..aaLevels; la 0 e' buf), tabella della sinc.
    bool antiAlias = true;
    std::array<std::array<std::vector<float>, maxChannels>, aaLevels + 1> lev;
    std::array<int, aaLevels + 1> levCap {};
    std::vector<double> hb;        // coefficienti del filtro a mezza banda (hbTaps)
    std::vector<float> sincTab;    // sinc con finestra, da 0 a aaHalfWidth
    Lines lines;

    // Orologio musicale (quarti): segue l'host a trasporto in moto, altrimenti
    // avanza da solo con il BPM comunicato.
    double clockQ = 0.0;
    bool   clockValid = false;
    bool   wasPlaying = false;
    int64_t prevStep = 0;
    bool   stepsValid = false;
    unsigned linesVersion = 0, seenVersion = ~0u;

    // Avvio.
    bool   running = true;      // i grani possono partire
    bool   pendingStart = false;
    double startAtQ = 0.0;      // punto (in quarti) in cui l'accensione diventa effettiva
    double originQ = 0.0;       // origine della griglia con Riferimento = avvio
    bool   originByStart = false;

    double cloudCountdown = 0.0;  // campioni al prossimo grano (Nuvola)
    uint64_t rng = 0;

    std::vector<SpawnInfo> spawns;
    int dropped = 0;

    // Disegno.
    std::array<std::atomic<float>, viewBins> peaks {};
    std::atomic<int> peakHead { 0 };
    std::atomic<bool> uiRunning { true }, uiPending { false };
    float binMax = 0.0f;
    int   binCount = 0, binLen = 1;
    std::array<std::atomic<float>, maxGrains> grainView {};
};

} // namespace grani
