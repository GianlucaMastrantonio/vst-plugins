// Risonanze: motore dell'effetto, indipendente da JUCE.
//
// Un banco di risonatori molto intonati: tutto quello che entra (batteria, respiro,
// rumore, chitarra) li fa suonare sulle note scritte. Due righe che si sfasano:
// - tempi in sedicesimi (t terzina, s = passo muto: niente eccitazione nuova, quello
//   che suona finisce da solo);
// - note, anche accordi fino a 4 note ("Do3+Mib3+Sol3"), ~ per scivolare dalla nota
//   precedente.
// Due tipi di risonanza:
// - corda: guida d'onda tipo Karplus-Strong, con un filtro di perdita simmetrico (fase
//   lineare) che lascia le armoniche esattamente intere;
// - campana: sintesi modale, dieci modi inarmonici di una campana; la nota scritta e'
//   il modo "prima", con il ronzio un'ottava sotto.
// L'ingresso eccita solo le note del passo corrente. Al cambio di nota le vecchie
// risonanze possono continuare a suonare (lascia suonare) o spegnersi in 15 ms (smorza).
// Latenza zero.

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace riso
{

constexpr int    maxSteps      = 64;
constexpr int    maxChordNotes = 4;
constexpr int    maxSlots      = 24;
constexpr int    numBellModes  = 10;
constexpr int    maxChannels   = 2;
constexpr double minValue16    = 0.125;
constexpr double maxValue16    = 64.0;
constexpr double minNoteHz     = 20.0;
constexpr double dampMs        = 15.0;

enum class Kind       { string = 0, bell = 1 };
enum class OnChange   { ring = 0, damp = 1 };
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

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s passo muto.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

struct Chord
{
    std::array<int, maxChordNotes> midi {};
    std::array<bool, maxChordNotes> flat {};   // scritta con il bemolle (solo per riscriverla)
    int size = 0;
    bool glide = false;
};
struct ChordLine { std::array<Chord, maxSteps> steps {}; int size = 0; };

// "La2 Do3 Mi3", "Do3+Mib3+Sol3", "A2 E3~", "~Sol2+Re3": nome italiano o inglese, # o b,
// ottava come in Ableton (Do3 = do centrale, La3 = 440 Hz), + per gli accordi, ~ scivola.
bool parseChords (const std::string& text, ChordLine& out);
std::vector<TokenInfo> describeChords (const std::string& text);
bool parseNoteName (const std::string& token, int& midi, std::string& why);
std::string noteName (int midi, bool preferFlat = false);   // "La3", "Do#4", "Mib3"
double midiToHz (double midi);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// ------------------------------------------------------------------ modelli

// Modi della campana: rapporto sulla nota scritta, peso di base, durata relativa.
struct BellMode { double ratio, weight, decay; };
const std::array<BellMode, numBellModes>& bellModes();
// Peso di un modo con la brillantezza (0 cupo, 1 brillante).
double bellWeight (int k, double brightness);
// Corda: rapporto fra il T60 della sesta armonica e quello della fondamentale
// (0,1 cupo .. 1 brillante) e frequenza di taglio dell'eccitazione in multipli della nota
// (2 cupo .. 128 brillante).
double stringHarmonicDecay (double brightness);
double stringExciteCutoff (double brightness);

// ------------------------------------------------------------------ parametri

struct Params
{
    Kind     kind = Kind::string;
    double   decaySec = 1.5;       // tempo in cui la fondamentale cala di 60 dB
    double   brightness = 0.5;     // 0..1
    double   inputGain = 1.0;      // lineare
    OnChange onChange = OnChange::ring;
    double   glide = 0.5;          // durata della scivolata in frazione del passo
    double   dryGain = 1.0;        // originale, lineare
    double   wetGain = 1.0;        // risonanza, lineare
    bool     run = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool     refStart = false;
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
    void setTimes (const TimeLine& t);
    void setChords (const ChordLine& c) { chords = c; stepValid = false; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    int usedSlots() const;
    int excitedSlots() const;
    bool isRunning() const { return running; }
    // Frequenza attuale della nota i del passo corrente (0 se non c'e').
    double currentNoteHz (int i) const;

    // Per il disegno.
    struct SlotView { int midi = -1; float level = 0.0f; bool current = false; float hz = 0.0f; };
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewChordStep() const { return viewChordIdx.load (std::memory_order_relaxed); }
    SlotView viewSlot (int i) const
    {
        SlotView v;
        v.midi = viewMidi[(size_t) i].load (std::memory_order_relaxed);
        v.level = viewLevel[(size_t) i].load (std::memory_order_relaxed);
        v.current = viewCurrent[(size_t) i].load (std::memory_order_relaxed);
        v.hz = viewHz[(size_t) i].load (std::memory_order_relaxed);
        return v;
    }

private:
    struct Mode
    {
        bool on = false;
        double c = 1.0, s = 0.0, r = 0.0, b = 0.0, w = 0.0;
        double u[maxChannels] {}, v[maxChannels] {};
    };

    struct Slot
    {
        bool used = false, excite = false, current = false;
        Kind kind = Kind::string;
        int midi = 60, noteIdx = 0;
        int64_t birth = 0;
        double log2Hz = 8.0, fromLog2 = 8.0, toLog2 = 8.0;
        bool gliding = false;
        double fade = 1.0, fadeStep = 0.0;
        double env = 0.0;
        // corda
        std::array<std::vector<float>, maxChannels> line;
        int wpos = 0;
        double y1[maxChannels] {}, y2[maxChannels] {};
        double D = 100.0, g = 0.99, a = 0.1, e = 0.1;
        double kx = 1.0, lpx[maxChannels] {};   // passa basso sull'eccitazione (brillantezza)
        // campana
        std::array<Mode, numBellModes> modes;
        double bellNorm = 1.0;
        // parametri con cui sono stati calcolati i coefficienti
        double cDecay = -1.0, cBright = -1.0, cHz = -1.0;
    };

    void updateCoeffs (Slot& s, double hz, const Params& p, bool force);
    void clearSlot (Slot& s);
    Slot* allocate();
    void retire (Slot& s, const Params& p);

    double sr = 48000.0;
    int channels = 2;
    int lineLen = 2408;
    std::array<Slot, maxSlots> slots;
    int64_t birthCounter = 0;
    double hp[maxChannels] {}, hpPrevX[maxChannels] {};

    TimeLine times;
    ChordLine chords;
    std::array<int, maxSteps + 1> nonRestBefore {};
    int nonRestPerCycle = 0;

    // orologio del pattern
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0;
    int64_t curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    int    curChord = -1;
    double glideStartQ = 0.0, glideLenQ = 1.0;

    std::vector<int> stepStarts;

    std::atomic<int> viewStepIdx { -1 }, viewChordIdx { -1 };
    std::array<std::atomic<int>, maxSlots> viewMidi {};
    std::array<std::atomic<float>, maxSlots> viewLevel {};
    std::array<std::atomic<bool>, maxSlots> viewCurrent {};
    std::array<std::atomic<float>, maxSlots> viewHz {};
};

} // namespace riso
