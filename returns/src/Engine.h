// Ritorni: motore DSP del delay a pattern, indipendente da JUCE.
//
// L'originale passa sempre intero; le eco si aggiungono. Il pattern dice dopo
// quanto arriva ogni eco rispetto alla precedente, in sedicesimi: con "3 3 2" le
// eco arrivano a 3, 6 e 8 sedicesimi. Un valore con il suffisso r e' un'eco al
// contrario, a pezzi lunghi quanto il valore stesso e allineati alla griglia del
// brano. Un valore con il suffisso s e' una pausa: il tempo avanza ma in quel
// punto non c'e' eco, e le pause non contano come eco per decadimento e
// scurimento. Con la retroazione, finito il pattern, la serie ricomincia piu' piano e
// piu' scura.
//
// Struttura: W(t) = x(t) + retroazione * H[W](t - S_N), dove S_N e' la somma del
// pattern e H un passa-basso; le eco leggono W. Uscita:
// y = originale * x + eco * sum_k g_k * F_k[ eco k letta da W ].
//
// Versione 0.2: deriva (i tempi delle eco crescono o calano di qualche ms a
// battuta, con ritorno all'allineamento dopo N battute), consumo (a ogni giro della
// retroazione rumore di nastro e buchi), congela ingresso (niente suono nuovo nella
// retroazione, che tiene al 100%), Avvio con quantizzazione e riferimento.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace ritorni
{

constexpr int    maxChannels = 2;
constexpr int    maxEchoes   = 32;
constexpr double minValue16  = 0.125;  // 1/128 di nota
constexpr double maxValue16  = 16.0;   // una battuta in 4/4
constexpr double maxSum16    = 64.0;   // quattro battute in 4/4
constexpr double minBpmForBuffers = 40.0;
constexpr double maxDriftMs  = 2000.0;   // deriva massima accumulata, in valore assoluto
constexpr double maxDriftRateMs = 50.0;  // ms per battuta

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

struct Step
{
    double len16   = 4.0;
    bool   reverse = false;
    bool   rest    = false;   // pausa: nessuna eco in questo punto
};

struct Pattern
{
    std::array<Step, maxEchoes> steps {};
    int size = 0;
};

// Legge "3 3 2r", "2t 2t 2t", "1/2r 4", "2tr", "3 3s 2" (s = pausa; r insieme a
// s viene ignorata). Valori fuori da [minValue16,
// maxValue16] vengono limitati, token non validi ignorati; il pattern viene
// troncato quando la somma supererebbe maxSum16. False se non resta niente.
bool parsePattern (const std::string& text, Pattern& out);

double patternSum16 (const Pattern& p);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓", "⅔"
// (senza "/16"); "6 1/12" solo se non c'e' un simbolo.
std::string formatSixteenths (double v16);

// Cosa il plugin capisce di ogni parola del pattern, per la traduzione dal vivo.
struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};
std::vector<TokenInfo> describePattern (const std::string& text);

// Frequenza di taglio del passa-basso sull'eco k (k = 1, 2, ...); <= 0 vuol dire
// nessun filtro (scurimento a zero).
double echoCutoffHz (double darkness, int k);

// Quanti giri della serie restano sopra -60 dB con questa retroazione.
int audibleRounds (double feedback);

struct Params
{
    double decay     = 0.25;  // ogni eco = precedente * (1 - decay)
    double feedback  = 0.30;  // 0 .. 0.95
    double darkness  = 0.30;  // 0 .. 1
    double dryGain   = 1.0;
    double wetGain   = 0.5;
    double fadeMs    = 4.0;   // dissolvenze ai bordi dei pezzi rovesciati

    double driftMsPerBar = 0.0;  // deriva: ms per battuta, con segno
    int    driftReturnBars = 0;  // dopo quante battute le eco tornano allineate; 0 = mai

    double wear       = 0.0;     // consumo per giro, 0 .. 1
    bool   wearNoise  = true;    // rumore di nastro
    bool   wearHoles  = true;    // buchi
    double randomness = 0.0;     // 0 = consumo regolare, 1 = del tutto irregolare

    bool   freeze     = false;   // congela ingresso
    bool       run        = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool       refStart   = false;  // false: griglia e deriva dal brano; true: dall'accensione
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;
    double bpm     = 120.0;
    double barQ    = 4.0;     // lunghezza della battuta in quarti
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();

    // Da chiamare nel thread audio (copia senza allocare). Il cambio avviene con
    // una breve dissolvenza delle eco.
    void setPattern (const Pattern& p);

    void process (float* const* io, int numChannels, int numSamples,
                  const Params& p, const Transport& t);

    // Per i test.
    double currentSamplesPerQ() const { return spqSmooth; }
    int bufferSize() const { return size; }
    double currentDriftSamples() const { return driftCur; }
    bool isRunning() const { return running; }

    // Per il disegno (letti dall'interfaccia).
    double viewDriftMs() const { return viewDrift.load (std::memory_order_relaxed); }
    double viewDrift16() const { return viewDrift16v.load (std::memory_order_relaxed); }  // in sedicesimi
    double viewBarsToReturn() const { return viewReturn.load (std::memory_order_relaxed); }  // < 0: nessun ritorno
    bool   viewFrozen() const { return viewFreeze.load (std::memory_order_relaxed); }
    bool   viewRunning() const { return viewRun.load (std::memory_order_relaxed); }

private:
    struct Tap
    {
        double delayQ   = 1.0;  // arrivo dell'eco, in quarti
        double chunkQ   = 1.0;  // lunghezza dei pezzi rovesciati, in quarti
        bool   reverse  = false;
        double lp[maxChannels] = {};
    };

    float readW (int ch, double delaySamples) const;
    double readTap (const Tap& tap, int ch, double spq, double q, double fadeQ, double drift) const;
    double readTapAll (const Tap& tap, int ch, double q, double fadeQ, bool clockX, double alpha,
                       bool spqX, double beta, bool driftX, double gamma) const;
    double nextRandom();
    double reverseEnvelope (double phaseQ, double chunkQ, double fadeQ) const;
    void applyPattern (const Pattern& p);

    double sr = 48000.0;
    int channels = 2;
    int size = 0;        // lunghezza del buffer circolare
    int writePos = 0;
    std::array<std::vector<float>, maxChannels> w;

    std::array<Tap, maxEchoes> taps;
    int nTaps = 0;
    bool patternSet = false;
    double cycleQ = 2.0;  // somma del pattern, in quarti
    double fbLp[maxChannels] = {};

    Pattern pending;
    bool hasPending = false;
    double swapGain = 1.0;    // dissolvenza delle eco durante il cambio di pattern
    int swapState = 0;        // 0 normale, 1 scende, 2 sale

    // Orologio musicale (in quarti): segue l'host a trasporto in moto, altrimenti
    // avanza da solo con il BPM comunicato.
    double clockQ = 0.0;
    bool   clockValid = false;
    double oldClockOffsetQ = 0.0;
    int    clockXfadeLeft = 0, clockXfadeLen = 1;

    double spqSmooth = 0.0;  // campioni per quarto, lisciati (cambi piccoli)
    double spqOld = 0.0;     // per i cambi grandi: dissolvenza incrociata
    int    spqXfadeLeft = 0, spqXfadeLen = 1;
    double fbSmooth = 0.0, dryS = 1.0, wetS = 0.5, ratioS = 0.75;
    bool   smoothInit = false;

    // Avvio.
    bool   wasPlaying = false;
    bool   running = true;
    bool   pendingStart = false;
    double startAtQ = 0.0;
    double originQ = 0.0;
    bool   originByStart = false;
    double inGate = 1.0;     // quanto ingresso entra nella retroazione (lisciato)

    // Deriva (in campioni).
    double driftCur = 0.0, driftOld = 0.0;
    int    driftXfadeLeft = 0, driftXfadeLen = 1;
    bool   driftInit = false;

    // Consumo.
    uint64_t rng = 0;
    double noiseLp[maxChannels] = {};
    double noiseEnv[maxChannels] = {};
    double holeGain = 1.0;
    int64_t holeCountdown = 0;   // campioni al prossimo buco
    int64_t holeLeft = 0;        // campioni rimasti nel buco in corso
    bool   holeTimerInit = false;

    std::atomic<double> viewDrift { 0.0 }, viewDrift16v { 0.0 }, viewReturn { -1.0 };
    std::atomic<bool> viewFreeze { false }, viewRun { true };
};

} // namespace ritorni
