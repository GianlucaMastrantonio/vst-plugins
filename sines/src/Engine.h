// Seni: motore dello strumento additivo, indipendente da JUCE.
//
// Ogni nota suona un insieme di seni puri scritto in una riga: per armoniche
// ("1 2:-6 3:-12", il numero moltiplica la frequenza della nota, dopo i due punti il
// volume in dB) oppure per intervalli in semitoni ("0 12:-6 19:-12"). Sopra ci sono:
// - inarmonicita': le armoniche si allontanano dalle proporzioni esatte, come in una
//   corda rigida o in una barra di metallo;
// - larghezza: ogni seno e' leggermente stonato fra sinistra e destra (battimenti),
//   senza pan;
// - attacco da istantaneo a lento, piu' un "click d'attacco" di pochi campioni;
// - quasi puro: aggiunge seconda e terza armonica ai seni gravi, come una saturazione
//   leggera, calcolate in modo esatto (niente aliasing);
// - inviluppo per seno: i seni acuti possono spegnersi prima dei gravi;
// - sub: un seno una o due ottave sotto la nota;
// - pulsazione: il volume pulsa seguendo una riga di tempi (sedicesimi) e una di
//   accenti (> . -), agganciata al brano o all'Avvio.
// Nessun seno supera i 16 kHz (ne' 0,45 volte la frequenza di campionamento).

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace seni
{

constexpr int    maxPartials   = 24;
constexpr int    maxVoices     = 16;
constexpr int    maxSteps      = 64;
constexpr int    maxChannels   = 2;
constexpr double maxFreqHz     = 16000.0;
constexpr double minValue16    = 0.125;
constexpr double maxValue16    = 64.0;

enum class PartialMode { harmonics = 0, intervals = 1 };
enum class StartQuant  { none = 0, sixteenth = 1, bar = 2 };
enum class Accent      { normal = 0, strong = 1, weak = 2 };

// ------------------------------------------------------------- righe di testo

struct Partial
{
    double ratio  = 1.0;   // frequenza = nota x ratio
    double gainDb = 0.0;
};

struct PartialList
{
    std::array<Partial, maxPartials> items {};
    int size = 0;
};

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

// "1 2:-6 3:-12" (armoniche) oppure "0 12:-6 19:-12" (semitoni). Volumi da -60 a +6
// dB. False se non resta nessun seno valido.
bool parsePartials (const std::string& text, PartialMode mode, PartialList& out);
std::vector<TokenInfo> describePartials (const std::string& text, PartialMode mode);

struct TimeStep
{
    double len16 = 4.0;
    bool   rest  = false;   // s: passo muto
};

struct TimeLine
{
    std::array<TimeStep, maxSteps> steps {};
    int size = 0;
};

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t = terzina, s = passo muto.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

struct AccentLine
{
    std::array<Accent, maxSteps> steps {};
    int size = 0;
};

// "> . -": > forte, . debole, - normale. Anche attaccati: ">..".
bool parseAccents (const std::string& text, AccentLine& out);
std::vector<TokenInfo> describeAccents (const std::string& text);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// ------------------------------------------------------------------ parametri

struct Params
{
    PartialMode mode = PartialMode::harmonics;
    double inharmonicity = 0.0;   // 0 .. 1
    double widthHz   = 0.0;       // stonatura fra sinistra e destra, 0 .. 3 Hz
    double attackMs  = 0.0;
    double decayMs   = 400.0;
    double sustain   = 0.6;       // 0 .. 1 (lineare)
    double releaseMs = 300.0;
    double tilt      = 0.0;       // 0 .. 1: quanto prima si spengono i seni acuti
    double click     = 0.0;       // 0 .. 1
    double quasi     = 0.0;       // 0 .. 1
    int    subOctaves = 0;        // 0 = spento, 1, 2
    double subGain   = 0.5;
    bool   mono      = false;
    double glideMs   = 0.0;
    double velSens   = 0.7;       // 0 .. 1
    double level     = 0.5;       // guadagno d'uscita lineare
    double pulseDepthDb = 0.0;    // 0 = niente pulsazione
    double pulseFall = 1.0;       // 0 .. 1: quanto della durata del passo serve a scendere
    bool   run       = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool   refStart  = false;
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;
    double bpm     = 120.0;
    double barQ    = 4.0;
};

struct MidiEvent
{
    int sample = 0;
    enum Type { noteOn, noteOff, allOff, sustainOn, sustainOff } type = noteOn;
    int note = 60;
    float velocity = 1.0f;
};

// Frequenza effettiva di un seno dopo l'inarmonicita' (per test e disegno).
double stretchedRatio (double ratio, double inharmonicity);
// Livelli (lineari, rispetto al seno) di seconda e terza armonica aggiunte da "quasi
// puro" a un seno di frequenza f.
void quasiLevels (double freqHz, double quasi, double& h2, double& h3);

class Engine
{
public:
    void prepare (double sampleRate);
    void reset();
    void setPartials (const PartialList& p) { partials = p; }
    void setTimes (const TimeLine& t) { times = t; }
    void setAccents (const AccentLine& a) { accents = a; }

    // Eventi in ordine di campione. out[ch][n], numChannels 1 o 2.
    void process (float* const* out, int numChannels, int numSamples, const Params& p,
                  const Transport& t, const MidiEvent* events, int numEvents);

    // Per i test: campioni (nel blocco) in cui e' iniziato un passo della pulsazione.
    const std::vector<int>& lastPulseStarts() const { return pulseStarts; }
    double lastPulseGain() const { return pulseGain; }
    bool isRunning() const { return running; }

    // Per il disegno.
    int viewTimeStep() const   { return viewStep.load (std::memory_order_relaxed); }  // -1 = fermo
    int viewAccentStep() const { return viewAccent.load (std::memory_order_relaxed); }
    int viewNote() const       { return viewLastNote.load (std::memory_order_relaxed); }
    int activeVoices() const   { return viewVoices.load (std::memory_order_relaxed); }

private:
    struct Osc
    {
        double phase[maxChannels] {};
        double ratio = 1.0;      // dopo l'inarmonicita'
        double gain  = 0.0;      // lineare
        double timeScale = 1.0;  // per l'inviluppo per seno
        double env = 0.0;
        bool   detune = true;    // false per sub e armoniche aggiunte
    };

    struct Voice
    {
        bool   active = false;
        int    note = 60;
        double velGain = 1.0;
        double freq = 220.0;         // frequenza attuale (con portamento)
        double targetFreq = 220.0;
        double glideRate = 0.0;      // moltiplicatore per campione in log
        int    glideLeft = 0;
        bool   held = true;
        bool   sustained = false;
        bool   released = false;
        int    age = 0;
        int    releaseAge = 0;
        double releaseFrom = 1.0;    // inviluppo principale al rilascio
        double mainEnv = 0.0;
        int    stage = 0;            // 0 attacco, 1 decadimento/sostegno, 2 rilascio
        double stealFade = 1.0;
        bool   stealing = false;
        int    clickPos = 0;
        int    nOsc = 0;
        double norm = 1.0;
        std::array<Osc, maxPartials * 3 + 1> osc;   // seni, 2a e 3a armonica, sub
        uint32_t order = 0;
    };

    void startVoice (const Params& p, int note, float vel);
    void releaseNote (int note);
    void buildOscillators (Voice& v, const Params& p) const;
    double partialEnvelope (const Voice& v, const Osc& o, const Params& p) const;

    double sr = 48000.0;
    std::array<Voice, maxVoices> voices;
    uint32_t orderCounter = 0;
    bool sustainPedal = false;
    PartialList partials;
    TimeLine times;
    AccentLine accents;
    double lastMonoFreq = 0.0;
    std::array<int, 32> monoStack {};
    int monoCount = 0;
    bool monoMode = false;
    double monoGlideMs = 0.0;

    // pulsazione
    double clockQ = 0.0;
    bool   clockValid = false;
    bool   wasPlaying = false;
    bool   running = true;
    bool   pendingStart = false;
    double startAtQ = 0.0;
    double originQ = 0.0;
    bool   originByStart = false;
    int64_t prevStepIndex = 0;   // indice globale dei passi della riga dei tempi
    bool   stepValid = false;
    int    curTime = 0;          // passo corrente della riga dei tempi
    int64_t curGlobal = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    double pulseGain = 1.0, pulseSmooth = 1.0;
    std::vector<int> pulseStarts;

    std::atomic<int> viewStep { -1 }, viewAccent { -1 }, viewLastNote { -1 }, viewVoices { 0 };
};

} // namespace seni
