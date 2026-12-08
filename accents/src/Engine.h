// Accenti: motore dell'effetto, indipendente da JUCE.
//
// Un transient shaper a pattern. Due righe che si sfasano:
// - tempi in sedicesimi (t terzina, s = passo azzerato: il suono si spegne per quel passo);
// - accenti: > forte, . debole, - normale. Un accento per ogni passo non azzerato.
// Ogni simbolo ha tre valori: attacco (dB sul colpo), coda (dB su cio' che viene dopo il colpo),
// lunghezza (dopo quanto la coda si chiude; 0 = libera).
//
// Il colpo si riconosce confrontando un inseguitore di volume veloce con uno lento: quando il
// veloce supera il lento di "sensibilita'" dB parte l'inviluppo del colpo con l'accento del passo
// in cui cade. Latenza zero; con "precisione" l'audio e' ritardato di 2 ms e l'inviluppo parte
// prima che il colpo arrivi in uscita, cosi' anche il primo istante dell'attacco viene preso.

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace accenti
{

constexpr int    maxSteps    = 64;
constexpr int    maxChannels = 2;
constexpr double minValue16  = 0.125;
constexpr double maxValue16  = 64.0;
constexpr double lookaheadMs = 2.0;
constexpr int    viewPoints  = 512;    // punti della forma d'onda disegnata
constexpr double viewSeconds = 2.0;    // secondi mostrati

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };
enum class Accent     { strong = 0, weak = 1, normal = 2 };   // > . -

// ------------------------------------------------------------- righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s passo azzerato.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

struct AccentLine { std::array<Accent, maxSteps> steps {}; int size = 0; };

// "> - . -" oppure ">-.-": un simbolo per passo.
bool parseAccents (const std::string& text, AccentLine& out);
std::vector<TokenInfo> describeAccents (const std::string& text);
const char* symbolOf (Accent a);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// ------------------------------------------------------------------ parametri

struct Shape
{
    double attackDb = 0.0;   // sul colpo
    double tailDb   = 0.0;   // dopo il colpo
    double lengthMs = 0.0;   // dopo quanto la coda si chiude; <= 0 libera
};

struct Params
{
    std::array<Shape, 3> shapes { Shape { 6.0, 0.0, 0.0 }, Shape { -6.0, -3.0, 0.0 }, Shape {} };
    double attackMs = 15.0;        // durata dell'attacco
    double thresholdDb = 4.5;    // di quanto il veloce deve superare il lento
    bool   precision = false;      // 2 ms di anticipo (e di latenza)
    double mix = 1.0;              // 0 solo originale, 1 solo effetto
    double outGain = 1.0;          // lineare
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

struct Onset { int sample = 0; int accent = 2; int step = 0; };

class Engine
{
public:
    Engine();
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setTimes (const TimeLine& t);
    void setAccents (const AccentLine& a) { accents = a; stepValid = false; }

    // Campioni di latenza con o senza precisione (quella dichiarata all'host).
    int latencyFor (bool precision) const { return precision ? (int) std::lround (lookaheadMs * 0.001 * sr) : 0; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    const std::vector<Onset>& lastOnsets() const { return onsets; }
    bool isRunning() const { return running; }
    double lastEnvelope() const { return env; }
    int currentLatency() const { return curL; }

    // Per il disegno.
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewAccentStep() const { return viewAccentIdx.load (std::memory_order_relaxed); }
    float viewStepFrac() const { return viewFrac.load (std::memory_order_relaxed); }
    long long viewNonRest() const { return viewNonRestIdx.load (std::memory_order_relaxed); }
    int viewWrite() const { return viewPos.load (std::memory_order_relaxed); }
    float viewIn (int i) const { return vIn[(size_t) i].load (std::memory_order_relaxed); }
    float viewOut (int i) const { return vOut[(size_t) i].load (std::memory_order_relaxed); }
    int viewMark (int i) const { return vMark[(size_t) i].load (std::memory_order_relaxed); }   // -1 niente, 0..2 accento, 3 azzerato

private:
    void trigger (int accent, const Params& p);
    double envelopeStep (const Params& p);

    double sr = 48000.0;
    int channels = 2;
    static constexpr int ring = 1024;   // ritardo massimo dell'anticipo
    std::array<std::array<float, ring>, maxChannels> delay {};
    int64_t now = 0;

    // riconoscimento
    double envFast = 0.0, envSlow = 0.0;
    double hpB0 = 1.0, hpB1 = 0.0, hpA1 = 0.0, hpA2 = 0.0, hpZ1[maxChannels] = {}, hpZ2[maxChannels] = {};
    double aFastAtt = 0.0, aFastRel = 0.0, aSlowAtt = 0.0, aSlowRel = 0.0;
    bool armed = true;
    int64_t lastOnset = -1000000;

    // inviluppo del colpo
    bool hit = false;
    int64_t k = 0;               // campioni dal riconoscimento
    double e0 = 1.0;             // guadagno quando il colpo e' stato riconosciuto
    double gA = 1.0, gT = 1.0;   // attacco e coda, lineari
    double lenSmp = -1.0;        // chiusura della coda (dal colpo in uscita), < 0 libera
    int zeroL = 0;               // anticipo usato per questo colpo
    double env = 1.0;            // guadagno attuale
    double relaxStep = 1.0;      // passo del ritorno a 1 (5 ms)
    double neutralStep = 0.0;    // ritorno a 1 quando il pattern e' spento

    // passo azzerato (in uscita, ritardato come l'audio)
    double muteGain = 1.0;

    // latenza
    int curL = 0, oldL = 0;
    int xfade = 0, xfadeLen = 1;

    TimeLine times;
    AccentLine accents;
    std::array<int, maxSteps + 1> nonRestBefore {};
    int nonRestPerCycle = 0;

    // orologio del pattern (come negli altri plugin)
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0, curAccent = -1;
    int64_t curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    bool   wasPatternOn = false;

    std::vector<int> stepStarts;
    std::vector<Onset> onsets;

    int viewChunk = 188, viewCount = 0;
    float vAccIn = 0.0f, vAccOut = 0.0f;
    int vPendingMark = -1;
    std::array<std::atomic<float>, viewPoints> vIn {}, vOut {};
    std::array<std::atomic<int>, viewPoints> vMark {};
    std::atomic<int> viewPos { 0 };
    std::atomic<int> viewStepIdx { -1 }, viewAccentIdx { -1 };
    std::atomic<long long> viewNonRestIdx { 0 };
    std::atomic<float> viewFrac { 0.0f };
};

} // namespace accenti
