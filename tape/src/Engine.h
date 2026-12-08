// Nastro: motore dell'effetto, indipendente da JUCE.
//
// Un nastro che cambia velocita' a ogni passo di un pattern. Due righe che si sfasano:
// - tempi in sedicesimi (t terzina, s = passo in cui il nastro si ferma e c'e' silenzio);
// - velocita': 1 normale, 0.5 meta' velocita' (un'ottava sotto), 2 doppia (un'ottava sopra),
//   0 fermo, valori intermedi fino a 4; r = al contrario; ~ = la velocita' scivola durante
//   il passo verso il valore scritto ("0~" frenata, "1~" dopo uno 0 ripartenza).
//
// All'inizio di ogni passo il nastro si riallinea al presente, quindi non accumula ritardo.
// La posizione di lettura nel passo e' p(t) = inizio + integrale della velocita'. Il punto
// d'inizio si sceglie in modo che la lettura non superi mai il presente e lo tocchi nel
// punto piu' avanzato del passo:
// - velocita' <= 1: si parte dal presente e si resta indietro fino al passo dopo;
// - velocita' > 1: si parte nel passato e si finisce nel presente alla fine del passo (a meno
//   dei pochi campioni che servono al filtro anti-aliasing: 16 x velocita' + 2);
// - al contrario: si parte dal presente e si legge all'indietro quello che e' appena passato.
// Latenza zero. L'altezza segue la velocita', come in un nastro vero.

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace nastro
{

constexpr int    maxSteps    = 64;
constexpr int    maxChannels = 2;
constexpr double minValue16  = 0.125;
constexpr double maxValue16  = 64.0;
constexpr double maxSpeed    = 4.0;
constexpr double maxLagSec   = 20.0;   // quanto passato tiene il nastro
constexpr int    sincZeros   = 16;     // zeri per lato del filtro di lettura veloce

enum class Mix        { insert = 0, mix = 1 };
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

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s nastro fermo e silenzio.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

struct Speed { double value = 1.0; bool reverse = false; bool glide = false; };
struct SpeedLine { std::array<Speed, maxSteps> steps {}; int size = 0; };

// "1 0.5 2 0~ 1~ 1r 0,75": velocita' da 0 a 4 (punto o virgola decimale, anche 1/2),
// r al contrario, ~ (all'inizio o alla fine) scivola verso il valore durante il passo.
bool parseSpeeds (const std::string& text, SpeedLine& out);
std::vector<TokenInfo> describeSpeeds (const std::string& text);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);
// Velocita' leggibile: "1", "0,5", "1,25".
std::string formatSpeed (double v);

// ------------------------------------------------------------------ parametri

struct Params
{
    Mix    mix = Mix::insert;
    double glide = 1.0;          // durata della scivolata in frazione del passo (0,01..1)
    double glideMinMs = 20.0;    // durata minima della scivolata (se il passo e' piu' lungo)
    double fadeMs = 3.0;         // dissolvenza ai bordi dei passi (0 = taglio netto)
    double tapeGain = 1.0;       // livello del nastro, lineare
    bool   run = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool   refStart = false;
    bool   antialias = true;     // per i test di posizione esatta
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
    Engine();
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setTimes (const TimeLine& t);
    void setSpeeds (const SpeedLine& s) { speeds = s; stepValid = false; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    bool isRunning() const { return running; }
    // Ultima posizione di lettura del lettore principale, in campioni assoluti
    // (0 = primo campione elaborato dopo reset), e campione presente corrispondente.
    double lastReadPos() const { return dbgPos; }
    int64_t lastNow() const { return dbgNow; }
    double maxFutureRead() const { return dbgMaxAhead; }   // massimo (posizione - presente) mai letto
    double currentSpeed() const { return dbgSpeed; }

    // Per il disegno.
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewSpeedStep() const { return viewSpeedIdx.load (std::memory_order_relaxed); }
    float viewSpeed() const { return viewSpeedNow.load (std::memory_order_relaxed); }
    float viewLagMs() const { return viewLag.load (std::memory_order_relaxed); }
    float viewStepFrac() const { return viewFrac.load (std::memory_order_relaxed); }
    long long viewNonRest() const { return viewNonRestIdx.load (std::memory_order_relaxed); }   // passi suonati dall'origine

private:
    struct Reader
    {
        bool active = false;
        double S = 0.0;        // campione assoluto d'inizio del passo
        double P0 = 0.0;       // posizione di lettura all'inizio
        double sFrom = 1.0, sTo = 1.0, G = 1.0, L = 1.0;
        bool   fast = false;   // lettura con filtro anti-aliasing (velocita' massima > 1)
        double gain = 0.0, gainStep = 0.0, gainTarget = 1.0;
        int64_t t = 0;         // campioni dall'inizio del passo
    };

    double speedAt (const Reader& r, double t) const;
    double integralAt (const Reader& r, double t) const;
    void startReader (double sFrom, const Speed& target, double L, double glideFrac, double glideMinSmp,
                      bool antialias, double fadeSmp);
    void fadeOutReaders (double fadeSmp);
    void readFrame (double pos, double speedAbs, bool fast, int64_t present, int nch, double amp, double* out) const;

    double sr = 48000.0;
    int channels = 2;
    int capacity = 1 << 20, mask = (1 << 20) - 1;
    std::array<std::vector<float>, maxChannels> buf;
    int64_t now = 0;

    std::vector<float> sincTable;   // sinc per finestra di Kaiser, in campioni d'uscita
    mutable std::vector<double> weights;
    int sincRes = 512;

    std::array<Reader, 3> readers;
    double lastSpeed = 1.0;   // velocita' (con segno) alla fine dell'ultimo passo letto
    double dryGain = 1.0, dryStep = 0.0, dryTarget = 1.0;

    TimeLine times;
    SpeedLine speeds;
    std::array<int, maxSteps + 1> nonRestBefore {};
    int nonRestPerCycle = 0;

    // orologio del pattern (come negli altri plugin)
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0, curSpeed = -1;
    int64_t curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    bool   wasPatternOn = false;

    std::vector<int> stepStarts;
    double dbgPos = 0.0, dbgSpeed = 1.0;
    mutable double dbgMaxAhead = -1e18;
    int64_t dbgNow = 0;

    std::atomic<int> viewStepIdx { -1 }, viewSpeedIdx { -1 };
    std::atomic<long long> viewNonRestIdx { 0 };
    std::atomic<float> viewSpeedNow { 1.0f }, viewLag { 0.0f }, viewFrac { 0.0f };
};

} // namespace nastro
