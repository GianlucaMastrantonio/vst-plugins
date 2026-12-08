// Raffica: motore DSP, indipendente da JUCE.
//
// Cattura sincronizzata al tempo dell'host (Interval + Offset) e, a ogni cattura,
// una raffica lunga quanto la lunghezza totale, fatta di fette di lunghezza
// variabile. Ogni fetta riparte dal punto di cattura. Le lunghezze delle fette
// vengono da un pattern scritto dall'utente (in sedicesimi, ripetuto ciclicamente
// oppure suonato una volta sola) o da una curva fra una lunghezza iniziale e una
// finale. Tutto e' deterministico.
//
// Unita': le posizioni musicali sono in quarti (ppq), le lunghezze scelte
// dall'utente in sedicesimi (1 sedicesimo = 0.25 quarti). I bordi delle fette
// sono posizioni musicali: seguono anche i cambi di tempo durante una raffica.
//
// Avvio (dalla 0.4): spento, niente catture e segnale pulito (la raffica in corso si
// spegne con una dissolvenza); acceso, le catture ripartono dal punto scelto con
// "quantizza avvio". Con riferimento "brano" le catture seguono la griglia del brano,
// con riferimento "avvio" la griglia riparte dal momento dell'attivazione.
// In fondo alla catena, nel plugin, un limitatore di sicurezza (SafetyLimiter).

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace raffica
{

enum class MixMode    { mix = 0, insert = 1, gate = 2 };
enum class BurstMode  { pattern = 0, curve = 1 };
enum class Shape      { linear = 0, exponential = 1 };
enum class PatternEnd { repeat = 0, normal = 1 };
enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

constexpr int    maxChannels   = 2;
constexpr int    maxPatternLen = 64;
constexpr int    maxSlices     = 4096;
constexpr double minSlice16    = 0.125;  // 1/128 di nota
constexpr double maxSlice16    = 16.0;   // una battuta in 4/4
constexpr double minBpmForBuffers = 30.0;
constexpr double runFadeMs     = 10.0;   // dissolvenza di Avvio (minimo, anche per la raffica in corso)
constexpr double limThreshDb   = -1.0;   // limitatore di sicurezza: soglia
constexpr double limReleaseS   = 0.1;    // limitatore di sicurezza: rilascio

struct Params
{
    double     intervalQ    = 4.0;   // ogni quanto cattura, in quarti (Interval come valore di nota)
    int        intervalBars = 0;     // se > 0: Interval in battute (1, 2, 4), allineato alle battute
    double     offsetQ      = 2.0;   // spostamento della cattura, in quarti
    double     totalQ       = 2.0;   // lunghezza totale della raffica, in quarti
    BurstMode  mode         = BurstMode::pattern;
    PatternEnd patternEnd   = PatternEnd::repeat;
    double     curveStart16 = 4.0;   // lunghezza della prima fetta (sedicesimi)
    double     curveEnd16   = 0.5;   // lunghezza dell'ultima fetta (sedicesimi)
    Shape      shape        = Shape::exponential;
    MixMode    mix          = MixMode::insert;
    double     fadeMs       = 2.0;   // dissolvenza ai bordi delle fette
    bool       run          = true;  // Avvio
    StartQuant startQuant   = StartQuant::sixteenth;
    bool       refStart     = false; // false: catture dalla griglia del brano; true: dall'Avvio
};

struct Transport
{
    bool    playing = false;
    double  ppq     = 0.0;    // posizione all'inizio del blocco, in quarti
    double  bpm     = 120.0;
    double  barQ    = 4.0;    // durata della battuta corrente, in quarti
    bool    hasBarStart = false;
    double  barStartPpq = 0.0;  // inizio dell'ultima battuta, dall'host
    bool    hasBarCount = false;
    int64_t barCount    = 0;    // numero della battuta, se l'host lo fornisce
};

struct Pattern
{
    std::array<double, maxPatternLen> values16 {};
    std::array<bool, maxPatternLen>   reverse {};   // fetta suonata al contrario
    std::array<bool, maxPatternLen>   silent {};    // fetta di silenzio
    int size = 0;
};

// Legge un pattern come "3 3 2", "4,2,1,1", "1/2 1/2 3", "2t 2t 2t", "2 2r" o
// "2 2s". Il suffisso t indica la terzina (Nt vale N x 2/3 sedicesimi), r la fetta
// al contrario, s la fetta di silenzio (con s la r viene ignorata); si combinano in
// qualunque ordine ("2tr", "2rt", "1/2r", "2ts").
// Valori fuori da [minSlice16, maxSlice16] vengono limitati; token non validi
// vengono ignorati. Restituisce false se non resta nessun valore valido.
bool parsePattern (const std::string& text, Pattern& out);

// Somma delle lunghezze del pattern, in sedicesimi.
double patternSum16 (const Pattern& pat);

// Scrive un numero di sedicesimi come intero o numero misto, con le frazioni come
// simboli: "8", "6½", "5⅓", "⅔" (senza "/16", da aggiungere dopo). Solo se manca il
// simbolo: "6 1/12".
std::string formatSixteenths (double value16);

// Traduzione dal vivo del pattern: cosa il plugin ha capito di ogni parola. Le
// parole che parsePattern ignora hanno ok = false e il motivo in what.
struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};
std::vector<TokenInfo> describePattern (const std::string& text);

// Calcola i bordi delle fette di una raffica, in quarti dall'inizio della raffica.
// startsQ[0] = 0, startsQ[n] = fine della parte suonata (al massimo totalQ; prima
// se il pattern e' suonato una volta sola e finisce prima). La fetta k va da
// startsQ[k] a startsQ[k+1]. maxSliceQ limita ogni fetta. Se reversed non e'
// nullo, reversed[k] dice se la fetta k suona al contrario (mai la prima, che e'
// l'originale; mai nel modo Curva). Se silent non e' nullo, silent[k] dice se la
// fetta k e' silenzio (anche la prima). Restituisce n.
int buildSchedule (const Params& p, const Pattern& pat, double maxSliceQ,
                   double* startsQ, int maxStarts, bool* reversed = nullptr,
                   bool* silent = nullptr);

// Stato per l'interfaccia, aggiornato a ogni blocco.
struct UiState
{
    std::atomic<bool>   playing  { false };
    std::atomic<bool>   active   { false };  // c'e' una raffica che suona
    std::atomic<int>    slice    { 0 };      // fetta che suona
    std::atomic<double> posQ     { 0.0 };    // posizione nella raffica, in quarti
    std::atomic<double> nextQ    { 0.0 };    // quanto manca alla prossima cattura, in quarti
    std::atomic<bool>   running  { true };   // Avvio acceso e partito
    std::atomic<bool>   pending  { false };  // Avvio acceso, in attesa del punto quantizzato
};

// Limitatore di sicurezza in fondo alla catena: attacco istantaneo, rilascio di
// 100 ms, canali collegati. Sotto la soglia (-1 dBFS) il guadagno resta 1 e il suono
// non cambia; l'uscita non supera mai 0 dBFS.
class SafetyLimiter
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* const* io, int numChannels, int numSamples);
    double minGain() const { return gMin; }   // guadagno piu' basso dall'ultimo reset

private:
    double thr = 0.891, rel = 0.0, g = 1.0, gMin = 1.0;
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setPattern (const Pattern& p) { pattern = p; }

    // Elabora il blocco sul posto. io[ch][n], ch < numChannels <= maxChannels.
    void process (float* const* io, int numChannels, int numSamples,
                  const Params& p, const Transport& t);

    // Per i test: campioni (dall'inizio di process) in cui sono partite raffiche
    // nell'ultimo blocco.
    const std::vector<int>& lastTriggers() const { return triggers; }

    UiState ui;

private:
    struct Voice
    {
        std::array<std::vector<float>, maxChannels> capture;
        std::vector<double> startsQ;   // maxSlices + 1
        std::vector<char>   reversed;  // maxSlices
        std::vector<char>   silent;    // maxSlices
        int    nSlices    = 0;
        double startPpq   = 0.0;   // posizione della cattura
        double posQ       = 0.0;   // posizione nella raffica (ultimo campione)
        int    pos        = 0;     // campioni dall'inizio della raffica
        int    k          = 0;
        int    sliceStart = 0;     // campione in cui e' iniziata la fetta k
        bool   active     = false;
        bool   releasing  = false;
        bool   fadeInFirst = false;  // parte mentre un'altra raffica si spegne
        int    relPos     = 0;
        int    relLen     = 1;
    };

    // Griglia delle catture valida per un blocco.
    struct Grid
    {
        bool    bars = false;
        double  intervalQ = 4.0, offsetQ = 0.0, barQ = 4.0, barStartPpq = 0.0;
        double  originQ = 0.0;   // inizio della griglia (riferimento avvio, senza battute)
        int     m = 1;
        int64_t barCount = 0;

        int64_t index (double ppq) const;
        double  next (double ppq) const;   // quarti alla prossima cattura
    };

    void trigger (const Params& p, double ppq, double bpm);
    void releaseAll (int length = -1);

    double sr = 48000.0;
    int channels = 2;
    int capacity = 0;
    int fadeSamples = 0;
    std::array<Voice, 2> voices;
    Pattern pattern;

    bool    synced = false;
    int64_t prevIndex = 0;
    double  expectedPpq = 0.0;
    double  lastIntervalQ = 0.0, lastOffsetQ = 0.0;
    int     lastIntervalBars = -1;

    // Conteggio delle battute quando l'host non lo fornisce.
    int64_t barCounter = 0;
    double  lastBarStart = 0.0;

    // Avvio.
    bool    running = true, pendingStart = false, originByStart = false, wasPlaying = false;
    bool    gainInit = false;
    double  startAtQ = 0.0, originQ = 0.0, runGain = 1.0;

    std::vector<int> triggers;
};

} // namespace raffica
