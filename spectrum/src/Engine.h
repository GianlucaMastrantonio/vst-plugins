// Spettro: motore DSP spettrale, indipendente da JUCE.
//
// Il suono viene scomposto in frequenze (STFT con finestre sovrapposte di 4), manipolato
// e ricomposto. Quattro sezioni in catena, ognuna attivabile:
// 1. Fotografie a pattern: sui punti di una riga di tempi ("4", "3 3 2", "2s 2"...) lo
//    spettro viene fotografato e resta tenuto fino alla fotografia successiva. Le fasi
//    avanzano con la frequenza di ogni componente (niente suono metallico da fase ferma)
//    e i bin di una stessa componente restano agganciati fra loro.
// 2. Armoniche piu' forti: tiene solo le N componenti piu' forti di ogni finestra.
// 3. Accordo spettrale: ogni componente si sposta verso la nota piu' vicina di un
//    accordo scritto ("Do Mib Sol Sib"), in tutte le ottave.
// 4. Stiramento: allarga o stringe le distanze fra le componenti, a partire dalla piu'
//    grave fra quelle forti.
//
// La fotografia del punto G della griglia e' la finestra che comincia in G: viene presa
// quando quella finestra e' completa, e grazie alla latenza (una finestra intera) suona
// a partire proprio da G nell'uscita compensata dall'host.
// Ci sono due motori sempre attivi, "fine" e "veloce": il cambio di qualita' e' una
// dissolvenza incrociata fra i due, senza allocazioni nel thread audio.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace spettro
{

constexpr int    maxChannels = 2;
constexpr int    maxSteps    = 32;
constexpr int    maxChord    = 12;
constexpr double minValue16  = 0.125;
constexpr double maxValue16  = 16.0;
constexpr double maxSum16    = 64.0;
constexpr int    viewPoints  = 192;
constexpr int    maxVoices   = 3;
constexpr int    maxPending  = 64;

enum class Quality    { fine = 0, fast = 1 };
enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };

struct Step
{
    double len16 = 4.0;
    bool   rest  = false;   // s: nessuna fotografia nuova, resta la precedente
};

struct TimeLine
{
    std::array<Step, maxSteps> steps {};
    int size = 0;
};

struct Chord
{
    std::array<int, maxChord> pcs {};   // classi di altezza, 0 = Do
    int size = 0;
};

// "4", "3 3 2", "1/2 2t 2s": numeri = sedicesimi, frazioni, t terzina, s fotografia
// saltata. False se non resta niente di valido.
bool parseTimes (const std::string& text, TimeLine& out);
// "Do Mib Sol Sib", "C Eb G Bb", "La#": note italiane o inglesi con # e b, in tutte
// le ottave (un numero d'ottava viene accettato e ignorato).
bool parseChord (const std::string& text, Chord& out);

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};
std::vector<TokenInfo> describeTimes (const std::string& text);
std::vector<TokenInfo> describeChord (const std::string& text);

double timesSum16 (const TimeLine& t);
// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓", "⅔" (senza "/16").
std::string formatSixteenths (double v16);
const char* noteName (int pc);   // "Do", "Do#", ...

// Frequenza della nota dell'accordo piu' vicina a f (in tutte le ottave).
double nearestChordFrequency (double f, const Chord& c);

struct Params
{
    bool   photoOn     = true;
    double photoMix    = 1.0;    // 0 = solo ingresso, 1 = solo fotografia
    double photoGlide  = 0.25;   // passaggio fra fotografie, frazione del passo (0 = netto)
    bool   strongOn    = false;
    int    strongN     = 8;
    bool   chordOn     = false;
    double chordAmount = 1.0;    // 0 .. 1
    bool   stretchOn   = false;
    double stretch     = 0.3;    // -1 .. 1
    Quality quality    = Quality::fine;
    double dryGain     = 0.0;    // originale (ritardato della latenza)
    double wetGain     = 1.0;    // effetto
    bool       run        = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool       refStart   = false;
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;    // posizione dell'audio in ingresso all'inizio del blocco
    double bpm     = 120.0;
    double barQ    = 4.0;
};

// Una fotografia: inputSample = punto della griglia (campione assoluto d'ingresso),
// outputSample = campione d'uscita da cui la fotografia suona (inputSample + latenza).
struct CaptureInfo
{
    Quality quality;
    int64_t inputSample;
    int64_t outputSample;
    int     step;
};

class FFT
{
public:
    void prepare (int n);
    void transform (float* re, float* im, bool inverse) const;
    int size() const { return n; }

private:
    int n = 0;
    std::vector<int> rev;
    std::vector<float> cosT, sinT;
};

// Stato del tracciamento delle componenti fra una finestra e la successiva.
struct PeakTrack
{
    std::vector<int>   bins;
    std::vector<float> theta;
    int count = 0;
};

struct FrameParams
{
    bool strongOn = false;
    int  strongN = 8;
    bool chordOn = false;
    double chordAmount = 1.0;
    Chord chord;
    bool stretchOn = false;
    double stretch = 0.0;
};

class Core
{
public:
    void prepare (int fftSize, double sampleRate, int numChannels);
    void reset();
    int latency() const { return N; }
    int fftSize() const { return N; }
    int hopSize() const { return H; }

    // Un campione per canale. 'capture' = c'e' un punto della griglia su questo campione
    // d'ingresso (glideSamples = durata del passaggio verso la nuova fotografia).
    void pushGridPoint (int64_t inputSample, int step, int glideSamples);
    void clearPending() { pendingCount = 0; }
    void releaseVoices (int fadeSamples);
    void processSample (const float* x, float* live, float* held, float* dry, float& holdPresence,
                        const FrameParams& fp, bool photoOn);
    int64_t position() const { return count; }

    std::vector<CaptureInfo> captures;          // riempito durante il blocco
    Quality quality = Quality::fine;

    // Per il disegno (solo canale 0).
    std::array<std::atomic<float>, viewPoints> liveView {};
    std::array<std::atomic<float>, viewPoints> holdView {};

private:
    struct Voice
    {
        bool    active = false;
        int64_t t0 = 0, nextFrameAt = 0, relStart = 0;
        int     fadeIn = 1, relLen = 1;
        bool    releasing = false;
        std::vector<float> mag, freq, rel;
        std::vector<int> peakOf;
        std::vector<float> peakPhase, peakFreq;
        std::vector<int> peakBins;
        int numPeaks = 0;
        std::vector<float> acc;
        PeakTrack track;
        double envelope (int64_t s) const;
    };

    struct Chan
    {
        std::vector<float> inRing, dryRing, liveAcc, prevPhase;
        PeakTrack track;
        std::array<Voice, maxVoices> voices;
    };

    void liveFrame (Chan& c, const FrameParams& fp);
    void startVoice (Chan& c, int ch, int64_t g, int glide, const FrameParams& fp);
    void voiceFrame (Voice& v, int64_t base, const FrameParams& fp);
    void transformFrame (const float* inRe, const float* inIm, const float* mag, const float* freq,
                         float* outRe, float* outIm, PeakTrack& track, const FrameParams& fp);
    void synthesize (float* re, float* im, float* acc, int64_t base);   // IFFT + finestra + somma
    void analyse (const std::vector<float>& ring, int64_t lastSample, float* re, float* im) const;
    void updateView (std::array<std::atomic<float>, viewPoints>& view, const float* mag);

    int N = 2048, H = 512, bins = 1025;
    double sr = 48000.0;
    int channels = 2;
    int ringSize = 0;
    FFT fft;
    std::vector<float> window;
    int64_t count = 0;
    std::array<Chan, maxChannels> chans;

    std::array<int64_t, maxPending> pendG {};
    std::array<int, maxPending> pendStep {}, pendGlide {};
    int pendingCount = 0;

    // Spazio di lavoro
    std::vector<float> wRe, wIm, wRe2, wIm2, wMag, wPhase, wFreq, oRe, oIm;
    std::vector<int> wPeaks, wOrder, wRegionLo, wRegionHi, wPeakIdx;
    std::vector<float> wTarget;
    std::vector<char> wKeep;
    std::vector<float> viewLo, viewHi;
};

class Engine
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();
    void setTimes (const TimeLine& t) { times = t; timesVersion++; }
    void setChord (const Chord& c) { chord = c; }

    void process (float* const* io, int numChannels, int numSamples,
                  const Params& p, const Transport& t);

    int latencySamples (Quality q) const;
    const std::vector<CaptureInfo>& lastCaptures() const { return captures; }
    bool isRunning() const { return running; }

    // Per il disegno.
    int viewStep() const { return currentStep.load (std::memory_order_relaxed); }   // -1 = fermo
    const Core& viewCore() const { return activeQuality == Quality::fine ? *fine : *fast; }
    double sampleRate() const { return sr; }

private:
    double sr = 48000.0;
    int channels = 2;
    std::unique_ptr<Core> fine, fast;
    Quality activeQuality = Quality::fine;
    double qualityMix = 0.0;   // 0 = fine, 1 = veloce
    bool   qualityInit = false;
    double runEnv = 1.0;

    TimeLine times;
    int timesVersion = 0, seenVersion = -1;
    Chord chord;

    double clockQ = 0.0;
    bool   clockValid = false, wasPlaying = false;
    int64_t prevStep = 0;
    bool   stepsValid = false;
    bool   running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    int64_t sampleCount = 0;

    std::vector<CaptureInfo> captures;
    std::atomic<int> currentStep { -1 };
};

} // namespace spettro
