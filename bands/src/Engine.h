// Bande: motore dell'effetto, indipendente da JUCE.
//
// Il suono si divide in 8 o 16 bande strette. Ogni banda ha una riga di tempi (in
// sedicesimi, t terzina, s pausa) che si ripete per conto suo: a ogni passo che non e'
// una pausa la banda si apre con un attacco e si richiude con un rilascio. Le righe
// hanno lunghezze diverse, cosi' le bande formano una poliritmia.
//
// Il banco di filtri e' una STFT con finestra di Hann in analisi e in sintesi e passo
// N/4. Ogni banda prende lo spettro moltiplicato per la sua maschera; le maschere sono
// una partizione dell'unita' (sommano a 1 su ogni frequenza), con transizioni a coseno
// in scala logaritmica. Le bande escono nel dominio del tempo e il guadagno del pattern
// si applica campione per campione: con tutte le bande aperte a 0 dB la somma e' il
// suono originale ritardato di N campioni (la latenza dichiarata all'host).

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace bande
{

constexpr int    maxBands    = 16;
constexpr int    maxSteps    = 64;
constexpr int    maxChannels = 2;
constexpr double minValue16  = 0.125;
constexpr double maxValue16  = 64.0;
constexpr double runFadeMs   = 10.0;   // rampa lineare di Avvio
constexpr double minAttackMs = 0.5;    // attacco piu' corto (contro i clic)
constexpr double maxAttackMs = 2000.0;
constexpr double minReleaseMs = 1.0;
constexpr double maxReleaseMs = 10000.0;
constexpr double minVolDb    = -60.0;
constexpr double maxVolDb    = 12.0;
constexpr double limThreshDb = -1.0;   // limitatore di sicurezza: soglia
constexpr double limReleaseS = 0.1;    // limitatore di sicurezza: rilascio
constexpr double minHz       = 20.0;

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

// ------------------------------------------------------------- righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s pausa.
// Una riga vuota e' valida (size 0): la banda resta sempre aperta.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);
int nonRestCount (const TimeLine& t);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// Celle di una banda. Restituiscono false con il motivo in why.
// Attacco: ms da 0,5 a 2000. Rilascio: ms da 1 a 10000 (valori fuori: limitati, con nota).
bool parseAttack (const std::string& text, double& ms, std::string& why);
bool parseRelease (const std::string& text, double& ms, std::string& why);
// Volume: dB da -60 a +12, oppure "muta" (o "-inf"): la banda tace.
bool parseVolume (const std::string& text, double& db, bool& mute, std::string& why);

// Frequenze a mano: centri delle bande in Hz, in ordine crescente ("60 120 1.5k").
// Devono essere esattamente `bands` (se bands > 0), fra 20 Hz e 0,45 * sr, a un semitono l'una dall'altra.
bool parseCenters (const std::string& text, int bands, double sr, std::vector<double>& out, std::string& why);
std::vector<TokenInfo> describeCenters (const std::string& text, double sr);

// numero breve con la virgola: "2", "0,5", "12,5"
std::string formatNumber (double v, int decimals = 2);

// --------------------------------------------------------------- banco

// Lunghezza della finestra per la frequenza di campionamento: 4096 fino a 50 kHz,
// 8192 fino a 100 kHz, 16384 oltre. La latenza e' uguale a questo numero.
int fftSizeFor (double sr);

// Disposizione delle bande: bordi interni e larghezze delle transizioni.
struct Layout
{
    int bands = 8;
    bool manual = false;                       // true se valgono le frequenze a mano
    std::array<double, maxBands + 1> edge {};  // edge[0] ed edge[bands]: bordi nominali esterni
    std::array<double, maxBands + 1> tw {};    // tw[j], j = 1..bands-1: transizione in ottave
    std::array<double, maxBands> center {};    // centro geometrico (per il disegno)
};

// Uniforme in ottave fra fmin e fmax (fmax almeno 2 * fmin, al massimo 0,45 * sr).
// Con centri a mano validi (tanti quante le bande) usa quelli: i bordi sono le medie
// geometriche dei centri vicini. La banda 0 scende fino a 0 Hz, l'ultima sale fino a sr/2.
Layout computeLayout (int bands, double fmin, double fmax, const std::vector<double>* centers, double sr, int fftN);
// Peso della banda k alla frequenza f (fra 0 e 1; la somma sulle bande e' 1).
double bandWeight (const Layout& l, int k, double f);

// ------------------------------------------------------------------ parametri

struct BandRow
{
    TimeLine times;                // size 0: sempre aperta
    double attackMs = 2.0;
    double releaseMs = 200.0;
    double volDb = 0.0;
    bool mute = false;
};
using Rows = std::array<BandRow, maxBands>;

struct Params
{
    int    bands = 8;           // 8 o 16
    bool   manual = false;      // frequenze a mano
    double fmin = 60.0, fmax = 16000.0;
    double depth = 1.0;         // 0..1: banda chiusa = 1 - depth
    double mix = 1.0;           // 0..1
    double outGain = 1.0;       // lineare
    bool   run = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool   refStart = false;
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;
    double bpm     = 120.0;
    double barQ    = 4.0;
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setRows (const Rows& r);
    // Centri a mano (vuoto: nessuno valido). Vale solo con Params::manual.
    void setCenters (const std::vector<double>& c);
    int latencySamples() const { return fftN; }
    int fftSize() const { return fftN; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const Layout& currentLayout() const { return layout; }
    double limiterMinGain() const { return limMinG; }
    bool isRunning() const { return running; }
    // aperture (attacchi) dell'ultimo blocco: banda e campione
    struct Hit { int band, sample; };
    const std::vector<Hit>& lastHits() const { return hits; }
    double envelope (int band) const { return env[(size_t) band]; }
    // segnale della banda k (canale c) all'ultimo campione elaborato, prima del guadagno
    double lastBandSample (int c, int k) const { return lastBand[(size_t) c][(size_t) k]; }
    // Isolamento: se >= 0, l'uscita bagnata e' solo la banda indicata (per i test).
    void soloForTest (int band) { solo = band; }
    // scarto massimo fra la somma delle bande (senza guadagni) e l'ingresso ritardato
    double reconErrorForTest() const { return reconErr; }

    // Per il disegno.
    double viewOpen (int k) const { return vOpen[(size_t) k].load (std::memory_order_relaxed); }
    int viewStep (int k) const { return vStep[(size_t) k].load (std::memory_order_relaxed); }
    double viewQ() const { return vQ.load (std::memory_order_relaxed); }
    double viewOrigin() const { return vOrigin.load (std::memory_order_relaxed); }
    bool viewRunning() const { return vRun.load (std::memory_order_relaxed); }

private:
    struct RowClock
    {
        int idx = 0;
        double startQ = 0.0, lenQ = 1.0;
        bool valid = false;
    };
    struct Channel
    {
        std::vector<double> in;                              // ultimi N campioni (circolare)
        std::array<std::vector<double>, maxBands> acc;       // sovrapposizione (circolare, N)
        std::array<std::vector<double>, maxBands> ready;     // passo pronto (hop)
    };

    void buildWindow();
    void fft (double* re, double* im, bool inverse) const;
    void rebuildMasks (const Params& p);
    void runFrame (int numChannels);
    void triggerAt (int k, double elapsedS);

    double sr = 48000.0;
    int channels = 2;
    int fftN = 4096, hop = 1024;
    int writePos = 0, hopPos = 0, accStart = 0;
    std::vector<double> win, cosT, sinT, fr, fi, zr, zi;
    std::vector<int> rev;
    std::array<Channel, maxChannels> ch;
    std::array<std::vector<double>, maxBands> mask;
    Layout layout;
    int activeBands = 8;
    bool masksValid = false, layoutDirty = false;
    double maskFmin = -1.0, maskFmax = -1.0;
    bool maskManual = false;
    int maskBands = 0;
    std::vector<double> centers;
    bool centersDirty = true;

    Rows rows;
    std::array<RowClock, maxBands> clk {};
    // inviluppo: fase 0 ferma, 1 attacco, 2 rilascio
    std::array<double, maxBands> env {}, attFrom {}, attPos {}, attLen {}, relCoef {};
    std::array<int, maxBands> phase {};
    std::array<double, maxBands> volS {};
    std::array<std::array<double, maxBands>, maxChannels> lastBand {};
    int solo = -1;
    double reconErr = 0.0;

    double runW = 1.0;
    bool   paramsValid = false;
    double mixS = 1.0, outS = 1.0, depthS = 1.0;
    double limG = 1.0, limRel = 0.0, limT = 0.891;
    double limMinG = 1.0;

    // orologio del pattern (come negli altri plugin), in tempo del contenuto
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;

    std::vector<Hit> hits;

    // posizione dei blocchi recenti (per il tempo del contenuto, N campioni indietro)
    struct HistSeg { int64_t abs = 0; double q0 = 0.0, dq = 0.0; };
    static constexpr int histCap = 1 << 15, histMask = histCap - 1;
    std::vector<HistSeg> hist;
    int histStart = 0, histSize = 0;
    int64_t absPos = 0;
    double prevQ = 0.0;
    bool prevQValid = false;

    std::array<std::atomic<double>, maxBands> vOpen {};
    std::array<std::atomic<int>, maxBands> vStep {};
    std::atomic<double> vQ { 0.0 }, vOrigin { 0.0 };
    std::atomic<bool> vRun { false };
};

} // namespace bande
