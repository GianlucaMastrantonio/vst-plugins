// Eco: motore dell'echo a nastro, indipendente da JUCE.
//
// Un nastro con una testina di registrazione e tre testine di lettura a distanze
// fisse. La testina 1 legge dopo il Tempo, la 2 dopo 2 x Tempo, la 3 dopo 3 x Tempo
// (testine a distanze uguali, come nello Space Echo idealizzato; nel RE-201 vero i
// tempi stanno circa come 1 : 1,9 : 2,75, qui si arrotonda a 1 : 2 : 3 perche' tutte le
// testine restino sulla griglia del brano).
//
// Catena di un canale, a ogni campione:
//   eco    = somma delle testine accese (ognuna a livello pieno)
//   ritorno = eco / max(1, numero di testine accese), passato in un passa-alto a 40 Hz
//   scrive = tono[ ingresso * avvio + retroazione * ritorno ], poi saturazione, poi
//            limitatore morbido (trasparente sotto -1 dBFS, mai sopra 0 dBFS)
// Ogni ripetizione passa quindi un'altra volta per tono e saturazione: si scurisce e si
// sporca a ogni giro. Il ritorno e' diviso per il numero di testine accese, cosi' la
// retroazione al 100% resta la soglia dell'autooscillazione con qualsiasi
// combinazione di testine. Sopra il 100% il suono cresce fino al limitatore morbido e
// li' resta: autooscillazione controllata, sempre limitata.
//
// Uscita: originale * (1 - mix) + eco * mix, volume, limitatore di sicurezza finale
// (attacco istantaneo, rilascio 100 ms, canali collegati, soglia -1 dBFS, mai sopra
// 0 dBFS). Con Avvio spento l'originale passa a livello pieno.
//
// Wow e flutter: la lettura di tutte le testine oscilla insieme. Wow a 0,5 Hz e
// flutter a 6,5 Hz; al 100% la velocita' (cioe' l'altezza) si sposta al massimo
// dell'1% con il wow e dello 0,2% con il flutter. Con la casualita' a 0 le due
// oscillazioni sono sinusoidi; salendo, una parte sempre piu' grande diventa un
// percorso casuale liscio con la stessa deviazione massima. Il generatore casuale
// riparte uguale a ogni reset del plugin (non a ogni Avvio: sarebbe un salto di
// lettura, cioe' un click).
//
// Tempo: i cambi piccoli (manopola, tempo dell'host in rampa) fanno scorrere il nastro
// con un doppio lisciamento da 50 ms, come una velocita' che cambia: l'altezza delle
// ripetizioni sale o scende per un momento, senza scalini. I salti oltre il 25%
// passano con una dissolvenza incrociata di 50 ms.
//
// Riga delle testine (facoltativa): una riga di tempi in sedicesimi e una riga di
// testine ("1 1+3 2 s"). A ogni passo dei tempi suonano le testine della voce
// successiva della riga delle testine; le due righe si ripetono per conto loro. Un
// passo con s nella riga dei tempi, o una voce s nella riga delle testine, spegne
// tutte le testine per quel passo. Con la riga dei tempi vuota valgono gli
// interruttori delle tre testine; con la riga dei tempi scritta e quella delle
// testine vuota, a ogni passo che non e' una pausa valgono gli interruttori.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace eco
{

constexpr int    maxChannels = 2;
constexpr int    numHeads    = 3;
constexpr int    maxSteps    = 64;
constexpr double minValue16  = 0.125;    // riga dei tempi: passo minimo, 1/128 di nota
constexpr double maxValue16  = 64.0;     // riga dei tempi: passo massimo, quattro battute in 4/4
constexpr double minTimeMs   = 20.0;
constexpr double maxTimeMs   = 2000.0;
constexpr double minBpmForBuffers = 40.0;
constexpr double maxFeedback = 1.2;
constexpr double offFeedback = 0.9;      // con Avvio spento la retroazione non supera il 90%
constexpr double wowHz       = 0.5;
constexpr double flutterHz   = 6.5;
constexpr double wowMax      = 0.010;    // deviazione di velocita' di picco al 100%
constexpr double flutterMax  = 0.002;
constexpr double loopHpHz    = 40.0;     // passa-alto fisso nel ritorno
constexpr double toneMinHz   = 1000.0;
constexpr double toneOpenHz  = 20000.0;  // da qui in su il tono e' aperto (nessun filtro)
constexpr double satMaxDrive = 6.0;      // saturazione al 100%: tanh(6 x) / 6
constexpr double loopKnee    = 0.8912509381337456;   // -1 dBFS
constexpr double limThreshDb = -1.0;
constexpr double limReleaseS = 0.1;
constexpr double headGlideMs = 5.0;      // accensione e spegnimento delle testine
constexpr double gateMs      = 5.0;      // ingresso nella retroazione (Avvio)
constexpr double timeSmoothS = 0.05;     // ogni stadio del doppio lisciamento del tempo
constexpr double maxGlideRate = 0.1;     // il tempo scorre al massimo di 0,1 campioni a campione
constexpr double jumpRatio   = 0.25;     // salto del tempo oltre il 25%: dissolvenza incrociata
constexpr double jumpFadeS   = 0.05;

constexpr double headRatio (int k) { return (double) (k + 1); }   // k = 0, 1, 2

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };
enum class TimeMode   { ms = 0, sixteenths = 1 };

// Valori del selettore del tempo in sedicesimi.
constexpr int numSyncValues = 14;
double syncValue16 (int index);
std::string syncLabel (int index);   // "3/16", "1⅓/16 (2t)"
int defaultSyncIndex();               // 3/16

// ------------------------------------------------------------------ righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };

// "4 4 2 6", "2t 2t 2t", "1/2 3s": numeri = sedicesimi di ogni passo, t terzina,
// s nessuna testina per quel passo. Separatori: spazi, virgole, punto e virgola.
// Le parole non valide vengono ignorate. Una riga vuota e' valida (size 0).
// False se la riga non e' vuota ma non contiene niente di valido.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);

// Maschera delle testine: bit 0 = testina 1, bit 1 = testina 2, bit 2 = testina 3.
struct HeadsLine { std::array<uint8_t, maxSteps> masks {}; int size = 0; };

// "1 1+3 2 s": testine accese a ogni passo, + per piu' testine insieme, s nessuna.
bool parseHeads (const std::string& text, HeadsLine& out);
std::vector<TokenInfo> describeHeads (const std::string& text);
std::string headsName (int mask);   // "testina 2", "testine 1 e 3", "nessuna testina"
std::string headsShort (int mask);  // "1+3", "s"

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// Durata complessiva dopo la quale le due righe ripartono insieme, in sedicesimi
// (0 se la riga dei tempi e' vuota).
double combinedCycle16 (const TimeLine& t, const HeadsLine& h);

// ------------------------------------------------------------------ curve (anche per i test)

double saturate (double x, double drive);          // drive 0: lineare
double loopSoftLimit (double x);                    // trasparente sotto -1 dBFS, tende a 1
double toneCoefficient (double toneHz, double sr);  // passa-basso a un polo; <= 0 vuol dire aperto
double hpCoefficient (double sr);                   // R del passa-alto a un polo nel ritorno

// ------------------------------------------------------------------ parametri

struct Params
{
    TimeMode mode = TimeMode::sixteenths;
    double timeMs = 375.0;
    double time16 = 3.0;
    bool   heads[numHeads] = { true, false, false };
    double feedback = 0.40;     // 0 .. 1,2
    double wow = 0.15;          // 0 .. 1
    double randomness = 0.0;    // 0 .. 1
    double saturation = 0.25;   // 0 .. 1
    double toneHz = 4000.0;     // toneMinHz .. toneOpenHz
    double mix = 0.30;          // 0 = solo originale, 1 = solo eco
    double outGain = 1.0;       // lineare
    bool   run = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool   refStart = false;    // false: righe dal brano; true: dall'Avvio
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

    // Nel thread audio (copia senza allocare).
    void setTimes (const TimeLine& t);
    void setHeads (const HeadsLine& h) { headsLine = h; stepValid = false; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    double currentTimeSamples() const { return tB; }
    double targetTimeSamples() const { return tTarget; }
    double maxTimeSamples() const { return maxT; }
    double modulationSamples() const { return modNow; }
    int    activeMask() const { return maskNow; }
    double headGain (int k) const { return headG[k]; }
    double tapePeak() const { return tapePeakAll; }       // massimo mai scritto sul nastro
    double limiterMinGain() const { return limMinG; }
    bool   isRunning() const { return running; }
    int    bufferSize() const { return size; }

    // Per il disegno (letti dall'interfaccia).
    int    viewMask() const { return vMask.load (std::memory_order_relaxed); }
    int    viewStep() const { return vStep.load (std::memory_order_relaxed); }     // -1: riga spenta
    long long viewNonRest() const { return vNonRest.load (std::memory_order_relaxed); }
    float  viewStepFrac() const { return vFrac.load (std::memory_order_relaxed); }
    float  viewLevel() const { return vLevel.load (std::memory_order_relaxed); }   // livello sul nastro, lineare
    float  viewFeedback() const { return vFb.load (std::memory_order_relaxed); }
    float  viewTimeMs() const { return vTimeMs.load (std::memory_order_relaxed); }
    bool   viewRunning() const { return vRun.load (std::memory_order_relaxed); }
    float  viewLimiterDb() const { return vLim.load (std::memory_order_relaxed); }

private:
    double readTape (int ch, double delay) const;
    double nextRandom();
    void   locate (double q, const Params& p);

    double sr = 48000.0;
    int channels = 2;
    int size = 0;
    int writePos = 0;
    std::array<std::vector<float>, maxChannels> tape;
    double maxT = 0.0;        // tempo massimo della testina 1, in campioni

    // tempo (campioni della testina 1): doppio lisciamento e dissolvenza per i salti
    double tTarget = 0.0, tA = 0.0, tB = 0.0, tOld = 0.0, lastTarget = 0.0;
    int    xfadeLeft = 0, xfadeLen = 1;
    bool   timeInit = false;

    // wow e flutter
    double wowPh = 0.0, flPh = 0.0;
    double rwA = 0.0, rwB = 0.0, rfA = 0.0, rfB = 0.0;   // estremi dei tratti casuali
    double rwT = 0.0, rfT = 0.0;                          // posizione nel tratto, 0..1
    uint64_t rng = 0;
    double depthS = 0.0, rndS = 0.0, modNow = 0.0;

    // parametri lisciati
    double fbS = 0.0, satS = 0.0, mixS = 0.0, outS = 1.0, dryS = 1.0;
    bool   smoothInit = false;

    // filtri e testine
    double hpY[maxChannels] = {}, hpX[maxChannels] = {}, lp[maxChannels] = {};
    double headG[numHeads] = {};
    int    maskNow = 1;

    // righe
    TimeLine times;
    HeadsLine headsLine;
    std::array<int, maxSteps + 1> nonRestBefore {};
    int    nonRestPerCycle = 0;
    double cycleQ = 1.0;
    bool   stepValid = false;
    int    curTime = 0;
    int64_t curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;

    // orologio e Avvio (come negli altri plugin)
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    double inGate = 1.0;

    // limitatore di sicurezza
    double limT = 0.891, limRel = 0.0, limG = 1.0, limMinG = 1.0;

    double tapePeakAll = 0.0;
    float  levelHold = 0.0f;

    std::atomic<int> vMask { 1 }, vStep { -1 };
    std::atomic<long long> vNonRest { 0 };
    std::atomic<float> vFrac { 0.0f }, vLevel { 0.0f }, vFb { 0.0f }, vTimeMs { 0.0f }, vLim { 0.0f };
    std::atomic<bool> vRun { true };
};

} // namespace eco
