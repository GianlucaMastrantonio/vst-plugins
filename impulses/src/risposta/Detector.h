// Risposta: riconoscimento degli attacchi e stima dell'altezza, indipendente da JUCE.
//
// Attacchi: flusso spettrale (somma degli aumenti del logaritmo dello spettro, FFT di
// circa 21 ms ogni 1/8 di finestra) con soglia adattiva = media recente del flusso piu'
// una soglia fissa che dipende dalla sensibilita'. Il momento esatto dell'attacco viene
// poi cercato nel segnale, nel punto di massimo aumento dell'energia delle alte frequenze.
// Altezza: spettro dopo l'attacco meno spettro prima dell'attacco, cosi' le note che
// suonano ancora pesano poco; somma delle armoniche fra 40 e 2000 Hz e rifinitura nel
// tempo (minimo della funzione differenza vicino al periodo trovato).
// Ogni attacco viene consegnato con un ritardo fisso (latency) dall'inizio, cosi' le
// finestre di analisi sono complete; il plugin ritarda l'originale della stessa quantita'.

#pragma once

#include <array>
#include <complex>
#include <cstdint>
#include <vector>

namespace risposta
{

struct DetectorSettings
{
    double sensitivity = 0.5;    // 0..1
    double minDistMs   = 50.0;
    double strongDb    = -12.0;  // picco dell'attacco sopra cui l'attacco e' "forte"
};

struct Onset
{
    int64_t time   = 0;       // campione d'ingresso in cui inizia l'attacco
    double  peakDb = -120.0;  // picco nei primi 10 ms
    double  freqHz = 0.0;     // 0 se l'altezza non e' affidabile
    bool    strong = false;
};

class Fft
{
public:
    void prepare (int size);
    int size() const { return n; }
    void forward (std::vector<std::complex<double>>& data) const;  // sul posto
private:
    int n = 0;
    std::vector<int> rev;
    std::vector<std::complex<double>> tw;
};

class Detector
{
public:
    void prepare (double sampleRate);
    void reset();

    int latency() const { return delay; }

    // Un campione mono. Restituisce true quando un attacco e' pronto (analisi completa):
    // succede esattamente latency() campioni dopo onset.time.
    bool push (float x, const DetectorSettings& s, Onset& out);

    int64_t now() const { return n; }
    double lastFlux() const { return flux[0]; }
    double lastThreshold() const { return lastThr; }

private:
    float at (int64_t i) const { return hist[(size_t) (i & histMask)]; }
    double energy (int64_t a, int64_t b) const;  // energia della derivata in [a, b)
    void analyseFrame (const DetectorSettings& s);
    double refineOnset (int64_t center) const;
    double estimatePitch (int64_t onset);
    void magnitudes (int64_t start, const Fft& f, const std::vector<double>& window, std::vector<double>& mag);

    double sr = 48000.0;
    int delay = 2880;

    // flusso spettrale
    Fft fftOnset;
    int nOnset = 1024, hop = 128, kMax = 0;
    std::vector<double> winOnset;
    std::array<std::vector<double>, 3> logMag;   // anello: 0 corrente, 1 e 2 precedenti
    int logIdx = 0;
    std::array<double, 3> flux {};               // 0 corrente, 1 precedente, 2 quella prima
    std::array<int64_t, 3> fluxEnd {};
    std::vector<double> fluxHist;                // per la media recente
    int fluxPos = 0, fluxCount = 0;
    double fluxSum = 0.0;
    double lastThr = 0.0;
    int hopPos = 0;

    // altezza
    Fft fftPitch;
    int nPitch = 4096, lenPitch = 2592;
    std::vector<double> winPitch, magBefore, magAfter, diffSpec;
    std::vector<std::complex<double>> work;

    int64_t n = 0;
    int64_t lastOnset = -1000000000;
    std::vector<float> hist;
    std::vector<double> cum;   // somma cumulativa dei quadrati della derivata
    int histMask = 0;
    float prev = 0.0f;
    double cumTotal = 0.0;

    std::array<int64_t, 64> pending {};
    int pendingCount = 0;
};

} // namespace risposta
