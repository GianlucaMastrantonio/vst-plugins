// Distorsioni: motore dell'effetto, indipendente da JUCE.
//
// Quattro tipi di distorsione, per qualunque sorgente:
// - armoniche: aggiunge esattamente le armoniche scritte in una riga ("2 3:-6 5:-12"),
//   con polinomi di Chebyshev applicati al segnale diviso per il suo inviluppo, cosi'
//   un seno produce le armoniche chieste a qualunque volume;
// - crossover: distorce solo i valori vicini allo zero, sotto una soglia; i suoni forti
//   restano quasi puliti, le code che si spengono si sgretolano;
// - ripiegamento: l'onda che supera il limite viene ripiegata su se stessa un numero
//   scelto di volte (wavefolding), anche questo indipendente dal volume;
// - fase: il suono modula il proprio ritardo, piegando il timbro senza saturare.
// La quantita' puo' essere fissa o seguire un pattern (riga dei tempi in sedicesimi e
// riga delle quantita' 0..100 con ~ per scivolare), e puo' seguire ogni nota con una
// curva disegnata che riparte a ogni attacco. Armoniche, crossover e ripiegamento
// lavorano a 4 volte la frequenza di campionamento. La latenza e' costante.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace dist
{

constexpr int    maxSteps      = 64;
constexpr int    maxHarmonics  = 8;     // dalla 2a alla 9a
constexpr int    maxCurvePoints = 16;
constexpr int    maxChannels   = 2;
constexpr double minValue16    = 0.125;
constexpr double maxValue16    = 64.0;
constexpr int    osFactor      = 4;
constexpr int    firTaps       = 257;   // latenza del sovracampionamento: (257-1)/4 = 64 campioni
constexpr double phaseMaxMs    = 2.5;   // escursione massima del ritardo nel tipo fase

enum class Type       { harmonics = 0, crossover = 1, fold = 2, phase = 3 };
enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

// ------------------------------------------------------------- righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct HarmonicList
{
    std::array<int, maxHarmonics> order {};
    std::array<double, maxHarmonics> gainDb {};
    int size = 0;
};

// "2 3:-6 5:-12": numero dell'armonica (2..9), dopo i due punti il volume in dB
// rispetto alla nota (da -60 a 0). Un'armonica ripetuta vale l'ultima.
bool parseHarmonics (const std::string& text, HarmonicList& out);
std::vector<TokenInfo> describeHarmonics (const std::string& text);

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s passo pulito.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

struct AmountStep { double value = 1.0; bool glide = false; };   // 0..1
struct AmountLine { std::array<AmountStep, maxSteps> steps {}; int size = 0; };

// "0 100~ 40": quantita' da 0 a 100; ~ (prima o dopo il numero) fa scivolare dal
// valore del passo precedente a questo durante il passo.
bool parseAmounts (const std::string& text, AmountLine& out);
std::vector<TokenInfo> describeAmounts (const std::string& text);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// Curva di "segue la nota": punti (x 0..1 del tempo della curva, y 0..1), x crescente,
// il primo a x = 0 e l'ultimo a x = 1.
struct Curve
{
    std::array<double, maxCurvePoints> x {}, y {};
    int size = 0;
};
bool parseCurve (const std::string& text, Curve& out);    // "0:0 0.3:1 1:1"
std::string curveToString (const Curve& c);
double curveValue (const Curve& c, double x01);

// ------------------------------------------------------------------ funzioni

// Curve di trasferimento (per i test e per il disegno). x e' il segnale gia' diviso
// per l'inviluppo (armoniche e ripiegamento) o il segnale vero (crossover).
double harmonicsShape (double xn, const HarmonicList& h, double amount);   // senza la nota
double crossoverShape (double x, double threshold, double amount);
double foldShape (double xn, int folds, double symmetry, double amount);

// ------------------------------------------------------------------ parametri

struct Params
{
    Type   type = Type::harmonics;
    double amount = 0.5;          // 0..1
    double threshold = 0.0316;    // crossover, lineare
    int    folds = 2;             // 1..8
    double symmetry = 0.0;        // -1..1
    double colourHz = 300.0;      // fase: taglio del segnale che comanda il ritardo
    bool   usePattern = false;
    bool   followNote = false;
    double curveMs = 400.0;
    double sensitivityDb = 9.0;
    double toneHz = 20000.0;      // passa basso dopo la distorsione (20000 = spento)
    double mix = 1.0;             // 0..1
    bool   compensate = true;
    double outGain = 1.0;         // lineare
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
    Engine();
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setHarmonics (const HarmonicList& h) { harmonics = h; }
    void setTimes (const TimeLine& t) { times = t; }
    void setAmounts (const AmountLine& a) { amounts = a; }
    void setCurve (const Curve& c) { curve = c; }

    int latencySamples() const { return latency; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    const std::vector<int>& lastOnsets() const { return onsets; }
    double lastAmount() const { return lastAmountValue; }
    bool isRunning() const { return running; }

    // Per il disegno.
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewAmountStep() const { return viewAmountIdx.load (std::memory_order_relaxed); }
    double viewAmount() const { return viewAmountVal.load (std::memory_order_relaxed); }
    double viewCurvePos() const { return viewCurveX.load (std::memory_order_relaxed); }
    // Ultimi campioni d'uscita (canale sinistro) per il piccolo oscilloscopio.
    static constexpr int scopeSize = 512;
    void copyScope (float* dest) const;

private:
    struct Fir
    {
        std::vector<double> h;   // firTaps coefficienti
    };

    struct Channel
    {
        // sovracampionamento
        std::vector<double> upHist;      // storia dell'ingresso per l'interpolazione
        int upPos = 0;
        std::vector<double> downHist;    // storia del segnale a 4x per la decimazione
        int downPos = 0;
        // inviluppo con tenuta (a 4x)
        std::vector<double> qVal; std::vector<int64_t> qIdx;
        int qHead = 0, qTail = 0;
        int64_t osIndex = 0;
        double env = 0.0;
        // ritardi a frequenza base
        std::vector<double> dryLine;     // per allineare l'originale e per il tipo fase
        int dryPos = 0;
        std::vector<double> wetDelay;    // per portare i tipi a 4x alla latenza comune
        int wetPos = 0;
        // fase
        double modLp = 0.0, phaseEnv = 0.0;
        // dopo la distorsione
        double dcX = 0.0, dcY = 0.0, tone = 0.0, toneDry = 0.0;
    };

    double upsampleTap (Channel& c, int phase) const;
    void   pushUp (Channel& c, double x);
    double pushDown (Channel& c, double v, bool compute);
    double holdEnvelope (Channel& c, double v);

    double sr = 48000.0;
    int channels = 2;
    int latency = 64;
    int phaseCentre = 120;          // campioni di escursione del tipo fase
    int holdLen = 1;                // campioni a 4x della tenuta dell'inviluppo
    double envRelease = 0.0;        // coefficiente a 4x
    Fir fir;
    std::array<Channel, maxChannels> ch;

    HarmonicList harmonics;
    TimeLine times;
    AmountLine amounts;
    Curve curve;

    // compensazione del volume
    // compensazione: per ogni livello di quantita' (21 gradini da 0 a 1) la potenza
    // dell'originale e quella del suono distorto, misurate quando la quantita' passa di li'.
    // Il guadagno si legge alla quantita' di adesso: niente ritardo quando il pattern salta.
    static constexpr int compBuckets = 21;
    std::array<double, compBuckets> bucketDry {}, bucketWet {}, bucketFill {};
    double compGain = 1.0, amtOutPrev = 0.0;
    // pesi lisciati; il peso dell'effetto e' ritardato della latenza, come l'audio
    double wetW = 0.0, amountS = 0.0;
    std::vector<double> wLine, amtLine;   // peso dell'effetto e quantita', ritardati della latenza
    int wPos = 0;

    // attacchi
    double fastEnv = 0.0, slowEnv = 0.0;
    int64_t sinceOnset = 1 << 30;
    int holdoff = 0;

    // orologio del pattern
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0;
    int64_t curGlobal = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;

    double lastAmountValue = 0.0;
    std::vector<int> stepStarts, onsets;

    std::array<float, scopeSize> scope {};
    std::atomic<int> scopePos { 0 };
    std::atomic<int> viewStepIdx { -1 }, viewAmountIdx { -1 };
    std::atomic<double> viewAmountVal { 0.0 }, viewCurveX { -1.0 };
};

} // namespace dist
