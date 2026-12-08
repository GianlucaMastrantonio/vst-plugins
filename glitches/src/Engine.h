// Errori: motore DSP degli errori digitali, indipendente da JUCE.
//
// Su una griglia sincronizzata al brano (passo 1/16, 1/32 o 1/64) a ogni passo puo'
// partire un errore. Quale errore lo decide una sequenza di testo che scorre passo
// dopo passo, per esempio "salto - - buco loop - bit -" ("-" = nessun errore). Con la
// casualita' un passo puo' essere sostituito da una scelta pesata fra i tipi.
//
// I quattro tipi:
// - salto: come un CD che salta. L'uscita torna indietro di un frammento e lo ripete
//   alcune volte a scatti; poi torna il presente (il materiale nel frattempo si perde).
// - loop:  un frammento minuscolo appena passato ripetuto per tutta la durata.
// - buco:  silenzio netto.
// - bit:   degrado improvviso del segnale presente (meno bit, campionamento ridotto,
//          bit invertiti).
// Salto e loop leggono sempre materiale gia' passato: latenza zero.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace errori
{

constexpr int    maxChannels = 2;
constexpr int    maxSteps    = 64;
constexpr double bufferSeconds = 2.0;
constexpr int    numKinds    = 4;

enum class Kind : int { none = -1, skip = 0, loop = 1, hole = 2, bits = 3 };
enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

struct Sequence
{
    std::array<Kind, maxSteps> steps {};
    int size = 0;
};

// "salto - - buco loop - bit -": nomi italiani (o inglesi: skip, hole), abbreviazioni
// di almeno due lettere (sa, lo, bu, bi). False se non resta nessuna parola valida.
bool parseSequence (const std::string& text, Sequence& out);

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};
// Cosa il plugin capisce di ogni parola, per la traduzione dal vivo.
std::vector<TokenInfo> describeSequence (const std::string& text);
const char* kindName (Kind k);

struct KindParams
{
    double steps     = 1.0;   // durata dell'errore in passi della griglia (loop, buco, bit)
    double fragmentMs = 40.0; // salto e loop
    int    repeats   = 3;     // scatti del salto
    double amount    = 0.6;   // bit: 0 .. 1
};

struct Params
{
    double stepQ = 0.25;                       // passo della griglia in quarti (1/16 = 0.25)
    std::array<KindParams, numKinds> kinds {};
    double randomness = 0.0;                   // 0 .. 1
    std::array<double, numKinds + 1> weights { 1.0, 1.0, 1.0, 1.0, 2.0 };  // ultimo = nessun errore
    double fadeMs  = 1.0;                      // 0 = tagli netti
    double dryGain = 1.0;                      // segnale fuori dagli errori
    double wetGain = 1.0;                      // segnale degli errori
    bool       run        = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool       refStart   = false;             // false: griglia dal brano; true: dall'accensione

    Params()
    {
        kinds[0] = { 1.0, 40.0, 3, 0.6 };    // salto: la durata e' scatti x frammento
        kinds[1] = { 1.0, 20.0, 3, 0.6 };    // loop
        kinds[2] = { 0.5, 40.0, 3, 0.6 };    // buco
        kinds[3] = { 1.0, 40.0, 3, 0.6 };    // bit
    }
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;
    double bpm     = 120.0;
    double barQ    = 4.0;
};

// Un errore appena partito (per i test e il disegno).
struct EventInfo
{
    int    sample;     // campione nel blocco
    int64_t step;      // passo della griglia
    Kind   kind;
    int    length;     // durata in campioni
    int    fragment;   // salto e loop: lunghezza del frammento in campioni
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setSequence (const Sequence& s) { seq = s; }

    void process (float* const* io, int numChannels, int numSamples,
                  const Params& p, const Transport& t);

    const std::vector<EventInfo>& lastEvents() const { return events; }
    bool isRunning() const { return running; }

    // Per il disegno (letti dall'interfaccia).
    int  viewStep() const { return currentSeqStep.load (std::memory_order_relaxed); }  // -1 = fermo
    int  viewKind() const { return currentKind.load (std::memory_order_relaxed); }     // tipo che suona, -1 nessuno

private:
    struct Voice
    {
        bool    active = false;
        Kind    kind = Kind::none;
        int64_t start = 0;      // posizione (campioni scritti) del punto di partenza
        int     length = 0;
        int     fragment = 1;
        int     age = 0;
        bool    releasing = false;
        int     relPos = 0, relLen = 1;
        bool    fadeIn = true;
        // bit
        int     holdLen = 1, holdPos = 0;
        float   held[maxChannels] {};
        int     bits = 16;
        double  flipProb = 0.0;
        uint64_t flipRng = 1;
    };

    double nextRandom();
    void startEvent (const Params& p, int n, int64_t step, double spq);
    float pastSample (int ch, int64_t absPos) const;

    double sr = 48000.0;
    int channels = 2;
    int size = 0;
    int64_t writeCount = 0;
    std::array<std::vector<float>, maxChannels> buf;
    std::array<Voice, 2> voices;
    Sequence seq;

    double clockQ = 0.0;
    bool   clockValid = false;
    bool   wasPlaying = false;
    int64_t prevStep = 0;
    bool   stepsValid = false;
    double lastStepQ = 0.0;

    bool   running = true;
    bool   pendingStart = false;
    double startAtQ = 0.0;
    double originQ = 0.0;
    bool   originByStart = false;

    uint64_t rng = 0;
    int fadeSamples = 0;
    std::vector<EventInfo> events;

    std::atomic<int> currentSeqStep { -1 };
    std::atomic<int> currentKind { -1 };
};

} // namespace errori
