// Wah: motore dell'effetto, indipendente da JUCE.
//
// Un filtro passa banda risonante (filtro a variabili di stato in forma TPT, con il
// picco normalizzato a 1) che fa da pedale wah. La posizione del pedale puo' venire da:
// - una riga di posizioni 0..100 (0 chiuso e cupo, 100 aperto), dentro l'escursione;
// - una riga di note ("La3 Mi4 Do5"): il picco si accorda su quelle note;
// - la nota suonata nell'ingresso, riconosciuta dal vivo e moltiplicata per un rapporto;
// - una manopola "pedale" fissa, da automatizzare come un pedale vero.
// Le righe seguono una riga di tempi in sedicesimi (con t terzina e s = il pedale resta
// fermo), e ogni posizione puo' saltare o scivolare (~). Una riga di accenti (> . -)
// alza o abbassa la risonanza sul passo, come in un 303. Una curva disegnata che
// riparte a ogni attacco sposta il picco dentro ogni nota.
// La latenza c'e' solo nel modo "segue la nota" (10 ms, per allineare il suono alla
// nota riconosciuta); negli altri modi e' zero.

#pragma once

#include <array>
#include <cmath>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace wah
{

constexpr int    maxSteps       = 64;
constexpr int    maxCurvePoints = 16;
constexpr int    maxChannels    = 2;
constexpr double minValue16     = 0.125;
constexpr double maxValue16     = 64.0;
constexpr double minHz          = 30.0;
constexpr double followLatencyMs = 10.0;

enum class PosMode    { levels = 0, notes = 1, follow = 2 };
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

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s il pedale resta fermo.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

// Una posizione: per la riga 0..100 'value' va da 0 a 1; per la riga delle note e' la
// frequenza in Hz. 'glide': ci arriva scivolando dalla posizione precedente.
struct PosStep { double value = 0.5; bool glide = false; };
struct PosLine { std::array<PosStep, maxSteps> steps {}; int size = 0; };

// "0 100~ 40": da 0 a 100, ~ prima o dopo il numero.
bool parseLevels (const std::string& text, PosLine& out);
std::vector<TokenInfo> describeLevels (const std::string& text);

// "La3 Mi4~ Do5", "A3 E4 C5", "Sib2 F#3": nome italiano o inglese, # o b, ottava come in
// Ableton (Do3 = do centrale, La3 = 440 Hz), ~ per scivolare.
bool parseNotes (const std::string& text, PosLine& out);
std::vector<TokenInfo> describeNotes (const std::string& text);
// Una sola nota; restituisce false se non e' una nota. midi = numero MIDI (60 = Do3).
bool parseNoteName (const std::string& token, int& midi, std::string& why);
std::string noteName (int midi);            // "La3", "Do#4"
double midiToHz (double midi);

// "> . - >" (anche attaccati, ">.->"): forte, debole, normale.
enum class Accent { normal = 0, strong = 1, weak = 2 };
struct AccentLine { std::array<Accent, maxSteps> steps {}; int size = 0; };
bool parseAccents (const std::string& text, AccentLine& out);
std::vector<TokenInfo> describeAccents (const std::string& text);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// Curva per nota: punti (x 0..1 del tempo della curva, y 0..1), il primo a x = 0 e
// l'ultimo a x = 1. y = 1 e' la posizione scritta, y = 0 e' 'profondita'' ottave sotto.
struct Curve
{
    std::array<double, maxCurvePoints> x {}, y {};
    int size = 0;
};
bool parseCurve (const std::string& text, Curve& out);
std::string curveToString (const Curve& c);
double curveValue (const Curve& c, double x01);

// ------------------------------------------------------------------ parametri

struct Params
{
    PosMode mode = PosMode::levels;
    bool   usePattern = true;       // false: la posizione e' la manopola "pedale"
    double pedal = 0.5;             // 0..1
    double closedHz = 350.0;        // posizione 0
    double openHz = 2200.0;         // posizione 100
    double resonance = 0.45;        // 0..1 -> Q da 0,6 a 12
    double accent = 0.6;            // 0..1, forza degli accenti
    double glide = 1.0;             // 0..1, durata della scivolata in frazione del passo
    double ratio = 2.0;             // segue la nota: picco = nota * rapporto
    bool   curveOn = false;
    double curveMs = 300.0;
    double curveDepthOct = 2.0;     // y = 0 della curva: tante ottave sotto
    double sensitivityDb = 9.0;
    double mix = 1.0;               // 0..1
    double outGain = 1.0;           // lineare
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

// Q della manopola risonanza e moltiplicatori degli accenti (per i test e il disegno).
double resonanceToQ (double r01);
double accentQFactor (Accent a, double amount);
double accentGain (Accent a, double amount);
double levelToHz (double level01, double closedHz, double openHz);
// Guadagno del passa banda normalizzato (picco 1) a f, filtro a fc e Q, frequenza sr.
double bandpassGain (double f, double fc, double q, double sr);

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setTimes (const TimeLine& t);
    void setLevels (const PosLine& l) { levels = l; }
    void setNotes (const PosLine& l) { notes = l; }
    void setAccents (const AccentLine& a) { accents = a; }
    void setCurve (const Curve& c) { curve = c; }

    // Latenza che serve con questi parametri (solo "segue la nota" ne ha).
    int latencyFor (PosMode m) const { return m == PosMode::follow ? followLatency : 0; }
    int currentLatency() const { return activeLatency; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    const std::vector<int>& lastOnsets() const { return onsets; }
    double lastFreq() const { return std::exp2 (curLog2); }
    double lastQ() const { return curQ; }
    double lastPitch() const { return pitchHz; }
    double lastCurveX() const { return curveX; }
    bool isRunning() const { return running; }

    // Per il disegno.
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewPosStep() const { return viewPosIdx.load (std::memory_order_relaxed); }
    int viewAccentStep() const { return viewAccIdx.load (std::memory_order_relaxed); }
    double viewFreq() const { return viewFreqVal.load (std::memory_order_relaxed); }
    double viewQ() const { return viewQVal.load (std::memory_order_relaxed); }
    double viewPitch() const { return viewPitchVal.load (std::memory_order_relaxed); }
    double viewCurvePos() const { return viewCurveX.load (std::memory_order_relaxed); }

private:
    struct Channel
    {
        double ic1 = 0.0, ic2 = 0.0;      // stato del filtro
        std::vector<double> look;         // ritardo per "segue la nota"
        int lookPos = 0;
    };

    double analysePitch();

    double sr = 48000.0;
    int channels = 2;
    int followLatency = 480;
    int activeLatency = 0;
    std::array<Channel, maxChannels> ch;

    TimeLine times;
    PosLine levels, notes;
    AccentLine accents;
    Curve curve;
    std::array<int, maxSteps + 1> nonRestBefore {};   // passi non 's' prima del passo i
    int nonRestPerCycle = 0;

    // riconoscimento della nota (YIN su un ingresso dimezzato in frequenza)
    std::vector<double> pBuf;             // circolare, a sr/2
    int pPos = 0, pFill = 0;
    double decPrev = 0.0, decLp = 0.0;
    int decPhase = 0, hopCount = 0, hopLen = 128;   // in campioni dimezzati
    int yinW = 480, yinTauMax = 400, yinTauMin = 10;
    std::vector<double> yinD;
    std::vector<double> frame;
    double pitchHz = 0.0, pitchLog2 = 0.0, pitchTargetLog2 = 0.0;
    double levelEnv = 0.0;

    // lisciatura
    double curLog2 = 9.0, curQ = 1.0, curGain = 1.0;
    double wetW = 0.0, latMix = 0.0;
    bool   freshStart = true;          // primo blocco dopo prepare: niente dissolvenza della latenza
    double stepFromLog2 = 9.0, stepToLog2 = 9.0;
    bool   stepGlide = false;
    Accent stepAccent = Accent::normal;

    // attacchi
    double fastEnv = 0.0, slowEnv = 0.0;
    int64_t sinceOnset = 1 << 30;
    int holdoff = 0;
    double curveX = 1.0;

    // orologio del pattern
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0;
    int64_t curGlobal = 0, curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    PosMode lastMode = PosMode::levels;

    std::vector<int> stepStarts, onsets;

    std::atomic<int> viewStepIdx { -1 }, viewPosIdx { -1 }, viewAccIdx { -1 };
    std::atomic<double> viewFreqVal { 1000.0 }, viewQVal { 1.0 }, viewPitchVal { 0.0 }, viewCurveX { -1.0 };
};

} // namespace wah
