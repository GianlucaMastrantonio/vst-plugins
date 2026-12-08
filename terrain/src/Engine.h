// Terreno: motore dell'effetto, indipendente da JUCE.
//
// Il suono cammina su una superficie. Due coordinate ricavate dal segnale individuano un
// punto (u, v) e l'uscita aggiunge al segnale l'altezza del terreno in quel punto:
//
//     uscita = g x + Profondita' * A * forma(u, v)
//
// - x e' il segnale, g il guadagno di Cammino, u = 4 g x;
// - v viene dal segnale ritardato di qualche millisecondo (oppure dal suo inviluppo, oppure,
//   nel modo "Coordinate", dal canale destro);
// - forma(u, v) = finestra(r) * (terreno(p) - terreno(origine)), dove p e' il punto ruotato e
//   spostato e finestra(r) = r^2 / (r^2 + r0^2): vale zero al centro ed e' piatta li' vicino,
//   quindi in silenzio l'uscita e' zero e le note deboli passano quasi pulite;
// - A = 0,5: con Profondita' al 100% il terreno aggiunge al massimo mezzo fondo scala.
//
// La parte non lineare (la forma) si calcola sovracampionata (2x, 4x, 8x) con filtri IIR
// polifase a semibanda, a fase minima e con pochi campioni di ritardo; la parte lineare g x
// non passa dai filtri ed e' ritardata degli stessi campioni (latenza riportata all'host).
// Dopo il ritorno alla frequenza del progetto la forma passa da un filtro che toglie la
// componente continua.
//
// Il pattern ha due righe che scorrono per conto loro, come in Nastro:
// - tempi in sedicesimi (t terzina, frazioni, s = pausa: per quel passo il terreno tace e
//   passa il suono pulito);
// - terreni, numeri da 1 a 6; "5~" = durante il passo ci si arriva scivolando, come le
//   velocita' di Nastro: si parte dal terreno con cui e' finito il passo prima e si arriva al
//   terreno 5 alla fine del passo. Dopo una pausa si parte dal suono pulito; quando il
//   pattern parte, il terreno di prima e' quello scelto nel menu.
// La riga dei terreni avanza di uno a ogni passo che non e' una pausa.

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace terreno
{

constexpr int    maxSteps     = 64;
constexpr int    maxChannels  = 2;
constexpr int    numTerrains  = 6;
constexpr double minValue16   = 0.125;
constexpr double maxValue16   = 64.0;
constexpr double walkScale    = 4.0;    // u = walkScale * g * x
constexpr double formAmp      = 0.5;    // ampiezza massima della forma (fondo scala = 1)
constexpr double windowR0     = 0.3;    // raggio della zona quasi pulita attorno al centro
constexpr double shiftScale   = 2.0;    // Spostamento 1 = due unita' del terreno
constexpr double maxDelayMs   = 20.0;
constexpr double minDelayMs   = 0.05;
constexpr double limThreshDb  = -1.0;   // limitatore di sicurezza: soglia
constexpr double limReleaseS  = 0.1;    // limitatore di sicurezza: rilascio
constexpr int    trailSize    = 512;    // punti della scia per il disegno
constexpr int    trailDecim   = 8;      // un punto ogni 8 campioni

enum class Terrain    { waves = 0, steps = 1, ridges = 2, spiral = 3, noise = 4, hill = 5 };
enum class YSource    { delay = 0, envelope = 1 };
enum class StereoMode { separate = 0, coordinates = 1 };
enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

const char* terrainName (int index);   // "Onde", "Gradini", ...

// ------------------------------------------------------------- righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };

// "4 4 8", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s pausa.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

struct TerrainStep { int terrain = 0; bool glide = false; };   // terrain 0..5
struct TerrainLine { std::array<TerrainStep, maxSteps> steps {}; int size = 0; };

// "1 3 5~": numeri da 1 a 6, ~ (prima o dopo il numero) = ci arriva scivolando dal terreno di prima.
bool parseTerrains (const std::string& text, TerrainLine& out);
std::vector<TokenInfo> describeTerrains (const std::string& text);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// ------------------------------------------------------------------- terreni

// Altezza del terreno t nel punto (a, b), tra -1 e 1. shape: controllo di forma 0..1.
double terrainHeight (int t, double a, double b, double shape);

// Finestra attorno al centro: 0 al centro, piatta li' vicino, verso 1 lontano.
inline double centreWindow (double r2) { return r2 / (r2 + windowR0 * windowR0); }

// ------------------------------------------------------- sovracampionamento

// Filtro IIR polifase a semibanda (due rami di passatutto del primo ordine), come in hiir.
// Coefficienti per l'attenuazione (dB) e la banda di transizione (frazione della frequenza
// di campionamento piu' alta) richieste.
std::vector<double> designHalfband (double attenuationDb, double transition);

class Upsampler2x
{
public:
    void setCoefs (const std::vector<double>& c);
    void reset();
    void process (double in, double& out0, double& out1);
private:
    std::vector<double> coefs, x1, y1;
};

class Downsampler2x
{
public:
    void setCoefs (const std::vector<double>& c);
    void reset();
    double process (double in0, double in1);
private:
    std::vector<double> coefs, x1, y1;
};

// Catena 2x, 4x o 8x per un canale.
class Oversampler
{
public:
    static constexpr int maxStages = 3;
    void setup (int stages);               // 1, 2 o 3
    void reset();
    int factor() const { return 1 << stages; }
    // Un campione in ingresso -> factor() campioni in out.
    void up (double in, double* out);
    // factor() campioni -> un campione.
    double down (const double* in);
    // Ritardo di fase (in campioni alla frequenza del progetto) della catena su e giu' a f/sr.
    static double phaseDelay (int stages, double freqOverSr);
private:
    int stages = 2;
    std::array<Upsampler2x, maxStages> ups;
    std::array<Downsampler2x, maxStages> downs;
    std::array<double, 8> tmpA {}, tmpB {};
};

// ------------------------------------------------------------------ parametri

struct Params
{
    int    terrain = 0;               // terreno con il pattern spento
    double depth = 0.7;               // Profondita' 0..1
    double walkDb = 0.0;              // Cammino in dB
    std::array<double, numTerrains> shape { 0.4, 0.3, 0.5, 0.4, 0.4, 0.6 };
    double rotationDeg = 0.0;         // -180..180
    double shiftX = 0.0, shiftY = 0.0;   // -1..1
    double spreadDeg = 0.0;           // Allarga 0..90
    YSource ySource = YSource::delay;
    double delayMs = 1.0;
    StereoMode stereo = StereoMode::separate;
    int    qualityStages = 2;         // 1 = 2x, 2 = 4x, 3 = 8x
    double mix = 1.0;                 // 0..1
    bool   compensate = true;
    double volumeDb = 0.0;
    double fadeMs = 3.0;
    bool   pattern = false;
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
    void setTimes (const TimeLine& t);
    void setTerrains (const TerrainLine& t) { terrains = t; stepValid = false; }

    // Ritardo (campioni) per la qualita' data, uguale alla latenza dichiarata all'host.
    int latencyFor (int qualityStages) const;

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    bool isRunning() const { return running; }
    double limiterMinGain() const { return limMinG; }
    double compensationGain() const { return compGain; }
    int currentLatency() const { return latency; }
    std::array<double, numTerrains> currentWeights() const { return weights; }

    // Per il disegno.
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewTerrainStep() const { return viewTerrainIdx.load (std::memory_order_relaxed); }
    float viewStepFrac() const { return viewFrac.load (std::memory_order_relaxed); }
    float viewWeight (int t) const { return viewW[(size_t) t].load (std::memory_order_relaxed); }
    float viewGate() const { return viewGateV.load (std::memory_order_relaxed); }
    // Scia: gli ultimi punti (u, v) del primo canale. Restituisce quanti punti ha scritto.
    int copyTrail (float* u, float* v, int maxPoints) const;
    int trailPosition() const { return trailWrite.load (std::memory_order_relaxed); }

private:
    void computeTargets (double q, std::array<double, numTerrains>& target, double& restTarget) const;
    void startWeightFade (double fadeSmp);

    double sr = 48000.0;
    int channels = 2;

    // sovracampionamento e ritardi
    std::array<Oversampler, maxChannels> overX;          // per portare su il segnale
    std::array<Oversampler, maxChannels> overF;          // per riportare giu' la forma
    int stagesNow = 2;
    int latency = 0;
    std::array<int, 4> latencyTable {};
    std::array<std::vector<double>, maxChannels> delayBuf;   // x sovracampionato, per v
    int delayMask = 0;
    int64_t delayPos = 0;
    std::array<std::vector<double>, maxChannels> dryBuf;   // x alla frequenza del progetto
    int dryPos = 0;
    std::array<double, maxChannels> env {}, envPrev {}, dcX {}, dcY {};

    // parametri levigati
    double sDepth = 0.7, sWalk = 1.0, sMix = 1.0, sVol = 1.0, sDelay = 1.0;
    double sRot = 0.0, sSpread = 0.0, sShiftX = 0.0, sShiftY = 0.0;
    std::array<double, numTerrains> sShape {};
    bool smoothInit = false;

    // terreni e dissolvenze
    std::array<double, numTerrains> weights {}, fadeFrom {};
    double fadeLeft = 0.0, fadeLen = 1.0;
    double restGate = 1.0;      // 0 in una pausa
    double effectGate = 1.0;    // 0 con Avvio spento o in attesa dell'avvio
    int lastTerrainParam = -1;
    std::array<double, numTerrains> lastTarget {};
    bool lastTargetValid = false;
    std::array<double, numTerrains> glideFrom {};   // terreni all'inizio del passo, per "~"
    bool glideFromClean = false;                    // il passo prima era una pausa: si parte dal pulito

    // compensazione e limitatore
    double powIn = 0.0, powOut = 0.0, compGain = 1.0;
    double limG = 1.0, limRel = 0.0, limT = 0.891, limMinG = 1.0;

    // pattern
    TimeLine times;
    TerrainLine terrains;
    std::array<int, maxSteps + 1> nonRestBefore {};
    int nonRestPerCycle = 0;
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0, curTerrain = -1;
    int64_t curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    bool   wasPatternOn = false;
    std::vector<int> stepStarts;

    // disegno
    std::array<float, trailSize> trailU {}, trailV {};
    std::atomic<int> trailWrite { 0 };
    int trailCounter = 0;
    std::atomic<int> viewStepIdx { -1 }, viewTerrainIdx { -1 };
    std::atomic<float> viewFrac { 0.0f }, viewGateV { 1.0f };
    std::array<std::atomic<float>, numTerrains> viewW {};
};

} // namespace terreno
