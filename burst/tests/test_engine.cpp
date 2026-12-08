// Test numerici del motore di Raffica. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace raffica;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;

struct RunResult
{
    std::vector<float> out[2];
    std::vector<long>  triggers;
};

// Simula l'host: blocchi di dimensione data, ppq che avanza col tempo.
// ppqAt(n) permette di simulare loop e salti; playingAt(n) lo stop del trasporto.
static RunResult run (Engine& e, const Params& p, const std::vector<float>& in, double bpm,
                      int block, std::function<double (long)> ppqAt = nullptr,
                      std::function<bool (long)> playingAt = nullptr, int channels = 2,
                      std::function<void (long, Transport&)> tweak = nullptr)
{
    RunResult r;
    for (int ch = 0; ch < channels; ++ch)
        r.out[ch] = in;

    const long N = (long) in.size();
    for (long start = 0; start < N; start += block)
    {
        const int n = (int) std::min<long> (block, N - start);
        float* io[2] = { r.out[0].data() + start, channels > 1 ? r.out[1].data() + start : nullptr };
        Transport t;
        t.bpm = bpm;
        t.playing = playingAt ? playingAt (start) : true;
        t.ppq = ppqAt ? ppqAt (start) : start * bpm / (60.0 * SR);
        if (tweak) tweak (start, t);
        e.process (io, channels, n, p, t);
        for (int tr : e.lastTriggers())
            r.triggers.push_back (start + tr);
    }
    return r;
}

static std::vector<float> ramp (long n)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) i;
    return v;
}

static std::vector<float> sine (long n, double hz, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * M_PI * hz * i / SR));
    return v;
}

static double maxStep (const std::vector<float>& v)
{
    double m = 0.0;
    for (size_t i = 1; i < v.size(); ++i) m = std::max (m, (double) std::abs (v[i] - v[i - 1]));
    return m;
}

static Pattern pat (const char* s) { Pattern p; parsePattern (s, p); return p; }

// Bordi delle fette in campioni a 120 bpm e 48 kHz (24000 campioni per quarto).
static std::vector<long> sched (const Params& p, const Pattern& pt)
{
    std::vector<double> q ((size_t) maxSlices + 1);
    const int n = buildSchedule (p, pt, 1e9, q.data(), maxSlices + 1);
    std::vector<long> s ((size_t) n + 1);
    for (int i = 0; i <= n; ++i) s[(size_t) i] = (long) std::llround (q[(size_t) i] * 24000.0);
    return s;
}

static void testParse()
{
    std::printf ("parsePattern\n");
    Pattern p;
    CHECK (parsePattern ("3 3 2", p) && p.size == 3 && p.values16[2] == 2.0, "3 3 2");
    CHECK (parsePattern ("1/2, 1/2 + 3", p) && p.size == 3 && p.values16[0] == 0.5 && p.values16[2] == 3.0, "frazioni");
    CHECK (! parsePattern ("abc", p), "testo non valido");
    CHECK (parsePattern ("0 -1 100", p) && p.size == 1 && p.values16[0] == maxSlice16, "limiti");
    CHECK (parsePattern ("0.01", p) && p.values16[0] == minSlice16, "minimo");

    std::printf ("terzine con il suffisso t\n");
    auto near = [] (double a, double b) { return std::abs (a - b) < 1e-12; };
    CHECK (parsePattern ("2t 2t 2t", p) && p.size == 3 && near (p.values16[1], 4.0 / 3.0), "2t");
    CHECK (near (patternSum16 (p), 4.0), "somma 2t 2t 2t = %g", patternSum16 (p));
    CHECK (parsePattern ("1t 4T 1/2t", p) && p.size == 3 && near (p.values16[0], 2.0 / 3.0)
           && near (p.values16[1], 8.0 / 3.0) && near (p.values16[2], 1.0 / 3.0), "1t 4T 1/2t");
    CHECK (parsePattern ("t 3", p) && p.size == 1 && p.values16[0] == 3.0, "t da solo ignorato");

    std::printf ("fette reversed con il suffisso r\n");
    CHECK (parsePattern ("4 2r 1/2r", p) && p.size == 3 && ! p.reverse[0] && p.reverse[1] && p.reverse[2]
           && p.values16[1] == 2.0 && p.values16[2] == 0.5, "4 2r 1/2r");
    CHECK (parsePattern ("2tr 2rt 2Rt", p) && p.size == 3 && p.reverse[0] && p.reverse[1] && p.reverse[2]
           && near (p.values16[0], 4.0 / 3.0) && near (p.values16[1], 4.0 / 3.0), "2tr 2rt");
    CHECK (parsePattern ("r 3", p) && p.size == 1 && ! p.reverse[0], "r da sola ignorata");
    CHECK (parsePattern ("2r", p) && near (patternSum16 (p), 2.0), "sum con r");

    std::printf ("fette of silence con il suffisso s\n");
    CHECK (parsePattern ("2 2s 1/2s 2ts 2st", p) && p.size == 5 && ! p.silent[0] && p.silent[1] && p.silent[2]
           && p.silent[3] && p.silent[4] && p.values16[2] == 0.5 && near (p.values16[3], 4.0 / 3.0), "2s 1/2s 2ts");
    CHECK (parsePattern ("2rs 2sr", p) && p.silent[0] && p.silent[1] && ! p.reverse[0] && ! p.reverse[1], "r con s ignorata");
    CHECK (parsePattern ("2 2s", p) && near (patternSum16 (p), 4.0), "il silence conta nella somma");

    std::printf ("sum come numero misto (dalla 0.4)\n");
    CHECK (formatSixteenths (8.0) == "8", "8 -> %s", formatSixteenths (8.0).c_str());
    CHECK (formatSixteenths (16.0 / 3.0) == "5⅓", "16/3 -> %s", formatSixteenths (16.0 / 3.0).c_str());
    CHECK (formatSixteenths (0.5) == "½", "1/2 -> %s", formatSixteenths (0.5).c_str());
    CHECK (formatSixteenths (21.0 / 4.0) == "5¼", "21/4 -> %s", formatSixteenths (21.0 / 4.0).c_str());
    CHECK (formatSixteenths (13.0 / 2.0) == "6½", "13/2 -> %s", formatSixteenths (13.0 / 2.0).c_str());
    CHECK (formatSixteenths (2.0 / 3.0) == "⅔", "2/3 -> %s", formatSixteenths (2.0 / 3.0).c_str());
    CHECK (formatSixteenths (6.0 + 1.0 / 12.0) == "6 1/12", "73/12 -> %s", formatSixteenths (6.0 + 1.0 / 12.0).c_str());
    CHECK (formatSixteenths (0.0) == "0", "0 -> %s", formatSixteenths (0.0).c_str());
    parsePattern ("2t 2t 1", p);
    CHECK (formatSixteenths (patternSum16 (p)) == "3⅔", "2t 2t 1 -> %s", formatSixteenths (patternSum16 (p)).c_str());
    parsePattern ("4 2 1/2", p);
    CHECK ("sum " + formatSixteenths (patternSum16 (p)) + "/16" == "sum 6½/16", "4 2 1/2 -> %s", formatSixteenths (patternSum16 (p)).c_str());
}

static void testSchedulePattern()
{
    std::printf ("schedule pattern 3 3 2, lunghezza totale 16/16\n");
    Params p; p.mode = BurstMode::pattern; p.totalQ = 4.0;
    auto s = sched (p, pat ("3 3 2"));
    const int n = (int) s.size() - 1;
    const long expected[] = { 0, 18000, 36000, 48000, 66000, 84000, 96000 };
    CHECK (n == 6, "n = %d", n);
    for (int i = 0; i <= 6 && i <= n; ++i)
        CHECK (s[(size_t) i] == expected[i], "bordo %d = %ld, atteso %ld", i, s[(size_t) i], expected[i]);

    std::printf ("schedule pattern 4 2 una volta sola, lunghezza totale 16/16\n");
    p.patternEnd = PatternEnd::normal;
    s = sched (p, pat ("4 2"));
    CHECK (s.size() == 3 && s[1] == 24000 && s[2] == 36000, "%zu bordi, fine %ld", s.size(), s.back());
    p.totalQ = 1.0;  // somma 6/16 piu' lunga del totale 4/16: taglio
    s = sched (p, pat ("4 2"));
    CHECK (s.size() == 2 && s[1] == 24000, "taglio: %zu bordi, fine %ld", s.size(), s.back());
}

static void testScheduleCurve()
{
    std::printf ("schedule curva\n");
    Params p; p.mode = BurstMode::curve; p.totalQ = 4.0;
    p.patternEnd = PatternEnd::normal;  // non conta in modo Curva

    p.shape = Shape::linear; p.curveStart16 = 1.0; p.curveEnd16 = 1.0;
    auto s = sched (p, Pattern());
    int n = (int) s.size() - 1;
    CHECK (n == 16, "costante 1/16: n = %d", n);
    for (int i = 0; i < n; ++i) CHECK (s[(size_t) i + 1] - s[(size_t) i] == 6000, "fetta %d = %ld", i, s[(size_t) i + 1] - s[(size_t) i]);

    for (Shape sh : { Shape::linear, Shape::exponential })
    {
        for (auto se : { std::pair<double,double> { 4.0, 0.5 }, { 0.5, 4.0 } })
        {
            p.shape = sh; p.curveStart16 = se.first; p.curveEnd16 = se.second;
            s = sched (p, Pattern());
            n = (int) s.size() - 1;
            CHECK (s[(size_t) n] == 96000, "fine raffica = %ld", s[(size_t) n]);
            CHECK (s[1] == (long) std::llround (se.first / 4.0 * 24000.0), "prima fetta = %ld", s[1]);
            const bool down = se.second < se.first;
            for (int i = 1; i < n - 1; ++i)  // l'ultima puo' essere troncata
            {
                const long a = s[(size_t) i] - s[(size_t) i - 1], b = s[(size_t) i + 1] - s[(size_t) i];
                CHECK (down ? b <= a : b >= a, "monotonia fetta %d: %ld -> %ld", i, a, b);
            }
        }
    }
}

static void testTriggers()
{
    std::printf ("punti di cattura: Interval 1 battuta, Offset 8/16, 120 bpm\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("4"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 2.0; p.totalQ = 1.0; p.mix = MixMode::insert;
    for (int block : { 512, 1, 333 })
    {
        e.reset();
        auto r = run (e, p, std::vector<float> (400000, 0.0f), 120.0, block);
        CHECK (r.triggers.size() == 4, "blocco %d: %zu catture", block, r.triggers.size());
        for (size_t i = 0; i < r.triggers.size(); ++i)
            CHECK (r.triggers[i] == 48000 + 96000 * (long) i, "blocco %d: cattura %zu a %ld", block, i, r.triggers[i]);
    }

    std::printf ("cattura sul primo campione se il trasporto parte sul punto\n");
    e.reset(); p.offsetQ = 0.0;
    auto r = run (e, p, std::vector<float> (1000, 0.0f), 120.0, 256);
    CHECK (! r.triggers.empty() && r.triggers[0] == 0, "prima cattura a %ld", r.triggers.empty() ? -1L : r.triggers[0]);
}

// Con ingresso a rampa (x[n] = n) e senza dissolvenze l'uscita dice esattamente
// quale campione viene letto.
static void testExactRead()
{
    std::printf ("lettura esatta, Insert, pattern 3 3 2, lunghezza totale 8/16\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 3 2"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 2.0; p.totalQ = 2.0; p.mix = MixMode::insert; p.fadeMs = 0.0;
    auto r = run (e, p, ramp (200000), 120.0, 512);
    const long bounds[] = { 0, 18000, 36000, 48000 };
    long bad = 0;
    for (long n = 0; n < 200000; ++n)
    {
        double expected = (double) n;
        const long s0 = n < 144000 ? 48000 : 144000;  // catture a 48000 e 144000
        if (n >= s0 && n < s0 + 48000)
        {
            const long rel = n - s0;
            int k = 0; while (rel >= bounds[k + 1]) ++k;
            expected = (double) (s0 + rel - bounds[k]);
        }
        if (r.out[0][(size_t) n] != (float) expected || r.out[1][(size_t) n] != (float) expected)
            if (bad++ < 5) CHECK (false, "n = %ld: %g invece di %g", n, (double) r.out[0][(size_t) n], expected);
    }
    CHECK (bad == 0, "%ld campioni sbagliati", bad);
}

static void testMixModes()
{
    std::printf ("modi di mix\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("4"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 2.0; p.totalQ = 2.0; p.fadeMs = 0.0;
    const auto in = ramp (200000);
    const long L = 24000;
    auto s0At = [] (long n) { return n < 144000 ? 48000L : 144000L; };

    p.mix = MixMode::mix; e.reset();
    auto r = run (e, p, in, 120.0, 512);
    long bad = 0;
    for (long n = 0; n < 200000; ++n)
    {
        double expected = n;
        const long s0 = s0At (n);
        if (n >= s0 + L && n < s0 + 2 * L) expected = n + (s0 + (n - s0 - L));
        if (r.out[0][(size_t) n] != (float) expected) ++bad;
    }
    CHECK (bad == 0, "Mix: %ld campioni sbagliati", bad);

    p.mix = MixMode::gate; e.reset();
    r = run (e, p, in, 120.0, 512);
    bad = 0;
    for (long n = 0; n < 200000; ++n)
    {
        double expected = 0.0;
        const long s0 = s0At (n);
        if (n >= s0 && n < s0 + 2 * L) expected = s0 + ((n - s0) % L);
        if (r.out[0][(size_t) n] != (float) expected) ++bad;
    }
    CHECK (bad == 0, "modo Gate: %ld campioni sbagliati", bad);
}

static void testClicks()
{
    std::printf ("click ai bordi delle slices (seno 220 Hz)\n");
    const auto in = sine (300000, 220.0, 0.5);
    const double natural = maxStep (in);
    for (MixMode m : { MixMode::insert, MixMode::mix, MixMode::gate })
    {
        for (BurstMode bm : { BurstMode::pattern, BurstMode::curve })
        {
            Engine e; e.prepare (SR, 2); e.setPattern (pat ("3 1.37 2 0.5"));
            Params p; p.intervalQ = 2.0; p.offsetQ = 0.75; p.totalQ = 3.0; p.mix = m; p.mode = bm;
            p.curveStart16 = 3.0; p.curveEnd16 = 0.25;
            p.fadeMs = 2.0;
            const double withFade = maxStep (run (e, p, in, 117.0, 480).out[0]);
            p.fadeMs = 0.0; e.reset();
            const double noFade = maxStep (run (e, p, in, 117.0, 480).out[0]);
            CHECK (withFade < 3.0 * natural, "mix %d modo %d: salto max %.4f (seno %.4f)", (int) m, (int) bm, withFade, natural);
            CHECK (noFade > withFade, "mix %d modo %d: senza dissolvenza %.4f non peggiore", (int) m, (int) bm, noFade);
            std::printf ("  mix %d modo %d: salto max %.4f con fade, %.4f senza (seno %.4f)\n",
                         (int) m, (int) bm, withFade, noFade, natural);
        }
    }
}

static void testRetrigger()
{
    std::printf ("Lunghezza totale piu' lunga di Interval (raffiche che si sovrappongono)\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("1 2"));
    Params p; p.intervalQ = 1.0; p.offsetQ = 0.0; p.totalQ = 8.0; p.mix = MixMode::insert; p.fadeMs = 2.0;
    const auto in = sine (200000, 220.0, 0.5);
    auto r = run (e, p, in, 120.0, 256);
    CHECK (r.triggers.size() == 9, "%zu catture", r.triggers.size());
    CHECK (maxStep (r.out[0]) < 3.0 * maxStep (in), "salto max %.4f", maxStep (r.out[0]));
}

static void testLoopAndStop()
{
    std::printf ("loop del trasporto e stop\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("2"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 0.0; p.totalQ = 2.0; p.mix = MixMode::insert;
    const long loopLen = 192000;  // 2 battute a 120 bpm
    auto ppqAt = [&] (long s) { return (s % loopLen) * 120.0 / (60.0 * SR); };
    auto r = run (e, p, std::vector<float> (3 * loopLen, 0.1f), 120.0, 500, ppqAt);
    // Il loop riparte a inizio blocco (500 divide 192000), come fanno gli host.
    const long expectedTr[] = { 0, 96000, 192000, 288000, 384000, 480000 };
    CHECK (r.triggers.size() == 6, "%zu catture", r.triggers.size());
    for (size_t i = 0; i < r.triggers.size() && i < 6; ++i)
        CHECK (r.triggers[i] == expectedTr[i], "cattura %zu a %ld", i, r.triggers[i]);

    e.reset();
    auto playing = [&] (long s) { return s < 100000 || s >= 150000; };
    auto r2 = run (e, p, sine (300000, 220.0, 0.5), 120.0, 512, nullptr, playing);
    for (long tr : r2.triggers)
        CHECK (tr < 100000 || tr >= 150000, "cattura a trasporto fermo: %ld", tr);
}

static void testStress()
{
    std::printf ("stress: parametri, blocchi e tempi variabili\n");
    unsigned s = 12345u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double (1u << 24); };

    long nonFinite = 0; double maxAbs = 0.0;
    for (int trial = 0; trial < 200; ++trial)
    {
        Engine e; e.prepare (rnd() < 0.5 ? 44100.0 : 96000.0, 2);
        Pattern pt; pt.size = 1 + (int) (rnd() * 8);
        for (int i = 0; i < pt.size; ++i) { pt.values16[(size_t) i] = minSlice16 + rnd() * 6.0; pt.reverse[(size_t) i] = rnd() < 0.4; pt.silent[(size_t) i] = rnd() < 0.2; }
        e.setPattern (pt);

        Params p;
        const double iv[] = { 0.25, 0.5, 1, 2, 4, 8, 16 };
        p.intervalQ = iv[(int) (rnd() * 7)];
        p.offsetQ = (int) (rnd() * 16) / 4.0;
        p.totalQ = (1 + (int) (rnd() * 64)) / 4.0;
        p.mode = rnd() < 0.5 ? BurstMode::pattern : BurstMode::curve;
        p.shape = rnd() < 0.5 ? Shape::linear : Shape::exponential;
        p.curveStart16 = minSlice16 + rnd() * 16; p.curveEnd16 = minSlice16 + rnd() * 16;
        p.mix = (MixMode) (int) (rnd() * 3);
        p.fadeMs = rnd() * 20;
        p.intervalBars = rnd() < 0.5 ? 0 : (rnd() < 0.5 ? 1 : 2);
        p.patternEnd = rnd() < 0.5 ? PatternEnd::repeat : PatternEnd::normal;
        const double bpm = 40 + rnd() * 160;
        const auto in = sine (120000, 50 + rnd() * 2000, 1.0);
        auto r = run (e, p, in, bpm, 1 + (int) (rnd() * 2048));
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++nonFinite; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
    }
    CHECK (nonFinite == 0, "%ld campioni non finiti", nonFinite);
    CHECK (maxAbs <= 3.0, "ampiezza massima %.3f", maxAbs);
    std::printf ("  ampiezza massima con ingresso 1.0: %.3f\n", maxAbs);
}


// Pattern suonato una volta sola: dopo la somma del pattern torna il segnale
// normale (Insert, Mix) o il silenzio (Gate), fino alla cattura successiva.
static void testPatternOnce()
{
    std::printf ("pattern 4 2 una volta sola, lunghezza totale 16/16\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("4 2"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 0.0; p.totalQ = 4.0; p.fadeMs = 0.0;
    p.patternEnd = PatternEnd::normal;
    const auto in = ramp (192000);

    for (MixMode m : { MixMode::insert, MixMode::mix, MixMode::gate })
    {
        p.mix = m; e.reset();
        auto r = run (e, p, in, 120.0, 512);
        long bad = 0;
        for (long n = 0; n < 192000; ++n)
        {
            const long s0 = n < 96000 ? 0 : 96000, rel = n - s0;
            double expected;
            if (rel < 24000)      expected = m == MixMode::gate ? (double) n : (double) n;       // originale
            else if (rel < 36000) expected = m == MixMode::mix ? n + (double) (s0 + rel - 24000)
                                                               : (double) (s0 + rel - 24000);    // ripetizione da 2/16
            else                  expected = m == MixMode::gate ? 0.0 : (double) n;              // dopo il pattern
            if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
                std::printf ("  mix %d n=%ld: %g invece di %g\n", (int) m, n, (double) r.out[0][(size_t) n], expected);
        }
        CHECK (bad == 0, "mix %d: %ld campioni sbagliati", (int) m, bad);
    }
}

// Rampa di tempo da 120 a 60 bpm durante la raffica: i bordi delle fette devono
// cadere dove la posizione musicale li raggiunge, non dove li metterebbe il tempo
// iniziale.
static void testTempoRamp()
{
    std::printf ("rampa di tempo 120 -> 60 bpm durante la raffica\n");
    const long N = 200000;
    std::vector<double> bpmAt ((size_t) N), ppqAt ((size_t) N + 1);
    ppqAt[0] = 0.0;
    for (long n = 0; n < N; ++n)
    {
        bpmAt[(size_t) n] = 120.0 - 60.0 * std::min (1.0, (double) n / 150000.0);
        ppqAt[(size_t) n + 1] = ppqAt[(size_t) n] + bpmAt[(size_t) n] / (60.0 * SR);
    }

    Engine e; e.prepare (SR, 2); e.setPattern (pat ("1 2 3"));
    Params p; p.intervalQ = 16.0; p.offsetQ = 0.0; p.totalQ = 4.0; p.mix = MixMode::insert; p.fadeMs = 0.0;
    const int block = 32;
    auto r = run (e, p, ramp (N), 120.0, block, [&] (long st) { return ppqAt[(size_t) st]; }, nullptr, 2,
                  [&] (long st, Transport& t) { t.bpm = bpmAt[(size_t) st]; });

    // Con ingresso a rampa ogni fetta ricomincia da 0 (il punto di cattura e' il campione 0).
    std::vector<long> restarts;
    for (long n = 1; n < N; ++n)
        if (r.out[0][(size_t) n] == 0.0f) restarts.push_back (n);

    const double boundsQ[] = { 0.25, 0.75, 1.5, 1.75, 2.25, 3.0, 3.25, 3.75 };  // 1 2 3 1 2 3 1 2 in sedicesimi
    long worst = 0; size_t found = 0;
    for (double b : boundsQ)
    {
        long expected = 0;
        while (expected < N && ppqAt[(size_t) expected] < b - 0.5 * bpmAt[(size_t) expected] / (60.0 * SR)) ++expected;
        long best = -1;
        for (long x : restarts) if (std::abs (x - expected) <= 2) best = x;
        if (best >= 0) { ++found; worst = std::max (worst, std::abs (best - expected)); }
        else CHECK (false, "nessuna ripartenza vicino a %ld (bordo %.2f quarti)", expected, b);
    }
    CHECK (found == 8 && worst <= 1, "bordi trovati %zu, scarto massimo %ld campioni", found, worst);
    std::printf ("  %zu bordi su 8, scarto massimo %ld campioni\n", found, worst);

    // Fine della raffica a 4 quarti dalla cattura.
    long endExpected = 0;
    while (ppqAt[(size_t) endExpected] < 4.0 - 0.5 * bpmAt[(size_t) endExpected] / (60.0 * SR)) ++endExpected;
    CHECK (r.out[0][(size_t) endExpected + 2] == (float) (endExpected + 2), "dopo la fine torna l'originale");
    CHECK (r.out[0][(size_t) endExpected - 2] != (float) (endExpected - 2), "prima della fine e' ancora burst");
}

// Cambio di metro da 4/4 a 3/4 dopo due battute, con l'inizio battuta dato
// dall'host (come fa Ableton) e senza numero di battuta.
static void testMeterChange()
{
    std::printf ("cambio di metro 4/4 -> 3/4 con inizio battuta dall'host\n");
    const double spq = 24000.0;
    auto barQAt = [] (double q) { return q < 8.0 ? 4.0 : 3.0; };
    auto barStartAt = [] (double q) { return q < 8.0 ? std::floor (q / 4.0) * 4.0 : 8.0 + std::floor ((q - 8.0) / 3.0) * 3.0; };
    auto tweak = [&] (long, Transport& t)
    {
        t.barQ = barQAt (t.ppq);
        t.hasBarStart = true;
        t.barStartPpq = barStartAt (t.ppq);
    };

    Engine e; e.prepare (SR, 2); e.setPattern (pat ("1"));
    Params p; p.offsetQ = 0.0; p.totalQ = 0.5; p.mix = MixMode::insert;
    const std::vector<float> silence (500000, 0.0f);

    for (int block : { 512, 100 })
    {
        p.intervalBars = 1; e.reset();
        auto r = run (e, p, silence, 120.0, block, nullptr, nullptr, 2, tweak);
        const long exp1[] = { 0, 4, 8, 11, 14, 17, 20 };
        CHECK (r.triggers.size() == 7, "1 battuta, blocco %d: %zu catture", block, r.triggers.size());
        for (size_t i = 0; i < r.triggers.size() && i < 7; ++i)
            CHECK (r.triggers[i] == (long) (exp1[i] * spq), "1 battuta, blocco %d: cattura %zu a %ld", block, i, r.triggers[i]);

        p.intervalBars = 2; e.reset();
        r = run (e, p, silence, 120.0, block, nullptr, nullptr, 2, tweak);
        const long exp2[] = { 0, 8, 14, 20 };
        CHECK (r.triggers.size() == 4, "2 battute, blocco %d: %zu catture", block, r.triggers.size());
        for (size_t i = 0; i < r.triggers.size() && i < 4; ++i)
            CHECK (r.triggers[i] == (long) (exp2[i] * spq), "2 battute, blocco %d: cattura %zu a %ld", block, i, r.triggers[i]);

        // Offset 4/16 dentro la battuta di 3/4.
        p.intervalBars = 1; p.offsetQ = 1.0; e.reset();
        r = run (e, p, silence, 120.0, block, nullptr, nullptr, 2, tweak);
        const long exp3[] = { 1, 5, 9, 12, 15, 18 };
        CHECK (r.triggers.size() == 6, "offset, blocco %d: %zu catture", block, r.triggers.size());
        for (size_t i = 0; i < r.triggers.size() && i < 6; ++i)
            CHECK (r.triggers[i] == (long) (exp3[i] * spq), "offset, blocco %d: cattura %zu a %ld", block, i, r.triggers[i]);
        p.offsetQ = 0.0;
    }

    // Interval come valore di nota (1/2): resta contato dall'inizio del brano.
    p.intervalBars = 0; p.intervalQ = 2.0; e.reset();
    auto r = run (e, p, silence, 120.0, 512, nullptr, nullptr, 2, tweak);
    CHECK (r.triggers.size() == 11, "1/2: %zu catture", r.triggers.size());
    for (size_t i = 0; i < r.triggers.size(); ++i)
        CHECK (r.triggers[i] == (long) (2.0 * (double) i * spq), "1/2: cattura %zu a %ld", i, r.triggers[i]);
}

static void testUiState()
{
    std::printf ("stato per l'interfaccia\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("2 2"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 2.0; p.totalQ = 2.0; p.mix = MixMode::insert;
    std::vector<float> buf (480, 0.0f), buf2 (480, 0.0f);
    float* io[2] = { buf.data(), buf2.data() };
    Transport t; t.playing = true; t.bpm = 120.0; t.ppq = 0.0;
    e.process (io, 2, 480, p, t);  // 0.02 quarti
    CHECK (! e.ui.active.load(), "attiva prima della capture");
    CHECK (std::abs (e.ui.nextQ.load() - (2.0 - 0.02)) < 1e-9, "prossima cattura fra %g quarti", e.ui.nextQ.load());

    // Salta a poco dopo la cattura (2 quarti) e avanza fino a 2.6 quarti: seconda fetta.
    for (double q = 1.98; q < 2.6; q += 0.02) { t.ppq = q; e.process (io, 2, 480, p, t); }
    CHECK (e.ui.active.load(), "non attiva durante la burst");
    CHECK (e.ui.slice.load() == 1, "fetta %d invece di 1", e.ui.slice.load());
    CHECK (std::abs (e.ui.posQ.load() - 0.6) < 0.03, "posizione %g", e.ui.posQ.load());

    t.playing = false; e.process (io, 2, 480, p, t);
    CHECK (! e.ui.playing.load(), "playing a transport stopped");
}

// Fette al contrario con ingresso a rampa: y = s0 + L-1-off (lettura all'indietro
// dal punto di cattura).
static void testReverse()
{
    std::printf ("fette reversed: lettura esatta, pattern 4 2r 2, totale 8/16\n");
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("4 2r 2"));
    Params p; p.intervalQ = 4.0; p.offsetQ = 2.0; p.totalQ = 2.0; p.mix = MixMode::insert; p.fadeMs = 0.0;
    {
        std::vector<double> q ((size_t) maxSlices + 1); bool rev[maxSlices + 1] = {};
        const int n = buildSchedule (p, pat ("4 2r 2"), 1e9, q.data(), maxSlices + 1, rev);
        CHECK (n == 3 && ! rev[0] && rev[1] && ! rev[2], "flag delle slices");
    }
    auto r = run (e, p, ramp (200000), 120.0, 512);
    long bad = 0;
    for (long n = 0; n < 200000; ++n)
    {
        const long s0 = n < 144000 ? 48000 : 144000, rel = n - s0;
        double expected = (double) n;
        if (rel >= 0 && rel < 48000)
        {
            if (rel < 24000)      expected = (double) n;                                  // originale
            else if (rel < 36000) expected = (double) (s0 + 12000 - 1 - (rel - 24000));   // 2r
            else                  expected = (double) (s0 + (rel - 36000));               // 2
        }
        if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
            std::printf ("  n=%ld: %g invece di %g\n", n, (double) r.out[0][(size_t) n], expected);
    }
    CHECK (bad == 0, "%ld campioni sbagliati", bad);

    std::printf ("slice reversed accorciata: pattern 1 2r, totale 3/16\n");
    e.setPattern (pat ("1 2r"));
    p.totalQ = 0.75;
    for (MixMode m : { MixMode::insert, MixMode::gate, MixMode::mix })
    {
        p.mix = m; e.reset();
        r = run (e, p, ramp (200000), 120.0, 512);
        bad = 0;
        for (long n = 0; n < 200000; ++n)
        {
            const long s0 = n < 144000 ? 48000 : 144000, rel = n - s0;
            double expected = m == MixMode::gate ? 0.0 : (double) n;
            if (rel >= 0 && rel < 18000)
            {
                if (rel < 6000)       expected = (double) n;                                     // originale
                else if (rel < 12000) expected = (m == MixMode::mix ? (double) n : 0.0)
                                               + (double) (s0 + 6000 - 1 - (rel - 6000));        // registrati solo 6000
                else                  expected = m == MixMode::mix ? (double) n : 0.0;           // coda muta
            }
            if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
                std::printf ("  mix %d n=%ld: %g invece di %g\n", (int) m, n, (double) r.out[0][(size_t) n], expected);
        }
        CHECK (bad == 0, "mix %d: %ld campioni sbagliati", (int) m, bad);
    }

    std::printf ("r sulla prima slice ignorata: pattern 2r 2\n");
    e.setPattern (pat ("2r 2")); p.totalQ = 1.0; p.mix = MixMode::insert; e.reset();
    r = run (e, p, ramp (100000), 120.0, 512);
    bad = 0;
    for (long n = 48000; n < 60000; ++n)
    {
        const long rel = n - 48000;
        const double expected = rel < 12000 ? (double) n : (double) (48000 + rel - 12000);
        if (r.out[0][(size_t) n] != (float) expected) ++bad;
    }
    CHECK (bad == 0, "%ld campioni sbagliati", bad);

    std::printf ("terzine e frazioni reversed: pattern 3 2tr 1/2r, totale 16/16\n");
    e.setPattern (pat ("3 2tr 1/2r")); p.totalQ = 4.0; p.offsetQ = 0.0; e.reset();
    r = run (e, p, ramp (96000), 120.0, 512);
    {
        std::vector<double> q ((size_t) maxSlices + 1); bool rev[maxSlices + 1] = {};
        const int ns = buildSchedule (p, pat ("3 2tr 1/2r"), 1e9, q.data(), maxSlices + 1, rev);
        bad = 0;
        for (int k = 1; k < ns; ++k)
        {
            const long a0 = std::llround (q[(size_t) k] * 24000.0), a1 = std::llround (q[(size_t) k + 1] * 24000.0);
            const long len = a1 - a0;
            for (long n = a0; n < a1; ++n)
            {
                const long off = n - a0;
                const double expected = rev[k] ? (double) (std::min (len, a0) - 1 - off) : (double) off;
                if (rev[k] && off >= std::min (len, a0)) continue;
                if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
                    std::printf ("  fetta %d n=%ld: %g invece di %g\n", k, n, (double) r.out[0][(size_t) n], expected);
            }
        }
        CHECK (bad == 0, "%ld campioni sbagliati", bad);
    }

    std::printf ("click con slices reversed (seno 220 Hz)\n");
    const auto in = sine (300000, 220.0, 0.5);
    const double natural = maxStep (in);
    for (const char* pt : { "3 1.37r 2 0.5r 1r", "1 2r 3r", "2tr 1/2r 3" })
        for (MixMode m : { MixMode::insert, MixMode::mix, MixMode::gate })
        {
            Engine e2; e2.prepare (SR, 2); e2.setPattern (pat (pt));
            Params q; q.intervalQ = 2.0; q.offsetQ = 0.75; q.totalQ = 3.0; q.mix = m; q.fadeMs = 2.0;
            const double withFade = maxStep (run (e2, q, in, 117.0, 480).out[0]);
            CHECK (withFade < 3.0 * natural, "'%s' mix %d: salto max %.4f (seno %.4f)", pt, (int) m, withFade, natural);
        }
}

// Fette di silenzio con ingresso a rampa, nei tre modi di mix.
static void testSilence()
{
    const auto in = ramp (200000);
    Params p; p.intervalQ = 4.0; p.offsetQ = 2.0; p.totalQ = 2.0; p.fadeMs = 0.0;
    auto s0At = [] (long n) { return n < 144000 ? 48000L : 144000L; };

    std::printf ("slice of silence in mezzo: pattern 2 2s 4, totale 8/16\n");
    for (MixMode m : { MixMode::insert, MixMode::mix, MixMode::gate })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("2 2s 4"));
        p.mix = m;
        auto r = run (e, p, in, 120.0, 512);
        long bad = 0;
        for (long n = 0; n < 200000; ++n)
        {
            const long s0 = s0At (n), rel = n - s0;
            const double dry = m == MixMode::gate ? 0.0 : (double) n;
            double expected = dry;
            if (rel >= 0 && rel < 48000)
            {
                if (rel < 12000)      expected = (double) n;                              // originale
                else if (rel < 24000) expected = m == MixMode::mix ? (double) n : 0.0;    // silenzio
                else                  expected = (m == MixMode::mix ? (double) n : 0.0) + (double) (s0 + rel - 24000);
            }
            if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
                std::printf ("  mix %d n=%ld: %g invece di %g\n", (int) m, n, (double) r.out[0][(size_t) n], expected);
        }
        CHECK (bad == 0, "mix %d: %ld campioni sbagliati", (int) m, bad);
    }

    std::printf ("prima slice of silence: pattern 2s 2 4, la registrazione continua\n");
    for (MixMode m : { MixMode::insert, MixMode::mix, MixMode::gate })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("2s 2 4"));
        p.mix = m;
        auto r = run (e, p, in, 120.0, 512);
        long bad = 0;
        for (long n = 0; n < 200000; ++n)
        {
            const long s0 = s0At (n), rel = n - s0;
            const double dry = m == MixMode::gate ? 0.0 : (double) n;
            double expected = dry;
            if (rel >= 0 && rel < 48000)
            {
                const double rep = rel < 12000 ? 0.0 : (double) (s0 + (rel < 24000 ? rel - 12000 : rel - 24000));
                if (rel < 12000) expected = m == MixMode::mix ? (double) n : 0.0;          // buco sul punto di cattura
                else             expected = (m == MixMode::mix ? (double) n : 0.0) + rep;  // ripetizioni dal punto di cattura
            }
            if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
                std::printf ("  mix %d n=%ld: %g invece di %g\n", (int) m, n, (double) r.out[0][(size_t) n], expected);
        }
        CHECK (bad == 0, "mix %d: %ld campioni sbagliati", (int) m, bad);
    }

    std::printf ("combinazioni: pattern 2ts 1/2s 2rs 1, totale 16/16\n");
    {
        Params q; q.mode = BurstMode::pattern; q.totalQ = 4.0;
        std::vector<double> b ((size_t) maxSlices + 1); bool rev[maxSlices + 1] = {}, sil[maxSlices + 1] = {};
        const int n = buildSchedule (q, pat ("2ts 1/2s 2rs 1"), 1e9, b.data(), maxSlices + 1, rev, sil);
        CHECK (n > 4 && sil[0] && sil[1] && sil[2] && ! sil[3] && ! rev[2], "flag: %d %d %d %d", sil[0], sil[1], sil[2], sil[3]);
        CHECK (std::abs (b[1] - (4.0 / 3.0) / 4.0) < 1e-12 && std::abs (b[2] - b[1] - 0.125) < 1e-12, "bordi");
    }

    std::printf ("click con slices of silence (seno 220 Hz)\n");
    const auto sn = sine (300000, 220.0, 0.5);
    const double natural = maxStep (sn);
    for (const char* pt : { "2s 1 2s 1r", "1 1s 1 1s", "3 2ts 1/2s 2" })
        for (MixMode m : { MixMode::insert, MixMode::mix, MixMode::gate })
        {
            Engine e; e.prepare (SR, 2); e.setPattern (pat (pt));
            Params q; q.intervalQ = 2.0; q.offsetQ = 0.75; q.totalQ = 3.0; q.mix = m; q.fadeMs = 2.0;
            const double withFade = maxStep (run (e, q, sn, 117.0, 480).out[0]);
            CHECK (withFade < 3.0 * natural, "'%s' mix %d: salto max %.4f (seno %.4f)", pt, (int) m, withFade, natural);
        }
}

// ---------------------------------------------------------------- 0.4

static void testDescribe()
{
    std::printf ("traduzione del pattern parola per parola\n");
    auto d = describePattern ("3 2t 2r 2s 1/2 20 abc 0 2q t 2rs");
    CHECK (d.size() == 11, "%zu parole", d.size());
    auto is = [&] (size_t i, bool ok, const char* what)
    {
        if (i >= d.size()) { CHECK (false, "manca la parola %zu", i); return; }
        CHECK (d[i].ok == ok && d[i].what == what, "parola %zu '%s': %s '%s'", i, d[i].text.c_str(),
               d[i].ok ? "ok" : "errore", d[i].what.c_str());
    };
    if (d.size() == 11)
    {
        is (0, true,  "slice 3/16");
        is (1, true,  "slice 1⅓/16 as triplet");
        is (2, true,  "slice 2/16 reversed");
        is (3, true,  "silence 2/16");
        is (4, true,  "slice ½/16");
        is (5, true,  "slice 16/16 (limited to 16/16)");
        is (6, false, "'abc': letter 'a' not recognised, use t, r or s at the end of the number");
        is (7, false, "'0': must be greater than zero");
        is (8, false, "'2q': letter 'q' not recognised, use t, r or s at the end of the number");
        is (9, false, "'t': number missing, for example 2t");
        is (10, true, "silence 2/16 (with s the r does not apply)");
    }
    d = describePattern ("2r 2");
    CHECK (! d.empty() && d[0].ok && d[0].what.find ("starts again") != std::string::npos, "r sulla prima: %s",
           d.empty() ? "" : d[0].what.c_str());
    d = describePattern ("1/0 -2 1/2/3");
    CHECK (d.size() == 3 && ! d[0].ok && ! d[1].ok && ! d[2].ok, "1/0 -2 1/2/3");
    if (d.size() == 3)
        CHECK (d[0].what == "'1/0': the denominator must be greater than zero" && d[1].what == "'-2': must be greater than zero"
               && d[2].what == "'1/2/3': not a number", "%s | %s | %s", d[0].what.c_str(), d[1].what.c_str(), d[2].what.c_str());

    // La traduzione accetta esattamente le parole che parsePattern tiene.
    const char* texts[] = { "3 3 2", "2t 2t 2t", "4,2;1+1", "0 -1 100", "abc", "2 x 3", "1/2r 2ts", "0.01" };
    for (const char* t : texts)
    {
        Pattern pp;
        const bool ok = parsePattern (t, pp);
        int nOk = 0;
        for (const auto& i : describePattern (t)) nOk += i.ok ? 1 : 0;
        CHECK ((ok ? pp.size : 0) == nOk, "'%s': parse %d fette, traduzione %d", t, ok ? pp.size : 0, nOk);
    }
    std::string many;
    for (int i = 0; i < 70; ++i) many += "1 ";
    d = describePattern (many);
    int nOk = 0;
    for (const auto& i : d) nOk += i.ok ? 1 : 0;
    CHECK (d.size() == 70 && nOk == maxPatternLen && d.back().what == "'1': beyond 64 slices, ignored", "oltre 64: %d", nOk);
}

// Host con parametri che cambiano blocco per blocco (per l'Avvio).
static RunResult runP (Engine& e, std::function<Params (long)> paramsAt, const std::vector<float>& in,
                       double bpm, int block, std::function<bool (long)> playingAt = nullptr)
{
    RunResult r;
    for (int ch = 0; ch < 2; ++ch) r.out[ch] = in;
    const long N = (long) in.size();
    for (long start = 0; start < N; start += block)
    {
        const int n = (int) std::min<long> (block, N - start);
        float* io[2] = { r.out[0].data() + start, r.out[1].data() + start };
        Transport t;
        t.bpm = bpm;
        t.playing = playingAt ? playingAt (start) : true;
        t.ppq = start * bpm / (60.0 * SR);
        e.process (io, 2, n, paramsAt (start), t);
        for (int tr : e.lastTriggers()) r.triggers.push_back (start + tr);
    }
    return r;
}

static void testAvvio()
{
    // 120 bpm, 48 kHz: 24000 campioni per quarto, 6000 per sedicesimo.
    const long Q = 24000;
    Params base; base.intervalQ = 1.0; base.offsetQ = 0.0; base.totalQ = 0.5; base.mix = MixMode::insert; base.fadeMs = 2.0;

    std::printf ("Avvio spento dall'inizio: niente catture, segnale pulito (Insert, Mix, Gate)\n");
    for (auto m : { MixMode::insert, MixMode::mix, MixMode::gate })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("1 1"));
        Params p = base; p.mix = m; p.run = false;
        const auto in = sine (100000, 220.0, 0.5);
        auto r = runP (e, [&] (long) { return p; }, in, 120.0, 512);
        long bad = 0;
        for (size_t i = 0; i < in.size(); ++i) bad += r.out[0][i] != in[i];
        CHECK (r.triggers.empty() && bad == 0, "mix %d: %zu catture, %ld campioni diversi", (int) m, r.triggers.size(), bad);
        CHECK (! e.ui.running.load() && ! e.ui.pending.load(), "stato dell'interfaccia");
    }

    std::printf ("Avvio spento durante una raffica: dissolvenza e poi segnale pulito\n");
    for (auto m : { MixMode::insert, MixMode::gate, MixMode::mix })
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("1/2 1/2"));
        Params p = base; p.mix = m; p.totalQ = 1.0; p.fadeMs = 2.0;
        const long off = 37440;   // dentro una fetta della seconda raffica, inizio di un blocco
        const auto in = sine (4 * Q, 220.0, 0.5);
        auto r = runP (e, [&] (long s) { Params q = p; q.run = s < off; return q; }, in, 120.0, 480);
        long bad = 0;
        for (long i = off + 480 + 480; i < 4 * Q; ++i) bad += r.out[0][(size_t) i] != in[(size_t) i];
        double jump = 0.0;
        for (long i = off - 10; i < off + 600; ++i)
            jump = std::max (jump, (double) std::abs (r.out[0][(size_t) i + 1] - r.out[0][(size_t) i]));
        bool late = false;
        for (long tr : r.triggers) late = late || tr >= off;
        CHECK (! late && bad == 0, "mix %d: catture dopo lo spegnimento %d, %ld campioni diversi dopo la dissolvenza", (int) m, (int) late, bad);
        CHECK (jump < 3.0 * maxStep (in), "mix %d: salto %.4f allo spegnimento", (int) m, jump);
    }

    // Accensione a 1.1 quarti (blocchi da 400 campioni: 26400 e' l'inizio di un blocco).
    const long on = 26400;
    auto onAt = [&] (Params p) { return [p, on] (long s) { Params q = p; q.run = s >= on; return q; }; };
    auto check = [&] (const char* name, Params p, std::vector<long> expect, long N)
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("2"));
        auto r = runP (e, onAt (p), std::vector<float> ((size_t) N, 0.0f), 120.0, 400);
        bool same = r.triggers.size() == expect.size();
        for (size_t i = 0; same && i < expect.size(); ++i) same = r.triggers[i] == expect[i];
        std::string got;
        for (long t : r.triggers) got += std::to_string (t) + " ";
        CHECK (same, "%s: catture %s", name, got.c_str());
    };

    std::printf ("accensione con quantizza e riferimento\n");
    Params p = base;
    p.refStart = false; p.startQuant = StartQuant::sixteenth;
    check ("brano, 1/16", p, { 2 * Q, 3 * Q }, 4 * Q - 1);
    p.startQuant = StartQuant::none;
    check ("brano, nessuna", p, { 2 * Q, 3 * Q }, 4 * Q - 1);
    p.refStart = true; p.startQuant = StartQuant::sixteenth;
    check ("avvio, 1/16", p, { Q + Q / 4, 2 * Q + Q / 4, 3 * Q + Q / 4 }, 4 * Q);
    p.startQuant = StartQuant::none;
    check ("avvio, nessuna", p, { on, on + Q, on + 2 * Q }, 4 * Q);
    p.startQuant = StartQuant::bar;
    check ("avvio, 1 battuta", p, { 4 * Q, 5 * Q }, 6 * Q - 1);
    p.offsetQ = 0.5; p.startQuant = StartQuant::sixteenth;
    check ("avvio, 1/16, Offset 2/16", p, { Q + Q / 4 + Q / 2, 2 * Q + Q / 4 + Q / 2 }, 3 * Q);
    p.offsetQ = 0.0; p.intervalQ = 4.0; p.intervalBars = 1; p.startQuant = StartQuant::sixteenth;
    check ("avvio, 1/16, Interval 1 battuta", p, { Q + Q / 4, 5 * Q + Q / 4 }, 9 * Q);
    p.refStart = false;
    check ("brano, 1/16, Interval 1 battuta", p, { 4 * Q, 8 * Q }, 9 * Q);
    p.startQuant = StartQuant::bar; p.intervalBars = 0; p.intervalQ = 1.0;
    check ("brano, 1 battuta", p, { 4 * Q, 5 * Q }, 6 * Q - 1);

    std::printf ("prima dell'avvio quantizzato passa il segnale pulito, poi l'effetto\n");
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("1"));
        Params q = base; q.mix = MixMode::gate; q.refStart = true; q.startQuant = StartQuant::bar;
        const auto in = sine (6 * Q, 220.0, 0.5);
        auto r = runP (e, onAt (q), in, 120.0, 400);
        long bad = 0;
        for (long i = 0; i < 4 * Q - 480; ++i) bad += r.out[0][(size_t) i] != in[(size_t) i];
        CHECK (bad == 0, "%ld campioni diversi prima dell'avvio", bad);
        // Dopo l'avvio, in Gate, fra una raffica e l'altra c'e' silenzio.
        double after = 0.0;
        for (long i = 4 * Q + Q / 2 + 1000; i < 5 * Q - 10; ++i) after = std::max (after, (double) std::abs (r.out[0][(size_t) i]));
        CHECK (after < 1e-6, "Gate dopo l'avvio fra due raffiche: %.4f", after);
        CHECK (maxStep (r.out[0]) < 3.0 * maxStep (in), "salto max %.4f", maxStep (r.out[0]));
    }

    std::printf ("riferimento avvio: la griglia riparte quando parte il trasporto\n");
    {
        Engine e; e.prepare (SR, 2); e.setPattern (pat ("2"));
        Params q = base; q.refStart = true; q.startQuant = StartQuant::none;
        std::vector<float> buf (400, 0.0f), buf2 (400, 0.0f);
        float* io[2] = { buf.data(), buf2.data() };
        std::vector<long> tr;
        for (long s = 0; s < 3 * Q; s += 400)
        {
            Transport t; t.bpm = 120.0;
            t.playing = s >= 4000;   // parte a 4000 campioni dalla posizione 10,3 quarti
            t.ppq = 10.3 + (t.playing ? (s - 4000) / (double) Q : 0.0);
            e.process (io, 2, 400, q, t);
            for (int x : e.lastTriggers()) tr.push_back (s + x);
        }
        CHECK (tr.size() == 3 && tr[0] == 4000 && tr[1] == 4000 + Q && tr[2] == 4000 + 2 * Q,
               "%zu catture, prima a %ld", tr.size(), tr.empty() ? -1L : tr[0]);
    }

    std::printf ("Avvio acceso di serie: come la 0.3\n");
    {
        Params d;
        CHECK (d.run && d.startQuant == StartQuant::sixteenth && ! d.refStart, "valori di serie");
    }
}

static void testLimiter()
{
    std::printf ("limitatore di sicurezza\n");
    SafetyLimiter lim; lim.prepare (SR);
    auto runLim = [&] (std::vector<float> a, std::vector<float> b)
    {
        float* io[2] = { a.data(), b.data() };
        for (size_t s = 0; s < a.size(); s += 256)
        {
            float* p[2] = { io[0] + s, io[1] + s };
            lim.process (p, 2, (int) std::min<size_t> (256, a.size() - s));
        }
        return std::make_pair (a, b);
    };

    // Sotto -1 dBFS il suono non cambia (bit per bit).
    lim.reset();
    const auto quiet = sine (96000, 220.0, 0.89);
    auto r = runLim (quiet, quiet);
    long diff = 0;
    for (size_t i = 0; i < quiet.size(); ++i) diff += r.first[i] != quiet[i];
    CHECK (diff == 0 && lim.minGain() == 1.0, "sotto -1 dBFS: %ld campioni diversi", diff);

    // Sopra: mai oltre 0 dBFS, e il picco resta vicino alla soglia.
    lim.reset();
    const auto loud = sine (96000, 220.0, 4.0);
    r = runLim (loud, sine (96000, 330.0, 0.1));
    double peak = 0.0, peakR = 0.0;
    for (size_t i = 0; i < loud.size(); ++i)
    {
        peak = std::max (peak, (double) std::abs (r.first[i]));
        peakR = std::max (peakR, (double) std::abs (r.second[i]));
    }
    CHECK (peak <= 1.0 && peak <= 0.8913 + 1e-4, "picco %.5f", peak);
    CHECK (peakR < 0.05, "canali collegati: picco destro %.4f", peakR);

    // Dopo il colpo il guadagno torna a 1 e il suono torna identico.
    std::vector<float> burst (96000 * 3, 0.0f);
    for (size_t i = 0; i < burst.size(); ++i) burst[i] = (float) ((i < 4800 ? 3.0 : 0.5) * std::sin (2.0 * M_PI * 220.0 * i / SR));
    lim.reset();
    r = runLim (burst, burst);
    diff = 0;
    for (size_t i = 96000 * 2; i < burst.size(); ++i) diff += r.first[i] != burst[i];
    CHECK (diff == 0, "dopo il rilascio: %ld campioni diversi", diff);
    double tenth = 0.0;
    const long rel = 4800 + 4800;   // 100 ms dopo
    for (long i = rel - 200; i < rel + 200; ++i) tenth = std::max (tenth, (double) std::abs (r.first[(size_t) i]));
    CHECK (tenth > 0.5 * 0.6 && tenth < 0.5, "100 ms dopo il colpo il livello e' %.3f (deve risalire)", tenth);

    // Valori non finiti: azzerati.
    lim.reset();
    std::vector<float> bad = { 0.1f, NAN, INFINITY, -INFINITY, 0.2f };
    r = runLim (bad, bad);
    bool finite = true;
    for (float v : r.first) finite = finite && std::isfinite (v) && std::abs (v) <= 1.0f;
    CHECK (finite && r.first[0] == 0.1f, "valori non finiti");

    // Motore + limitatore con raffiche che si sovrappongono a volume alto.
    Engine e; e.prepare (SR, 2); e.setPattern (pat ("1 2"));
    Params p; p.intervalQ = 1.0; p.offsetQ = 0.0; p.totalQ = 8.0; p.mix = MixMode::mix; p.fadeMs = 2.0;
    auto out = run (e, p, sine (200000, 220.0, 0.95), 120.0, 256);
    lim.reset();
    float* io[2] = { out.out[0].data(), out.out[1].data() };
    lim.process (io, 2, (int) out.out[0].size());
    double m = 0.0;
    for (float v : out.out[0]) m = std::max (m, (double) std::abs (v));
    CHECK (m <= 1.0, "motore + limitatore: picco %.4f", m);
    std::printf ("  Mix a 0.95 con raffiche sovrapposte: picco %.4f, guadagno minimo %.3f\n", m, lim.minGain());
}

int main()
{
    testParse();
    testSchedulePattern();
    testScheduleCurve();
    testTriggers();
    testExactRead();
    testMixModes();
    testClicks();
    testRetrigger();
    testLoopAndStop();
    testStress();
    testPatternOnce();
    testTempoRamp();
    testMeterChange();
    testUiState();
    testReverse();
    testSilence();
    testDescribe();
    testAvvio();
    testLimiter();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
