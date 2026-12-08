// Vocali: motore dell'effetto, indipendente da JUCE.
//
// Un filtro a formanti che fa "parlare" il suono che passa. Cinque passa banda in
// parallelo (filtri a variabili di stato in forma TPT, picco normalizzato a 1) si
// mettono sulle formanti di una vocale, prese dalla tabella delle formanti del manuale
// di Csound (voce di tenore: frequenza, larghezza di banda, livello).
// Due righe sfasano fra loro: una riga di tempi in sedicesimi (t terzina, s passo senza
// filtro) e una riga di vocali (a e i o u, ~ scivola dalla vocale prima durante il passo).
// "Voce" sposta tutte le formanti dall'uomo al bambino e oltre, "Nettezza" stringe o
// allarga le formanti. Una compensazione approssimata tiene il volume vicino a quello
// dell'originale.

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace vocali
{

constexpr int    maxSteps    = 64;
constexpr int    maxChannels = 2;
constexpr int    numFormants = 5;
constexpr int    numVowels   = 5;
constexpr double minValue16  = 0.125;
constexpr double maxValue16  = 64.0;
constexpr double restFadeMs  = 5.0;    // rampa lineare delle s
constexpr double runFadeMs   = 10.0;   // rampa lineare di Avvio
constexpr double maxCompDb   = 12.0;   // tetto della compensazione
constexpr double limThreshDb = -1.0;   // limitatore di sicurezza: soglia
constexpr double limReleaseS = 0.1;    // limitatore di sicurezza: rilascio
constexpr double compTrimDb  = 1.4;    // correzione misurata della formula (vedi compensationGain)

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

// --------------------------------------------------------------- dati delle vocali

struct Formant { double hz, bw, db; };
struct VowelData { char name; std::array<Formant, numFormants> f; };

// a e i o u, nell'ordine. Tabella del manuale di Csound, voce di tenore.
const VowelData& vowelData (int v);
char vowelName (int v);

// Fattore della manopola Voce: 2^(voce/100), voce da -100 a +100.
double voiceFactor (double voce);
// Fattore sulle larghezze della manopola Nettezza (0..100): 2^((50-n)/25).
double clarityBwFactor (double nettezza01x100);

// Formanti pronte per il filtro: frequenza, larghezza, guadagno lineare.
struct FormantSet
{
    std::array<double, numFormants> hz {}, bw {}, gain {};
};
// Vocale v con voce e nettezza applicate; frequenze limitate sotto 0,45 * sr.
// Sono i valori della tabella (nominali).
FormantSet vowelFormants (int v, double voce, double nettezza, double sr);

// I cinque passa banda sono in parallelo: le gonne di una formante spostano un poco il
// picco delle vicine. La correzione sposta la frequenza di ogni filtro finche' i picchi
// della risposta complessiva cadono sulle frequenze della tabella. I guadagni restano
// quelli della tabella, come in Csound, dove i livelli sono quelli di ogni formante.
// Si calcola a voce 0; i fattori valgono per ogni voce, perche' la voce sposta la
// risposta intera in scala logaritmica. Una formante senza picco proprio (coperta dalla
// vicina) resta dov'e'.
struct Correction { std::array<double, numFormants> hz {}; };
Correction formantCorrection (int v, double nettezza, double sr);
// Valori dati ai filtri: nominali con la correzione.
FormantSet filterFormants (int v, double voce, double nettezza, double sr);
FormantSet applyCorrection (FormantSet s, const Correction& c, double sr);
// Interpolazione: frequenze e larghezze in scala logaritmica, livelli in dB. t da 0 a 1.
FormantSet interpolate (const FormantSet& a, const FormantSet& b, double t);
// Compensazione di volume (guadagno lineare, limitato a +12 dB) per rumore rosa.
double compensationGain (const FormantSet& s);
// Risposta complessiva del banco (senza compensazione) alla frequenza f.
double bankResponse (const FormantSet& s, double f, double sr);

// ------------------------------------------------------------- righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };

// "4 2 2", "2t 2t 2t", "1/2 4s": numeri = sedicesimi, t terzina, s passo senza filtro.
bool parseTimes (const std::string& text, TimeLine& out);
std::vector<TokenInfo> describeTimes (const std::string& text);
double timesSum16 (const TimeLine& t);
int nonRestCount (const TimeLine& t);

struct VowelStep { int vowel = 0; bool glide = false; };
struct VowelLine { std::array<VowelStep, maxSteps> steps {}; int size = 0; };

// "a o i ~u e" oppure attaccate "aoi~ue". ~ prima della vocale: ci arriva scivolando.
bool parseVowels (const std::string& text, VowelLine& out);
std::vector<TokenInfo> describeVowels (const std::string& text);

// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);

// ------------------------------------------------------------------ parametri

struct Params
{
    double voce = 0.0;          // -100..+100
    double nettezza = 50.0;     // 0..100
    double glide = 1.0;         // 0..1, durata della scivolata in frazione del passo
    double mix = 1.0;           // 0..1
    double outGain = 1.0;       // lineare
    bool   compensate = true;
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
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setTimes (const TimeLine& t);
    void setVowels (const VowelLine& v) { vowels = v; stepValid = false; }

    // Elabora sul posto. io[ch][n], numChannels 1 o 2.
    void process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t);

    // Per i test.
    const std::vector<int>& lastStepStarts() const { return stepStarts; }
    const FormantSet& lastFormants() const { return cur; }
    double lastFilterWeight() const { return restW * runW; }
    double lastComp() const { return compG; }
    double limiterMinGain() const { return limMinG; }
    bool isRunning() const { return running; }

    // Per il disegno.
    int viewStep() const { return viewStepIdx.load (std::memory_order_relaxed); }
    int viewVowelStep() const { return viewVowelIdx.load (std::memory_order_relaxed); }
    int viewCycleBase() const { return viewBase.load (std::memory_order_relaxed); }
    int viewFromVowel() const { return viewFrom.load (std::memory_order_relaxed); }
    int viewToVowel() const { return viewTo.load (std::memory_order_relaxed); }
    double viewGlideFrac() const { return viewFrac.load (std::memory_order_relaxed); }
    double viewWeight() const { return viewW.load (std::memory_order_relaxed); }
    double viewComp() const { return viewCompVal.load (std::memory_order_relaxed); }
    FormantSet viewFormants() const
    {
        FormantSet s;
        for (int i = 0; i < numFormants; ++i)
        {
            s.hz[(size_t) i] = viewHz[(size_t) i].load (std::memory_order_relaxed);
            s.bw[(size_t) i] = viewBw[(size_t) i].load (std::memory_order_relaxed);
            s.gain[(size_t) i] = viewGain[(size_t) i].load (std::memory_order_relaxed);
        }
        return s;
    }

private:
    struct Band { double ic1 = 0.0, ic2 = 0.0; };
    struct Channel { std::array<Band, numFormants> b {}; };

    double sr = 48000.0;
    int channels = 2;
    std::array<Channel, maxChannels> ch;

    TimeLine times;
    VowelLine vowels;
    std::array<int, maxSteps + 1> nonRestBefore {};
    int nonRestPerCycle = 0;

    // forma corrente: logaritmi di frequenza e larghezza, livello in dB
    std::array<double, numFormants> curLogHz {}, curLogBw {}, curDb {};
    FormantSet cur;
    double compG = 1.0;
    bool   shapeValid = false;
    double restW = 1.0, runW = 1.0;
    double restFrom = 0.0, restTo = 0.0;
    std::array<Correction, numVowels> corr {};
    double corrN = -1.0, corrSr = 0.0;
    bool   paramsValid = false;
    double mixS = 1.0, outS = 1.0;
    // limitatore di sicurezza in fondo alla catena (sempre attivo, senza latenza)
    double limG = 1.0, limRel = 0.0, limT = 0.891;
    double limMinG = 1.0;   // per i test: guadagno minimo applicato dall'ultimo reset

    // passo corrente
    int    fromVowel = 0, toVowel = 0;
    bool   stepGlide = false, stepRest = false;

    // orologio del pattern
    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    bool   stepValid = false;
    int    curTime = 0;
    int64_t curGlobal = 0, curNonRest = 0;
    double stepStartQ = 0.0, stepLenQ = 1.0;
    double glideFracNow = 1.0;

    std::vector<int> stepStarts;

    std::atomic<int> viewStepIdx { -1 }, viewVowelIdx { -1 }, viewBase { 0 }, viewFrom { 0 }, viewTo { 0 };
    std::atomic<double> viewFrac { 1.0 }, viewW { 1.0 }, viewCompVal { 1.0 };
    std::array<std::atomic<double>, numFormants> viewHz {}, viewBw {}, viewGain {};
};

} // namespace vocali
