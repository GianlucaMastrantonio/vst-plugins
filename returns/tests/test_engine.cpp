// Test numerici del motore di Ritorni. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace ritorni;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.141592653589793;

static Pattern pat (const char* s) { Pattern p; parsePattern (s, p); return p; }

struct Host
{
    double bpm = 120.0;
    std::function<double (long)> bpmAt;      // se impostato, BPM per blocco
    std::function<double (long)> ppqAt;      // se impostato, ppq a inizio blocco
    std::function<bool (long)> playingAt;
};

// Elabora un segnale mono duplicato su due canali; restituisce il canale 0.
static std::vector<float> run (Engine& e, const Params& p, const std::vector<float>& in, int block,
                               const Host& h = {}, std::function<void (long)> beforeBlock = nullptr)
{
    std::vector<float> a = in, b = in;
    double ppq = 0.0;
    for (long start = 0; start < (long) in.size(); start += block)
    {
        const int n = (int) std::min<long> (block, (long) in.size() - start);
        if (beforeBlock) beforeBlock (start);
        Transport t;
        t.bpm = h.bpmAt ? h.bpmAt (start) : h.bpm;
        t.playing = h.playingAt ? h.playingAt (start) : true;
        t.hasPpq = true;
        t.ppq = h.ppqAt ? h.ppqAt (start) : ppq;
        float* io[2] = { a.data() + start, b.data() + start };
        e.process (io, 2, n, p, t);
        ppq += n * t.bpm / (60.0 * SR);
        for (int i = 0; i < n; ++i)
            if (a[(size_t) (start + i)] != b[(size_t) (start + i)]) { ++failures; std::printf ("  canali diversi\n"); return a; }
    }
    return a;
}

static std::vector<float> sine (long n, double hz, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * PI * hz * i / SR));
    return v;
}

static double maxStep (const std::vector<float>& v, long from = 1, long to = -1)
{
    if (to < 0) to = (long) v.size();
    double m = 0.0;
    for (long i = std::max (1L, from); i < to; ++i) m = std::max (m, (double) std::abs (v[(size_t) i] - v[(size_t) i - 1]));
    return m;
}

// Salto fra campioni diviso per quello di un seno a 220 Hz con la stessa ampiezza
// locale: circa 1 per un segnale liscio, molto di piu' con un click.
static double relativeStep (const std::vector<float>& v)
{
    const long W = 400;
    const double k = 2.0 * PI * 220.0 / SR;
    double worst = 0.0;
    for (long i = W + 1; i + W < (long) v.size(); ++i)
    {
        const double d = std::abs (v[(size_t) i] - v[(size_t) i - 1]);
        if (d < 1e-4) continue;
        double peak = 0.0;
        for (long j = i - W; j <= i + W; j += 4) peak = std::max (peak, (double) std::abs (v[(size_t) j]));
        if (peak > 1e-3) worst = std::max (worst, d / (k * peak));
    }
    return worst;
}

static void testParse()
{
    std::printf ("parser e somma\n");
    Pattern p;
    CHECK (parsePattern ("3 3 2r", p) && p.size == 3 && p.steps[2].reverse && ! p.steps[0].reverse, "3 3 2r");
    CHECK (parsePattern ("2tr 1/2r 2RT 4", p) && p.size == 4, "combinazioni");
    CHECK (std::abs (p.steps[0].len16 - 4.0 / 3.0) < 1e-12 && p.steps[0].reverse, "2tr = 4/3 reversed");
    CHECK (p.steps[1].len16 == 0.5 && p.steps[1].reverse, "1/2r");
    CHECK (std::abs (p.steps[2].len16 - 4.0 / 3.0) < 1e-12 && p.steps[2].reverse, "2RT");
    CHECK (! parsePattern ("abc r t", p), "testo non valido");
    CHECK (! parsePattern ("2rr", p), "r doppia non valida");
    CHECK (parsePattern ("16 16 16 16 4", p) && p.size == 4, "troncato a 64/16: %d", p.size);
    CHECK (parsePattern ("100 0.01", p) && p.steps[0].len16 == maxValue16 && p.steps[1].len16 == minValue16, "limiti");
    CHECK (formatSixteenths (8.0) == "8", "8: %s", formatSixteenths (8.0).c_str());
    CHECK (formatSixteenths (16.0 / 3.0) == "5⅓", "16/3: %s", formatSixteenths (16.0 / 3.0).c_str());
    CHECK (formatSixteenths (0.5) == "½", "1/2: %s", formatSixteenths (0.5).c_str());
    CHECK (formatSixteenths (6.5) == "6½", "13/2: %s", formatSixteenths (6.5).c_str());
    CHECK (formatSixteenths (6.0 + 1.0 / 12.0) == "6 1/12", "6 1/12: %s", formatSixteenths (6.0 + 1.0 / 12.0).c_str());
    CHECK (patternSum16 (pat ("3 3 2r")) == 8.0, "somma");
    CHECK (parsePattern ("3 3s 2 2ts 1rs", p) && p.size == 5 && p.steps[1].rest && ! p.steps[0].rest
           && p.steps[3].rest && std::abs (p.steps[3].len16 - 4.0 / 3.0) < 1e-12 && p.steps[4].rest && ! p.steps[4].reverse, "pause");
    CHECK (! parsePattern ("2ss", p), "s doppia non valida");
    CHECK (patternSum16 (pat ("3 3s 2")) == 8.0, "le pause contano nella somma");
    CHECK (audibleRounds (0.5) == 10 && audibleRounds (0.0) == 1, "giri udibili %d", audibleRounds (0.5));
}

static Params cleanParams()
{
    Params p; p.decay = 0.25; p.feedback = 0.0; p.darkness = 0.0; p.dryGain = 1.0; p.wetGain = 1.0; p.fadeMs = 0.0;
    return p;
}

static void testImpulse()
{
    std::printf ("risposta all'impulso: 3 3 2, decadimento 25%%, 120 bpm\n");
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3 2"));
        std::vector<float> in (100000, 0.0f); in[1000] = 1.0f;
        auto y = run (e, cleanParams(), in, block);
        struct { long n; double v; } expected[] = { { 1000, 1.0 }, { 1000 + 18000, 1.0 }, { 1000 + 36000, 0.75 }, { 1000 + 48000, 0.5625 } };
        double other = 0.0;
        for (long i = 0; i < (long) y.size(); ++i)
        {
            bool isExp = false;
            for (auto& ex : expected) if (ex.n == i) isExp = true;
            if (! isExp) other = std::max (other, (double) std::abs (y[(size_t) i]));
        }
        for (auto& ex : expected)
            CHECK (std::abs (y[(size_t) ex.n] - ex.v) < 1e-6, "blocco %d: campione %ld = %g, atteso %g", block, ex.n, (double) y[(size_t) ex.n], ex.v);
        CHECK (other < 1e-6, "blocco %d: energia fuori posto %g", block, other);
    }
}

static void testRests()
{
    std::printf ("pause: 3 3s 2, echoes a 3 e 8 sedicesimi, decadimento per echoes\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3s 2"));
    Params p = cleanParams(); p.feedback = 0.5;
    std::vector<float> in (160000, 0.0f); in[1000] = 1.0f;
    auto y = run (e, p, in, 512);
    CHECK (std::abs (y[1000 + 18000] - 1.0) < 1e-6, "eco a 3: %g", (double) y[1000 + 18000]);
    CHECK (std::abs (y[1000 + 36000]) < 1e-6, "a 6 non deve esserci niente: %g", (double) y[1000 + 36000]);
    CHECK (std::abs (y[1000 + 48000] - 0.75) < 1e-6, "eco a 8 (seconda): %g", (double) y[1000 + 48000]);
    CHECK (std::abs (y[1000 + 48000 + 18000] - 0.5) < 1e-6, "giro 2, eco a 3: %g", (double) y[1000 + 66000]);
    CHECK (std::abs (y[1000 + 48000 + 36000]) < 1e-6, "giro 2, pausa: %g", (double) y[1000 + 84000]);
    double other = 0.0;
    for (long i = 0; i < (long) y.size(); ++i)
    {
        const long r = i - 1000;
        const bool expected = r == 0 || (r >= 0 && (r % 48000 == 18000 || (r % 48000 == 0 && r > 0)));
        if (! expected) other = std::max (other, (double) std::abs (y[(size_t) i]));
    }
    CHECK (other < 1e-6, "energia fuori posto %g", other);

    Engine e2; e2.prepare (SR, 2); e2.setPattern (pat ("4s 4s"));
    auto y2 = run (e2, p, in, 512);
    double m = 0.0; for (long i = 1001; i < (long) y2.size(); ++i) m = std::max (m, (double) std::abs (y2[(size_t) i]));
    CHECK (m < 1e-6, "solo pause: nessuna eco (%g)", m);
}

static void testFeedback()
{
    std::printf ("retroazione 50%%: i giri si ripetono ogni 8/16 e decadono\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3 2"));
    Params p = cleanParams(); p.feedback = 0.5;
    std::vector<float> in (300000, 0.0f); in[1000] = 1.0f;
    auto y = run (e, p, in, 512);
    for (int round = 1; round <= 3; ++round)
    {
        const long base = 1000 + round * 48000;
        const double fb = std::pow (0.5, round);
        CHECK (std::abs (y[(size_t) (base + 18000)] - fb * 1.0) < 1e-5, "giro %d eco 1: %g", round, (double) y[(size_t) (base + 18000)]);
        CHECK (std::abs (y[(size_t) (base + 36000)] - fb * 0.75) < 1e-5, "giro %d eco 2: %g", round, (double) y[(size_t) (base + 36000)]);
    }

    std::printf ("retroazione 95%%: stabile e decrescente\n");
    Engine e2; e2.prepare (SR, 2); e2.setPattern (pat ("1 1/2 1"));
    p.feedback = 0.95; p.darkness = 0.3;
    std::vector<float> noise (SR * 30, 0.0f);
    unsigned s = 1;
    for (long i = 0; i < (long) SR; ++i) { s = s * 1664525u + 1013904223u; noise[(size_t) i] = (float) ((s >> 8) / double (1u << 24) - 0.5); }
    auto y2 = run (e2, p, noise, 512);
    auto rms = [&] (long a, long b) { double acc = 0; for (long i = a; i < b; ++i) acc += (double) y2[(size_t) i] * y2[(size_t) i]; return std::sqrt (acc / (b - a)); };
    const double r1 = rms ((long) SR * 2, (long) SR * 3), r2 = rms ((long) SR * 14, (long) SR * 15), r3 = rms ((long) SR * 28, (long) SR * 29);
    bool finite = true; for (float v : y2) if (! std::isfinite (v)) finite = false;
    CHECK (finite, "valori non finiti");
    CHECK (r2 < r1 && r3 < r2, "rms %.2e %.2e %.2e", r1, r2, r3);
    std::printf ("  rms a 2 s %.2e, a 14 s %.2e, a 28 s %.2e\n", r1, r2, r3);
}

// Quanta energia ad alta frequenza ha un tratto: rapporto fra energia della
// derivata ed energia del segnale (cresce con la brillantezza).
static double brightness (const std::vector<float>& y, long a, long b)
{
    double e = 0.0, d = 0.0;
    for (long i = a + 1; i < b; ++i)
    {
        e += (double) y[(size_t) i] * y[(size_t) i];
        const double di = (double) y[(size_t) i] - y[(size_t) i - 1];
        d += di * di;
    }
    return e > 0 ? d / e : 0.0;
}

static void testDarkening()
{
    std::printf ("scurimento: every echoes piu' scura della precedente, anche nei cycles\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3 2"));
    Params p = cleanParams(); p.darkness = 0.5; p.feedback = 0.6; p.decay = 0.0; p.dryGain = 0.0;
    std::vector<float> in (250000, 0.0f);
    unsigned s = 7;
    for (long i = 1000; i < 1400; ++i) { s = s * 1664525u + 1013904223u; in[(size_t) i] = (float) ((s >> 8) / double (1u << 24) - 0.5); }
    auto y = run (e, p, in, 512);
    std::vector<long> arrivals;
    for (int round = 0; round < 3; ++round)
        for (long a : { 18000L, 36000L, 48000L })
            arrivals.push_back (1000 + round * 48000 + a);
    double prev = 1e9;
    for (size_t i = 0; i < arrivals.size(); ++i)
    {
        const double b = brightness (y, arrivals[i], arrivals[i] + 3000);
        CHECK (b < prev, "eco %zu non piu' scura: %.5f dopo %.5f", i + 1, b, prev);
        prev = b;
    }
    std::printf ("  brillantezza ultima eco del terzo giro: %.5f\n", prev);

    p.darkness = 0.0; Engine e2; e2.prepare (SR, 2); e2.setPattern (pat ("3 3 2"));
    auto y2 = run (e2, p, in, 512);
    const double b1 = brightness (y2, arrivals[0], arrivals[0] + 3000), b3 = brightness (y2, arrivals[2], arrivals[2] + 3000);
    CHECK (std::abs (b1 - b3) / b1 < 1e-3, "scurimento 0 deve lasciare uguali: %.5f %.5f", b1, b3);
}

// Ingresso a rampa: l'uscita dice quale campione viene letto.
static void testReverseRamp()
{
    std::printf ("reverse esatto con ingresso a rampa\n");
    struct Case { const char* text; int tap; double S16, L16; };
    for (Case c : { Case { "4r", 0, 4, 4 }, Case { "2 2r", 1, 4, 2 }, Case { "8 1r", 1, 9, 1 } })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat (c.text));
        Params p = cleanParams(); p.dryGain = 0.0; p.decay = 0.0; p.fadeMs = 0.0;
        // Solo l'eco rovesciata: per "2 2r" si toglie la prima con il confronto sotto.
        const long N = 300000;
        std::vector<float> in ((size_t) N);
        for (long i = 0; i < N; ++i) in[(size_t) i] = (float) i;
        auto y = run (e, p, in, 512);
        const long S = (long) (c.S16 * 6000), L = (long) (c.L16 * 6000);
        long bad = 0, checked = 0;
        for (long n = S + L + 10; n < N; ++n)
        {
            const long ph = n % L;
            if (ph < 4 || L - ph < 4) continue;   // ai bordi l'interpolazione e' limitata
            double expected = (double) (n - (S - L + 2 * ph));
            if (c.tap == 1) expected += (double) (n - (long) (c.text[0] == '2' ? 12000 : 48000));  // eco normale
            ++checked;
            if (std::abs (y[(size_t) n] - expected) > 0.5 && bad++ < 3)
                std::printf ("  %s n=%ld: %g invece di %g\n", c.text, n, (double) y[(size_t) n], expected);
        }
        CHECK (bad == 0 && checked > 1000, "%s: %ld sbagliati su %ld", c.text, bad, checked);
    }
}

static void testClicks()
{
    std::printf ("click: pezzi rovesciati con e senza dissolvenza (seno 220 Hz)\n");
    const auto in = sine (400000, 220.0, 0.5);
    const double natural = maxStep (in);
    Params p = cleanParams(); p.decay = 0.2; p.feedback = 0.4; p.darkness = 0.2; p.wetGain = 0.7;
    p.fadeMs = 4.0;
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("2r 2 3r 1/2r"));
    const double withFade = maxStep (run (e, p, in, 480));
    p.fadeMs = 0.0;
    Engine e2; e2.prepare (SR, 2); e2.setPattern (pat ("2r 2 3r 1/2r"));
    const double noFade = maxStep (run (e2, p, in, 480));
    std::printf ("  salto max %.4f con dissolvenza, %.4f senza (seno %.4f)\n", withFade, noFade, natural);
    CHECK (withFade < 4.0 * natural, "con dissolvenza %.4f", withFade);
    CHECK (noFade > 2.0 * withFade, "senza dissolvenza %.4f non peggiore", noFade);
}

static void testTempoChange()
{
    std::printf ("cambi di tempo: rampa 120 -> 80 bpm e gradino 80 -> 140\n");
    const auto in = sine (600000, 220.0, 0.5);
    const double natural = maxStep (in);
    Host h;
    h.bpmAt = [] (long s) {
        if (s < 150000) return 120.0;
        if (s < 350000) return 120.0 - 40.0 * (s - 150000) / 200000.0;
        if (s < 450000) return 80.0;
        return 140.0;
    };
    Params p = cleanParams(); p.feedback = 0.5; p.darkness = 0.2; p.wetGain = 0.6; p.fadeMs = 4.0;
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 2r 3"));
    auto y = run (e, p, in, 256, h);
    bool finite = true; for (float v : y) if (! std::isfinite (v)) finite = false;
    const double m = maxStep (y), rel = relativeStep (y);
    std::printf ("  salto max %.4f (seno %.4f), salto relativo all'ampiezza locale %.2f, campioni per quarto finali %.1f\n", m, natural, rel, e.currentSamplesPerQ());
    CHECK (finite, "valori non finiti");
    CHECK (rel < 2.0, "salto relativo %.2f", rel);
    (void) natural;
    CHECK (std::abs (e.currentSamplesPerQ() - SR * 60.0 / 140.0) < 1.0, "spq non arrivato");
}

static void testPatternSwapAndJumps()
{
    std::printf ("cambio di pattern durante la riproduzione e salti del trasporto\n");
    const auto in = sine (500000, 220.0, 0.5);
    const double natural = maxStep (in);
    Params p = cleanParams(); p.feedback = 0.5; p.wetGain = 0.6; p.fadeMs = 4.0;
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3 2"));
    auto y = run (e, p, in, 512, {}, [&] (long s) {
        if (s == 100352) e.setPattern (pat ("1 2r 1/2"));
        if (s == 250368) e.setPattern (pat ("4r"));
    });
    CHECK (maxStep (y) < 4.0 * natural, "cambio di pattern: salto %.4f", maxStep (y));

    Host h;
    const long loopLen = 96000;
    h.ppqAt = [&] (long s) { return (s % loopLen) * 120.0 / (60.0 * SR); };
    Engine e2; e2.prepare (SR, 2); e2.setPattern (pat ("2r 4r 1"));
    auto y2 = run (e2, p, in, 500, h);   // 500 divide 96000: salti a inizio blocco
    CHECK (maxStep (y2) < 4.0 * natural, "loop: salto %.4f", maxStep (y2));

    Host h2;
    h2.playingAt = [] (long s) { return s < 200000 || s > 300000; };
    Engine e3; e3.prepare (SR, 2); e3.setPattern (pat ("2r 2"));
    auto y3 = run (e3, p, in, 512, h2);
    bool finite = true; for (float v : y3) if (! std::isfinite (v)) finite = false;
    CHECK (finite && maxStep (y3) < 4.0 * natural, "stop e ripartenza: salto %.4f", maxStep (y3));
    std::printf ("  salti max: cambio pattern %.4f, loop %.4f, stop %.4f (seno %.4f)\n", maxStep (y), maxStep (y2), maxStep (y3), natural);
}

static void testStress()
{
    std::printf ("stress: parametri, blocchi, tempi e frequenze di campionamento casuali\n");
    unsigned s = 4242u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double (1u << 24); };
    long nonFinite = 0; double maxAbs = 0.0;
    const char* pats[] = { "3 3 2", "4r", "1/2 1/2r 2tr", "16 16 16 16", "1t 1t 1t 2r", "0.125r 8" };
    for (int trial = 0; trial < 60; ++trial)
    {
        const double sr = rnd() < 0.5 ? 44100.0 : 96000.0;
        Engine e; e.prepare (sr, 2); e.setPattern (pat (pats[trial % 6]));
        Params p;
        p.decay = rnd(); p.feedback = rnd() * 0.95; p.darkness = rnd(); p.dryGain = rnd(); p.wetGain = rnd(); p.fadeMs = rnd() * 20;
        p.driftMsPerBar = (rnd() - 0.5) * 100.0; p.driftReturnBars = (int) (rnd() * 5);
        p.wear = rnd(); p.wearNoise = rnd() < 0.7; p.wearHoles = rnd() < 0.7; p.randomness = rnd();
        p.refStart = rnd() < 0.5; p.startQuant = (StartQuant) (int) (rnd() * 3);
        const bool freezeTrial = rnd() < 0.4;
        std::vector<float> in ((size_t) (sr * 2));
        for (size_t i = 0; i < in.size(); ++i) in[i] = (float) std::sin (0.05 * i) * (i < in.size() / 2 ? 1.0f : 0.0f);
        Transport t; t.bpm = 40 + rnd() * 200; t.playing = rnd() < 0.7; t.hasPpq = true; t.ppq = rnd() * 100;
        const int block = 1 + (int) (rnd() * 2048);
        for (size_t start = 0; start < in.size(); start += (size_t) block)
        {
            const int n = (int) std::min<size_t> ((size_t) block, in.size() - start);
            float* io[2] = { in.data() + start, in.data() + start };
            // canale 1 = stesso buffer: il motore deve restare finito anche cosi'
            float tmp[2048];
            for (int i = 0; i < n; ++i) tmp[i] = io[0][i];
            float* io2[2] = { io[0], tmp };
            p.freeze = freezeTrial && start > in.size() / 4;
            p.run = ! (trial % 7 == 3 && start > in.size() / 3 && start < in.size() / 2);
            e.process (io2, 2, n, p, t);
            t.ppq += n * t.bpm / (60.0 * sr);
        }
        for (float v : in) { if (! std::isfinite (v)) ++nonFinite; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
    }
    std::printf ("  ampiezza massima %.3f\n", maxAbs);
    CHECK (nonFinite == 0, "%ld campioni non finiti", nonFinite);
}


static std::vector<float> impulses (long n, const std::vector<long>& at)
{
    std::vector<float> v ((size_t) n, 0.0f);
    for (long i : at) if (i < n) v[(size_t) i] = 1.0f;
    return v;
}

static long peakNear (const std::vector<float>& v, long from, long to)
{
    long best = from; double m = -1.0;
    for (long i = std::max (0L, from); i < std::min ((long) v.size(), to); ++i)
        if (std::abs (v[(size_t) i]) > m) { m = std::abs (v[(size_t) i]); best = i; }
    return best;
}

static Params dryless()
{
    Params p; p.decay = 0.0; p.feedback = 0.0; p.darkness = 0.0; p.dryGain = 0.0; p.wetGain = 1.0; p.fadeMs = 0.0;
    return p;
}

static void testDescribe()
{
    std::printf ("traduzione del pattern\n");
    auto t = describePattern ("3 2tr 1/2s 2x 4~ 0");
    CHECK (t.size() == 6, "token: %zu", t.size());
    if (t.size() == 6)
    {
        CHECK (t[0].ok && t[0].what == "echo after 3/16", "%s", t[0].what.c_str());
        CHECK (t[1].ok && t[1].what == "echo after 1⅓/16 reversed", "%s", t[1].what.c_str());
        CHECK (t[2].ok && t[2].what == "rest ½/16", "%s", t[2].what.c_str());
        CHECK (! t[3].ok && t[3].what.find ("letter 'x'") != std::string::npos, "%s", t[3].what.c_str());
        CHECK (! t[4].ok && t[4].what.find ("~") != std::string::npos, "%s", t[4].what.c_str());
        CHECK (! t[5].ok, "zero");
        for (auto& x : t) std::printf ("    %-6s -> %s\n", x.text.c_str(), x.what.c_str());
    }
    // le parole valide coincidono con quelle lette dal plugin
    Pattern p; parsePattern ("3 2tr 1/2s 2x 4~ 0", p);
    CHECK (p.size == 3, "valide lette: %d", p.size);
}

static void testDrift()
{
    std::printf ("drift: +10 ms a battuta, impulsi a every bar, echoes a 4/16\n");
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("4"));
        Params p = dryless(); p.driftMsPerBar = 10.0;
        const long bar = 96000;
        std::vector<long> at; for (int k = 0; k < 6; ++k) at.push_back (k * bar + 1000);
        auto out = run (e, p, impulses (7 * bar, at), block);
        double worst = 0.0;
        for (long t0 : at)
        {
            // ritardo(t) = 24000 + 480 * t / 96000, quindi t = (t0 + 24000) / (1 - 0.005)
            const double expect = (t0 + 24000.0) / (1.0 - 0.005);
            const long pk = peakNear (out, (long) expect - 200, (long) expect + 200);
            worst = std::max (worst, std::abs (pk - expect));
        }
        std::printf ("  blocco %d: scarto massimo dell'eco %.2f campioni\n", block, worst);
        CHECK (worst <= 1.0, "blocco %d: scarto %.2f", block, worst);
    }

    std::printf ("deriva con ritorno ogni 2 battute: liscia, e torna a zero\n");
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3 2"));
        Params p; p.feedback = 0.5; p.darkness = 0.2; p.driftMsPerBar = 20.0; p.driftReturnBars = 2;
        const auto in = sine (96000L * 7, 220.0, 0.5);
        std::vector<double> d;
        auto out = run (e, p, in, 480, {}, [&] (long s) { if (s % 48000 == 480) d.push_back (e.currentDriftSamples()); });
        const double rel = relativeStep (out);
        std::printf ("  deriva a 0, 1, 2, 3, 4 battute: %.0f %.0f %.0f %.0f %.0f campioni; salto relativo %.2f\n",
                     d.size() > 0 ? d[0] : -1, d.size() > 2 ? d[2] : -1, d.size() > 4 ? d[4] : -1, d.size() > 6 ? d[6] : -1, d.size() > 8 ? d[8] : -1, rel);
        CHECK (d.size() > 8 && std::abs (d[2] - 964.8) < 1.0, "1 battuta: %.1f", d.size() > 2 ? d[2] : -1);
        CHECK (d.size() > 8 && std::abs (d[4] - 4.8) < 1.0, "ritorno a 2 battute: %.1f", d.size() > 4 ? d[4] : -1);
        CHECK (rel < 3.0, "salto relativo %.2f", rel);
    }

    std::printf ("drift negativa limitata: nessuna echoes legge il futuro\n");
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("1 4r"));
        Params p = dryless(); p.driftMsPerBar = -50.0;
        const auto in = sine (96000L * 4, 330.0, 0.5);
        auto out = run (e, p, in, 512);
        long nonFinite = 0; for (float v : out) if (! std::isfinite (v)) ++nonFinite;
        std::printf ("  deriva finale %.0f campioni (limite: eco piu' vicina 6000 campioni)\n", e.currentDriftSamples());
        CHECK (e.currentDriftSamples() >= -(6000.0 - 4.0) - 1e-6 && nonFinite == 0, "deriva %.1f", e.currentDriftSamples());
    }
}

static std::vector<float> wearRun (double randomness, int block)
{
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("2 2"));
    Params p; p.feedback = 0.85; p.darkness = 0.1; p.wear = 0.7; p.wearNoise = true; p.wearHoles = true; p.randomness = randomness;
    const auto in = sine (SR * 6, 440.0, 0.4);
    std::vector<float> burst (in.size(), 0.0f);
    for (long i = 0; i < 24000; ++i) burst[(size_t) i] = in[(size_t) i];
    return run (e, p, burst, block);
}

static void testWear()
{
    std::printf ("consumo: deterministico, stesso seme stessa uscita\n");
    const auto a = wearRun (0.0, 512), b = wearRun (0.0, 97);
    const auto c = wearRun (0.5, 512), d = wearRun (0.5, 333);
    long diffAB = 0, diffCD = 0, diffAC = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        diffAB += std::abs (a[i] - b[i]) > 1e-6f;
        diffCD += std::abs (c[i] - d[i]) > 1e-6f;
        diffAC += std::abs (a[i] - c[i]) > 1e-6f;
    }
    std::printf ("  casualita' 0, blocchi diversi: %ld campioni diversi; casualita' 50: %ld; fra 0 e 50: %ld\n", diffAB, diffCD, diffAC);
    CHECK (diffAB == 0, "casualita' 0 non deterministica: %ld", diffAB);
    CHECK (diffCD == 0, "stesso seme, uscita diversa: %ld", diffCD);
    CHECK (diffAC > 1000, "la casualita' non cambia niente");

    // Il consumo rovina davvero: confronto con il loop senza consumo.
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("2 2"));
    Params p; p.feedback = 0.85; p.darkness = 0.1; p.wear = 0.0;
    std::vector<float> burst ((size_t) (SR * 6), 0.0f);
    const auto s = sine (24000, 440.0, 0.4);
    for (long i = 0; i < 24000; ++i) burst[(size_t) i] = s[(size_t) i];
    const auto clean = run (e, p, burst, 512);
    double err = 0.0, ref = 0.0;
    for (size_t i = 96000; i < clean.size(); ++i) { err += (a[i] - clean[i]) * (a[i] - clean[i]); ref += clean[i] * clean[i]; }
    std::printf ("  differenza dal loop pulito dopo 2 s: %.1f dB\n", 10.0 * std::log10 (err / ref));
    CHECK (err / ref > 0.01, "wear troppo debole");
    long nonFinite = 0; double mx = 0; for (float v : a) { if (! std::isfinite (v)) ++nonFinite; mx = std::max (mx, (double) std::abs (v)); }
    CHECK (nonFinite == 0 && mx < 2.0, "ampiezza %.2f", mx);
}

static void testFreeze()
{
    for (double bpm : { 120.0, 117.0 })
    {
        std::printf ("congela ingresso a %.0f bpm: niente ingresso nuovo, livello stabile per 60 giri\n", bpm);
        const double spq = SR * 60.0 / bpm;
        const long cycle = (long) std::llround (spq);              // ciclo di 4/16 = un quarto
        const long freezeAt = (long) (2 * SR);
        const long total = freezeAt + 62 * cycle;
        auto once = [&] (bool changeInput)
        {
            Engine e; e.prepare (SR, 2); e.setPattern (pat ("2 2"));
            Params p = dryless(); p.feedback = 0.3; p.wetGain = 1.0;
            std::vector<float> in ((size_t) total);
            for (long i = 0; i < total; ++i)
                in[(size_t) i] = (float) (i < freezeAt + 1000 || ! changeInput ? 0.4 * std::sin (2 * PI * 440.0 * i / SR)
                                                                                 : 0.4 * std::sin (2 * PI * 1000.0 * i / SR + 1.0));
            Host h; h.bpm = bpm;
            return run (e, p, in, 512, h, [&] (long s) { p.freeze = s >= freezeAt; });
        };
        const auto out = once (true), same = once (false);
        auto rms = [&] (long from, long to) { double a = 0; for (long i = from; i < to; ++i) a += out[(size_t) i] * out[(size_t) i]; return std::sqrt (a / (to - from)); };
        const long a0 = freezeAt + 3 * cycle;
        const double r0 = rms (a0, a0 + cycle), r1 = rms (total - cycle, total);
        double diff = 0.0;
        for (long i = freezeAt + 1000; i < total; ++i) diff = std::max (diff, (double) std::abs (out[(size_t) i] - same[(size_t) i]));
        std::printf ("  rms dopo 3 giri %.4f, dopo 60 giri %.4f (%.3f dB); differenza massima cambiando l'ingresso %.2e\n",
                     r0, r1, 20 * std::log10 (r1 / r0), diff);
        CHECK (std::abs (20 * std::log10 (r1 / r0)) < 0.5, "livello non stabile");
        CHECK (diff < 1e-6, "l'ingresso nuovo entra nel loop: %.2e", diff);
    }
}

static void testAvvio()
{
    std::printf ("Avvio: accensione a meta' blocco con e senza quantizzazione\n");
    for (bool quant : { true, false })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("4"));
        Params p = dryless(); p.run = false; p.startQuant = quant ? StartQuant::sixteenth : StartQuant::none;
        std::vector<long> at; for (long i = 1500; i < 200000; i += 1000) at.push_back (i);
        auto out = run (e, p, impulses (200000, at), 500, {}, [&] (long s) { p.run = s >= 31000; });
        // accensione quantizzata a 36000 (1/16 = 6000), altrimenti a 31000; la rampa
        // d'ingresso dura 5 ms, il primo impulso dopo e' a 36500 o 31500
        const long first = quant ? 36500 : 31500;
        long firstEcho = -1;
        for (long i = 0; i < (long) out.size(); ++i) if (std::abs (out[(size_t) i]) > 0.5f) { firstEcho = i; break; }
        std::printf ("  %s: prima eco a %ld (attesa %ld)\n", quant ? "1/16" : "nessuna", firstEcho, first + 24000);
        CHECK (firstEcho == first + 24000, "prima eco a %ld", firstEcho);
    }

    std::printf ("Start spento: originale pulito, le echoes in corso si spengono da sole\n");
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("4"));
        Params p; p.feedback = 0.5; p.darkness = 0.0; p.decay = 0.0; p.dryGain = 1.0; p.wetGain = 1.0;
        auto in = impulses (200000, { 1000 });
        auto out = run (e, p, in, 512, {}, [&] (long s) { p.run = s < 20000; });
        // eco del primo impulso a 25000 (ingresso entrato prima dello spegnimento), poi giri a 49000, 73000
        CHECK (std::abs (out[25000] - 1.0f) < 1e-4 && std::abs (out[49000] - 0.5f) < 1e-4, "eco %.3f %.3f", out[25000], out[49000]);
        // un impulso nuovo con Avvio spento non produce eco
        auto in2 = impulses (200000, { 1000, 100000 });
        Engine e2; e2.prepare (SR, 2); e2.setPattern (pat ("4"));
        auto out2 = run (e2, p, in2, 512, {}, [&] (long s) { p.run = s < 20000; });
        CHECK (std::abs (out2[100000] - 1.0f) < 1e-4 && std::abs (out2[124000]) < 1e-3, "originale %.3f, eco %.4f", out2[100000], out2[124000]);
    }

    std::printf ("Riferimento avvio: la deriva parte dall'accensione\n");
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("4"));
        Params p = dryless(); p.driftMsPerBar = 10.0; p.refStart = true; p.run = false;
        double atStart = -1;
        run (e, p, std::vector<float> (300000, 0.0f), 500, {}, [&] (long s) { p.run = s >= 192000; if (s == 192000 + 500) atStart = e.currentDriftSamples(); });
        std::printf ("  deriva subito dopo l'accensione (battuta 2 del brano): %.2f campioni\n", atStart);
        CHECK (atStart >= 0.0 && atStart < 5.0, "deriva %.2f", atStart);
    }
}

int main()
{
    testParse();
    testImpulse();
    testRests();
    testFeedback();
    testDarkening();
    testReverseRamp();
    testClicks();
    testTempoChange();
    testPatternSwapAndJumps();
    testDescribe();
    testDrift();
    testWear();
    testFreeze();
    testAvvio();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
