// Test numerici del motore di Spettro. Uscita 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace spettro;

static int failures = 0;
#define CHECK(cond, ...)                                                                      \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__);    \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

struct Run
{
    std::vector<float> out[2];
    std::vector<CaptureInfo> caps;
};

// Simula l'host. bpmAt(blocco) per le rampe; ppq integrato blocco per blocco.
static Run run (Engine& e, const std::function<Params (long)>& paramsAt, const std::vector<float>& inL,
                const std::vector<float>& inR, double sr, int block,
                std::function<double (long)> bpmAt = nullptr, bool playing = true,
                std::vector<double>* ppqPerSample = nullptr)
{
    Run r;
    r.out[0] = inL; r.out[1] = inR;
    const long N = (long) inL.size();
    double ppq = 0.0;
    for (long start = 0; start < N; start += block)
    {
        const int n = (int) std::min<long> (block, N - start);
        const double bpm = bpmAt ? bpmAt (start) : 120.0;
        float* io[2] = { r.out[0].data() + start, r.out[1].data() + start };
        Transport t; t.playing = playing; t.hasPpq = true; t.ppq = ppq; t.bpm = bpm;
        e.process (io, 2, n, paramsAt (start), t);
        for (const auto& c : e.lastCaptures()) r.caps.push_back (c);
        const double dq = bpm / (60.0 * sr);
        if (ppqPerSample) for (int i = 0; i < n; ++i) ppqPerSample->push_back (ppq + i * dq);
        ppq += n * dq;
    }
    return r;
}

static std::vector<float> sine (long n, double sr, double hz, double amp, double phase = 0.0)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * M_PI * hz * i / sr + phase));
    return v;
}

static std::vector<float> noise (long n, unsigned seed, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) { seed = seed * 1664525u + 1013904223u; v[(size_t) i] = (float) (amp * ((seed >> 8) / 8388608.0 - 1.0)); }
    return v;
}

static Params plain()
{
    Params p;
    p.photoOn = false; p.strongOn = false; p.chordOn = false; p.stretchOn = false;
    p.dryGain = 0.0; p.wetGain = 1.0;
    return p;
}

// Ampiezza di una frequenza in un tratto (Goertzel con finestra di Hann).
static double amplitudeAt (const std::vector<float>& x, long a, long b, double sr, double hz)
{
    double re = 0, im = 0, wsum = 0;
    for (long i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * (i - a) / (b - a));
        re += w * x[(size_t) i] * std::cos (2.0 * M_PI * hz * i / sr);
        im += w * x[(size_t) i] * std::sin (2.0 * M_PI * hz * i / sr);
        wsum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / wsum;
}

static double peakNear (const std::vector<float>& x, long a, long b, double sr, double hz, double span)
{
    double best = hz, bestA = -1;
    for (double f = hz - span; f <= hz + span; f += 0.25)
    {
        const double v = amplitudeAt (x, a, b, sr, f);
        if (v > bestA) { bestA = v; best = f; }
    }
    return best;
}

static double zeroCrossFreq (const std::vector<float>& x, long a, long b, double sr)
{
    double first = -1, last = -1; int count = 0;
    for (long i = a + 1; i < b; ++i)
        if (x[(size_t) i - 1] < 0 && x[(size_t) i] >= 0)
        {
            const double t = (i - 1) + x[(size_t) i - 1] / (x[(size_t) i - 1] - x[(size_t) i]);
            if (first < 0) first = t; else ++count;
            last = t;
        }
    return count > 0 ? count * sr / (last - first) : 0.0;
}

static double rms (const std::vector<float>& x, long a, long b)
{
    double s = 0; for (long i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / (b - a));
}

static double maxStep (const std::vector<float>& x, long a, long b)
{
    double m = 0; for (long i = a + 1; i < b; ++i) m = std::max (m, (double) std::abs (x[(size_t) i] - x[(size_t) i - 1]));
    return m;
}

static TimeLine tl (const char* s) { TimeLine t; parseTimes (s, t); return t; }
static Chord ch (const char* s) { Chord c; parseChord (s, c); return c; }

// ------------------------------------------------------------------ test

static void testText()
{
    std::printf ("testo: tempi, accordi, sedicesimi\n");
    TimeLine t;
    CHECK (parseTimes ("3 3 2", t) && t.size == 3 && t.steps[2].len16 == 2.0, "3 3 2");
    CHECK (parseTimes ("2s 2", t) && t.size == 2 && t.steps[0].rest && ! t.steps[1].rest, "2s 2");
    CHECK (parseTimes ("4t 1/2", t) && t.size == 2 && std::abs (t.steps[0].len16 - 8.0 / 3.0) < 1e-12 && t.steps[1].len16 == 0.5, "terzine e frazioni");
    CHECK (! parseTimes ("2r", t), "r non valida");
    Chord c;
    CHECK (parseChord ("C Eb G Bb", c) && c.size == 4 && c.pcs[0] == 0 && c.pcs[1] == 3 && c.pcs[2] == 7 && c.pcs[3] == 10, "C Eb G Bb");
    CHECK (parseChord ("C Eb G Bb", c) && c.size == 4 && c.pcs[1] == 3 && c.pcs[3] == 10, "C Eb G Bb");
    CHECK (parseChord ("b", c) && c.pcs[0] == 11, "b = Si");
    CHECK (parseChord ("La# La3", c) && c.size == 2 && c.pcs[0] == 10 && c.pcs[1] == 9, "La# e La3");
    CHECK (! parseChord ("440 x", c), "chord non valido");
    const auto d = describeChord ("Do Mi# 3 Sol Do");
    CHECK (d.size() == 5 && d[0].ok && d[1].ok && ! d[2].ok && d[3].ok && ! d[4].ok, "traduzione chord");
    CHECK (d[1].what == "F (written mi#)", "Mi# = Fa (%s)", d[1].what.c_str());
    CHECK (describeChord ("Eb")[0].what == "Eb", "Eb = Mib (%s)", describeChord ("Eb")[0].what.c_str());
    const auto dt = describeTimes ("4 2s 2r x 4t");
    CHECK (dt.size() == 5 && dt[0].ok && dt[1].ok && ! dt[2].ok && ! dt[3].ok && dt[4].ok, "traduzione tempi");
    CHECK (dt[4].what.find ("2⅔/16") != std::string::npos, "4t = 2⅔/16 (%s)", dt[4].what.c_str());
    CHECK (formatSixteenths (8) == "8", "8");
    CHECK (formatSixteenths (6.5) == "6½", "6½ (%s)", formatSixteenths (6.5).c_str());
    CHECK (formatSixteenths (16.0 / 3.0) == "5⅓", "5⅓");
    CHECK (formatSixteenths (2.0 / 3.0) == "⅔", "⅔");
    CHECK (formatSixteenths (1.0 / 12.0) == "1/12", "1/12 (%s)", formatSixteenths (1.0 / 12.0).c_str());
    CHECK (formatSixteenths (6.0 + 1.0 / 12.0) == "6 1/12", "6 1/12");
    CHECK (std::abs (nearestChordFrequency (450.0, ch ("A")) - 440.0) < 1e-9, "450 -> 440");
    CHECK (std::abs (nearestChordFrequency (300.0, ch ("Do Mi Sol")) - 329.6275569) < 1e-4, "300 -> Mi4");
}

static void testReconstruction()
{
    std::printf ("ricostruzione identica con le sezioni spente\n");
    const double sr = 48000.0;
    const auto a = noise (96000, 7u, 0.3);
    auto b = sine (96000, sr, 321.0, 0.4);
    for (size_t i = 0; i < b.size(); ++i) b[i] += a[(i * 7) % a.size()] * 0.2f;
    for (Quality q : { Quality::fine, Quality::fast })
        for (int block : { 512, 1, 333 })
        {
            Engine e; e.prepare (sr, 2);
            const int L = e.latencySamples (q);
            Params p = plain(); p.quality = q;
            auto r = run (e, [&] (long) { return p; }, a, b, sr, block);
            double err = 0;
            for (long n = 2 * 4096; n < 96000; ++n)
            {
                err = std::max (err, (double) std::abs (r.out[0][(size_t) n] - a[(size_t) (n - L)]));
                err = std::max (err, (double) std::abs (r.out[1][(size_t) n] - b[(size_t) (n - L)]));
            }
            CHECK (err < 1e-4, "qualita' %d blocco %d: errore %.2e", (int) q, block, err);
            // latenza reale: massimo della correlazione
            int best = -1; double bestC = -1e9;
            for (int lag = 0; lag < 3 * L; ++lag)
            {
                double c = 0;
                for (long n = 20000; n < 40000; ++n) c += r.out[0][(size_t) n] * a[(size_t) (n - lag)];
                if (c > bestC) { bestC = c; best = lag; }
            }
            CHECK (best == L, "latenza reale %d, dichiarata %d", best, L);
            if (block == 512) std::printf ("  qualita' %s: latenza %d campioni (%.1f ms), errore %.1e\n",
                                           q == Quality::fine ? "fine" : "veloce", L, 1000.0 * L / sr, err);
        }
    Engine e96; e96.prepare (96000.0, 2);
    std::printf ("  a 96 kHz: fine %d, veloce %d campioni\n", e96.latencySamples (Quality::fine), e96.latencySamples (Quality::fast));
    CHECK (e96.latencySamples (Quality::fine) == 4096, "fine a 96 kHz");
}

static void testCaptureTiming()
{
    std::printf ("fotografie ai punti della griglia\n");
    const double sr = 48000.0;
    const auto in = sine (200000, sr, 220.0, 0.3);
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("4"));
        Params p = plain(); p.photoOn = true;
        auto r = run (e, [&] (long) { return p; }, in, in, sr, block);
        int nFine = 0;
        const int L = e.latencySamples (Quality::fine);
        for (const auto& c : r.caps)
            if (c.quality == Quality::fine)
            {
                CHECK (c.inputSample == 24000L * nFine, "blocco %d: foto %d a %lld", block, nFine, (long long) c.inputSample);
                CHECK (c.outputSample == c.inputSample + L, "output");
                ++nFine;
            }
        CHECK (nFine == (int) ((200000 - L) / 24000) + 1 || nFine == (int) ((200000 - L) / 24000), "blocco %d: %d foto", block, nFine);
    }

    std::printf ("  pattern 3 3 2s e rampa 120 -> 60 bpm\n");
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("3 3 2s"));
        Params p = plain(); p.photoOn = true;
        std::vector<double> ppq;
        auto bpmAt = [&] (long s) { return 120.0 - 60.0 * std::min (1.0, s / 300000.0); };
        auto r = run (e, [&] (long) { return p; }, sine (300000, sr, 220.0, 0.3), sine (300000, sr, 220.0, 0.3), sr, 256, bpmAt, true, &ppq);
        // atteso: i campioni dove la posizione supera un bordo (3/16, 6/16 sul ciclo di 8/16; il 2s salta)
        std::vector<long> expected;
        for (size_t n = 1; n < ppq.size(); ++n)
        {
            for (double cyc = 0; cyc < 200; cyc += 2.0)
                for (double off : { 0.0, 0.75 })
                {
                    const double b = cyc + off;
                    if (ppq[n - 1] < b - 1e-9 && ppq[n] >= b - 1e-9) expected.push_back ((long) n);
                }
        }
        expected.insert (expected.begin(), 0L);
        int k = 0, bad = 0;
        const int L = e.latencySamples (Quality::fine);
        for (const auto& c : r.caps)
            if (c.quality == Quality::fine)
            {
                if (k < (int) expected.size() && c.inputSample != expected[(size_t) k]) ++bad;
                ++k;
            }
        int expectedCount = 0;
        for (long x : expected) if (x + L <= 300000) ++expectedCount;
        CHECK (bad == 0 && k == expectedCount, "rampa: %d foto, %d attese, %d sbagliate", k, expectedCount, bad);
        std::printf ("    %d foto su %d attese, scarto 0 campioni\n", k, expectedCount);
    }
}

static void testHeld()
{
    std::printf ("fotografia tenuta: frequenza e livello del seno\n");
    const double sr = 48000.0;
    const long n = 48000 * 3;
    auto in = sine (n, sr, 440.0, 0.5);
    for (long i = 48000; i < n; ++i) in[(size_t) i] = 0.0f;   // silenzio dopo 1 s
    for (Quality q : { Quality::fine, Quality::fast })
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("16"));
        Params p = plain(); p.photoOn = true; p.photoMix = 1.0; p.quality = q;
        auto r = run (e, [&] (long) { return p; }, in, in, sr, 512);
        const double f = zeroCrossFreq (r.out[0], 60000, 90000, sr);
        const double lv = 20.0 * std::log10 (rms (r.out[0], 60000, 90000) / (0.5 / std::sqrt (2.0)));
        std::printf ("  %s, seno che parte sulla foto: %.2f Hz, livello %+.2f dB rispetto all'ingresso\n", q == Quality::fine ? "fine" : "veloce", f, lv);
        CHECK (std::abs (f - 440.0) < 1.0, "frequenza %.2f", f);
        CHECK (std::abs (lv) < 1.0, "livello %.2f dB", lv);
    }
    // seno gia' in corso: la foto e' a 2 s (pattern 16 16 a 120 bpm), il silenzio dopo 2,5 s
    auto in2 = sine (5 * 48000, sr, 440.0, 0.5);
    for (long i = 120000; i < 5 * 48000; ++i) in2[(size_t) i] = 0.0f;
    for (Quality q : { Quality::fine, Quality::fast })
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("16"));
        Params p = plain(); p.photoOn = true; p.photoMix = 1.0; p.quality = q;
        auto r = run (e, [&] (long) { return p; }, in2, in2, sr, 512);
        const double f = zeroCrossFreq (r.out[0], 140000, 180000, sr);
        std::printf ("  %s, seno gia' in corso: %.3f Hz\n", q == Quality::fine ? "fine" : "veloce", f);
        CHECK (std::abs (f - 440.0) < (q == Quality::fine ? 0.05 : 0.25), "frequenza %.3f", f);
    }
}

static void testStrongest()
{
    std::printf ("armoniche piu' forti\n");
    const double sr = 48000.0;
    const long n = 96000;
    std::vector<float> in ((size_t) n, 0.0f);
    for (int h = 1; h <= 8; ++h)
    {
        const auto s = sine (n, sr, 300.0 * h, 0.25 / h, 0.3 * h);
        for (long i = 0; i < n; ++i) in[(size_t) i] += s[(size_t) i];
    }
    Engine e; e.prepare (sr, 2);
    Params p = plain(); p.strongOn = true; p.strongN = 3;
    auto r = run (e, [&] (long) { return p; }, in, in, sr, 512);
    for (int h = 1; h <= 8; ++h)
    {
        const double ai = amplitudeAt (in, 30000, 80000, sr, 300.0 * h);
        const double ao = amplitudeAt (r.out[0], 30000, 80000, sr, 300.0 * h);
        const double db = 20.0 * std::log10 (std::max (1e-12, ao) / ai);
        if (h <= 3) CHECK (std::abs (db) < 1.0, "armonica %d tenuta: %.2f dB", h, db);
        else        CHECK (db < -40.0, "armonica %d tolta: %.2f dB", h, db);
        std::printf ("  armonica %d: %+.1f dB\n", h, db);
    }
}

static void testChord()
{
    std::printf ("chord spettrale\n");
    const double sr = 48000.0;
    const auto in = sine (96000, sr, 450.0, 0.5);
    for (double amount : { 1.0, 0.5 })
        for (Quality q : { Quality::fine, Quality::fast })
        {
            Engine e; e.prepare (sr, 2); e.setChord (ch ("A"));
            Params p = plain(); p.chordOn = true; p.chordAmount = amount; p.quality = q;
            auto r = run (e, [&] (long) { return p; }, in, in, sr, 512);
            const double f = zeroCrossFreq (r.out[0], 30000, 90000, sr);
            const double expected = 450.0 * std::pow (440.0 / 450.0, amount);
            std::printf ("  quantita' %.0f%% (%s): %.2f Hz, atteso %.2f\n", amount * 100, q == Quality::fine ? "fine" : "veloce", f, expected);
            CHECK (std::abs (f - expected) < 0.5, "frequenza %.2f invece di %.2f", f, expected);
            const double lv = 20.0 * std::log10 (rms (r.out[0], 30000, 90000) / (0.5 / std::sqrt (2.0)));
            CHECK (std::abs (lv) < 1.5, "livello %.2f dB", lv);
        }
}

static void testStretch()
{
    std::printf ("stiramento\n");
    const double sr = 48000.0;
    const long n = 96000;
    std::vector<float> in ((size_t) n, 0.0f);
    for (int h = 1; h <= 4; ++h)
    {
        const auto s = sine (n, sr, 200.0 * h, 0.15, 0.7 * h);
        for (long i = 0; i < n; ++i) in[(size_t) i] += s[(size_t) i];
    }
    Engine e; e.prepare (sr, 2);
    Params p = plain(); p.stretchOn = true; p.stretch = 0.4;   // esponente 1.2
    auto r = run (e, [&] (long) { return p; }, in, in, sr, 512);
    for (int h = 1; h <= 4; ++h)
    {
        const double expected = 200.0 * std::pow ((double) h, 1.2);
        const double f = peakNear (r.out[0], 30000, 90000, sr, expected, 12.0);
        std::printf ("  armonica %d: %.2f Hz, attesa %.2f\n", h, f, expected);
        CHECK (std::abs (f - expected) < 1.0, "armonica %d a %.2f invece di %.2f", h, f, expected);
    }
}

static void testClicks()
{
    std::printf ("passaggi fra fotografie\n");
    const double sr = 48000.0;
    const long n = 48000 * 4;
    std::vector<float> in ((size_t) n);
    const double freqs[] = { 220.0, 330.0, 277.18, 415.3 };
    for (long i = 0; i < n; ++i)
    {
        const int seg = (int) (i / 24000) % 4;
        in[(size_t) i] = (float) (0.4 * std::sin (2.0 * M_PI * freqs[seg] * i / sr));
    }
    const double natural = 2.0 * M_PI * 415.3 / sr * 0.4;
    for (double glide : { 0.5, 0.0 })
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("4"));
        Params p = plain(); p.photoOn = true; p.photoMix = 1.0; p.photoGlide = glide;
        auto r = run (e, [&] (long) { return p; }, in, in, sr, 512);
        const double m = maxStep (r.out[0], 10000, n);
        std::printf ("  passaggio %.0f%%: salto massimo %.4f (seno %.4f)\n", glide * 100, m, natural);
        if (glide > 0) CHECK (m < 3.0 * natural, "salto %.4f", m);
    }
}

static void testRun()
{
    std::printf ("Avvio\n");
    const double sr = 48000.0;
    const auto in = noise (120000, 3u, 0.3);
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("4")); e.setChord (ch ("C"));
        Params p = plain(); p.photoOn = true; p.chordOn = true; p.strongOn = true; p.run = false;
        auto r = run (e, [&] (long) { return p; }, in, in, sr, 512);
        const int L = e.latencySamples (Quality::fine);
        double err = 0;
        for (long i = 2000 + L; i < 120000; ++i) err = std::max (err, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) (i - L)]));
        CHECK (err < 1e-6, "Avvio spento: errore %.2e", err);
        CHECK (r.caps.empty(), "Avvio spento: %zu foto", r.caps.size());
    }
    for (bool ref : { true, false })
    {
        Engine e; e.prepare (sr, 2); e.setTimes (tl ("4"));
        auto pa = [&] (long s) { Params p = plain(); p.photoOn = true; p.run = s >= 31000; p.refStart = ref; return p; };
        auto r = run (e, pa, in, in, sr, 1000);
        long first = -1;
        for (const auto& c : r.caps) if (c.quality == Quality::fine) { first = (long) c.inputSample; break; }
        const long expected = ref ? 36000 : 48000;
        CHECK (first == expected, "riferimento %s: prima foto a %ld invece di %ld", ref ? "avvio" : "brano", first, expected);
        std::printf ("  riferimento %s: prima foto a %ld\n", ref ? "avvio" : "brano", first);
    }
}

static void testStress()
{
    std::printf ("stress\n");
    unsigned s = 99u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; };
    long bad = 0; double maxAbs = 0;
    const char* patterns[] = { "4", "1 1 2s", "1/8 1/8 1/4", "3t 3t 3t", "16", "2 2s 1" };
    const char* chords[] = { "C", "C Eb G Bb", "C D E F G A B", "F#" };
    for (int trial = 0; trial < 40; ++trial)
    {
        const double sr = rnd() < 0.5 ? 44100.0 : 96000.0;
        Engine e; e.prepare (sr, 2);
        e.setTimes (tl (patterns[(int) (rnd() * 6)])); e.setChord (ch (chords[(int) (rnd() * 4)]));
        Params p;
        p.photoOn = rnd() < 0.7; p.photoMix = rnd(); p.photoGlide = rnd();
        p.strongOn = rnd() < 0.5; p.strongN = 1 + (int) (rnd() * 32);
        p.chordOn = rnd() < 0.5; p.chordAmount = rnd();
        p.stretchOn = rnd() < 0.5; p.stretch = 2 * rnd() - 1;
        p.quality = rnd() < 0.5 ? Quality::fine : Quality::fast;
        p.dryGain = rnd(); p.wetGain = 2 * rnd();
        const double bpm = 60 + 140 * rnd();
        const long n = (long) (sr * 1.5);
        std::vector<float> a ((size_t) n), b ((size_t) n);
        const auto nz = noise (n, (unsigned) trial, 0.5);
        for (long i = 0; i < n; ++i) { a[(size_t) i] = (float) (0.5 * std::sin (2 * M_PI * (100 + 30 * trial) * i / sr)) + nz[(size_t) i] * (float) rnd(); b[(size_t) i] = nz[(size_t) i]; }
        int block = 1 + (int) (rnd() * 2048);
        auto r = run (e, [&] (long st) { Params q = p; if (st > n / 2) q.quality = p.quality == Quality::fine ? Quality::fast : Quality::fine; return q; },
                      a, b, sr, block, [&] (long) { return bpm; });
        for (int c = 0; c < 2; ++c) for (float v : r.out[c]) { if (! std::isfinite (v)) ++bad; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
    }
    std::printf ("  ampiezza massima %.2f\n", maxAbs);
    CHECK (bad == 0, "%ld campioni non finiti", bad);
    CHECK (maxAbs < 20.0, "ampiezza %.2f", maxAbs);
}

int main()
{
    testText();
    testReconstruction();
    testCaptureTiming();
    testHeld();
    testStrongest();
    testChord();
    testStretch();
    testClicks();
    testRun();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
