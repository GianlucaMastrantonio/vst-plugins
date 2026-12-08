// Test del riconoscimento di Risposta su un piano sintetico. Uscita 0 se tutto passa.

#include "../src/risposta/Detector.h"
#include "../src/risposta/Quantize.h"
#include "synth_piano.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace risposta;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLITO riga %d: ", __LINE__); \
    std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Truth { double t, f, amp; bool chord; double end = 1e9; };

static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

// minPitchOk < 1: la frase e' un caso difficile (pedale, semitoni vicini che battono) e si
// misura la frazione di altezze giuste invece di pretenderle tutte.
static void runScore (double sr, const std::vector<Truth>& notes, double seconds, DetectorSettings ds,
                      const char* title, double tolMs, double tolCents, bool expectAll = true, double minPitchOk = 1.0)
{
    std::printf ("%s (%.0f Hz)\n", title, sr);
    std::vector<float> x ((size_t) (seconds * sr), 0.0f);
    uint32_t seed = 1;
    for (const auto& n : notes)
        addPianoNote (x, sr, { n.t, n.f, n.amp, 1.2, n.end }, seed++);

    Detector d;
    d.prepare (sr);
    std::vector<Onset> found;
    Onset o;
    for (size_t i = 0; i < x.size(); ++i)
        if (d.push (x[i], ds, o))
        {
            CHECK (d.now() - 1 == o.time + d.latency(), "consegna non a latenza fissa");
            found.push_back (o);
        }

    // abbina ogni nota vera all'attacco trovato piu' vicino (entro 30 ms)
    std::vector<bool> used (found.size(), false);
    int matched = 0, pitchChecked = 0, pitchOk = 0;
    double worstMs = 0.0, worstCents = 0.0;
    for (const auto& n : notes)
    {
        int best = -1; double bestDt = 1e9;
        for (size_t k = 0; k < found.size(); ++k)
        {
            const double dt = std::abs (found[k].time / sr - n.t);
            if (dt < bestDt && dt < 0.030) { bestDt = dt; best = (int) k; }
        }
        if (best < 0)
        {
            if (expectAll) CHECK (false, "nota a %.3f s (%.1f Hz) non trovata", n.t, n.f);
            continue;
        }
        if (used[(size_t) best]) continue;  // accordo: piu' note, un attacco
        used[(size_t) best] = true;
        ++matched;
        const double errMs = (found[(size_t) best].time / sr - n.t) * 1000.0;
        worstMs = std::max (worstMs, std::abs (errMs));
        CHECK (std::abs (errMs) <= tolMs, "nota a %.3f s: attacco sbagliato di %.2f ms", n.t, errMs);
        if (! n.chord)
        {
            const double f = found[(size_t) best].freqHz;
            const double c = f > 0.0 ? cents (f, n.f) : 9999.0;
            ++pitchChecked;
            if (std::abs (c) <= tolCents) ++pitchOk;
            else worstCents = std::max (worstCents, std::abs (c));
            if (minPitchOk >= 1.0)
                CHECK (std::abs (c) <= tolCents, "nota %.1f Hz: altezza %.1f Hz (%.0f cent)", n.f, f, c);
        }
    }
    int falsePos = 0;
    for (bool u : used) falsePos += u ? 0 : 1;
    std::printf ("  note %zu, attacchi trovati %zu, abbinati %d, falsi positivi %d, errore max %.2f ms, altezze giuste %d su %d (entro %.0f cent)\n",
                 notes.size(), found.size(), matched, falsePos, worstMs, pitchOk, pitchChecked, tolCents);
    if (pitchChecked > 0)
        CHECK (pitchOk >= minPitchOk * pitchChecked, "altezze giuste %d su %d", pitchOk, pitchChecked);
    CHECK (falsePos == 0, "%d falsi positivi", falsePos);
}

int main()
{
    DetectorSettings ds;  // sensibilita' 0.5 (soglia 10.5 dB), distanza minima 50 ms

    // Note singole su tutta la tastiera utile, con code che si sovrappongono.
    const std::vector<Truth> melody = {
        { 0.200, 110.00, 0.5, false }, { 0.650, 261.63, 0.5, false }, { 1.000, 329.63, 0.4, false },
        { 1.300, 440.00, 0.5, false }, { 1.550, 196.00, 0.6, false }, { 1.900, 1046.5, 0.3, false },
        { 2.300, 55.00,  0.7, false }, { 2.800, 1661.2, 0.3, false }, { 3.100, 73.42,  0.6, false },
        { 3.500, 523.25, 0.5, false },
    };
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        runScore (sr, melody, 4.5, ds, "melodia", 5.0, 30.0);

    // Note ripetute veloci (lo stesso tasto riattacca: la nota precedente si smorza)
    // e note piano sotto una nota forte che suona ancora, anche su una sua armonica.
    const std::vector<Truth> repeated = {
        { 0.200, 440.0, 0.6, false, 0.330 }, { 0.330, 440.0, 0.6, false, 0.460 }, { 0.460, 440.0, 0.6, false, 0.590 },
        { 0.590, 440.0, 0.6, false }, { 1.000, 220.0, 0.8, false },
        // 659 Hz a -20 dB coincide con la terza armonica del 220 che suona forte (e con i
        // battimenti fra 440 e 220): si controlla solo l'attacco, l'altezza e' un limite noto.
        { 1.300, 659.25, 0.08, true },
        { 1.600, 587.33, 0.05, false },
    };
    runScore (48000.0, repeated, 2.5, ds, "note ripetute e note piano sotto una strong", 5.0, 30.0);

    // Accordi: piu' note insieme danno un solo attacco.
    const std::vector<Truth> chords = {
        { 0.200, 261.63, 0.3, true }, { 0.200, 329.63, 0.3, true }, { 0.200, 392.00, 0.3, true },
        { 0.900, 220.00, 0.3, true }, { 0.900, 277.18, 0.3, true }, { 0.900, 329.63, 0.3, true },
    };
    runScore (48000.0, chords, 2.0, ds, "accordi", 5.0, 0.0);

    // Frase veloce: 24 note ogni 125 ms, altezze e dinamiche diverse, con il pedale.
    {
        std::vector<Truth> fast;
        const double pitches[] = { 261.63, 329.63, 392.0, 523.25, 493.88, 392.0, 329.63, 293.66,
                                   220.0, 277.18, 329.63, 440.0, 415.30, 329.63, 277.18, 246.94,
                                   196.0, 246.94, 293.66, 392.0, 369.99, 293.66, 246.94, 220.0 };
        for (int i = 0; i < 24; ++i)
            fast.push_back ({ 0.2 + 0.125 * i, pitches[i], 0.15 + 0.35 * ((i * 7) % 5) / 4.0, false });
        runScore (48000.0, fast, 4.0, ds, "frase veloce con pedale", 7.0, 30.0, true, 0.75);
    }

    // Forte / debole.
    {
        std::printf ("strong e weak (soglia -12 dB)\n");
        std::vector<float> x (96000, 0.0f);
        addPianoNote (x, 48000.0, { 0.2, 440.0, 0.9, 1.0 }, 3);
        addPianoNote (x, 48000.0, { 1.0, 440.0, 0.05, 1.0 }, 4);
        Detector d; d.prepare (48000.0);
        std::vector<Onset> f; Onset o;
        for (float v : x) if (d.push (v, ds, o)) f.push_back (o);
        CHECK (f.size() == 2, "%zu attacchi", f.size());
        if (f.size() == 2)
        {
            std::printf ("  picchi %.1f dB e %.1f dB\n", f[0].peakDb, f[1].peakDb);
            CHECK (f[0].strong && ! f[1].strong, "classificazione strong/weak sbagliata");
        }
    }

    // Silenzio e rumore di fondo: nessun attacco.
    {
        std::printf ("silenzio e rumore di fondo a -60 dB\n");
        std::vector<float> x (96000, 0.0f);
        uint32_t s = 7;
        for (auto& v : x) { s = s * 1664525u + 1013904223u; v = 0.001f * ((float) (s >> 8) / 8388608.0f - 1.0f); }
        Detector d; d.prepare (48000.0);
        int count = 0; Onset o;
        for (float v : x) count += d.push (v, ds, o);
        CHECK (count == 0, "%d attacchi nel rumore", count);
    }

    // Quantizzazione.
    {
        std::printf ("quantizzazione alla griglia\n");
        const double spq = 24000.0;  // 120 bpm a 48 kHz
        CHECK (samplesToNextGrid (1.10, 0.25, spq) == 3600, "1.10 -> 1.25: %lld", (long long) samplesToNextGrid (1.10, 0.25, spq));
        CHECK (samplesToNextGrid (1.25, 0.25, spq) == 0, "gia' sulla griglia");
        CHECK (samplesToNextGrid (1.2500000001, 0.25, spq) == 0, "errore di arrotondamento sulla griglia");
        CHECK (samplesToNextGrid (1.13, 0.125, spq) == 2880, "1/32: %lld", (long long) samplesToNextGrid (1.13, 0.125, spq));
        CHECK (samplesToNextGrid (1.13, 0.0, spq) == 0, "griglia spenta");
    }

    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
