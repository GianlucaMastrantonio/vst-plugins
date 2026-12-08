// Test numerici del motore di Grani. Uscita 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace grani;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;

struct Run
{
    std::vector<float> out[2];
    std::vector<long> spawnAt;
    std::vector<SpawnInfo> spawns;
};

struct Host
{
    std::function<double (long)> ppqAt;      // posizione all'inizio del blocco
    std::function<double (long)> bpmAt;
    std::function<bool (long)> playingAt;
    std::function<Params (long)> paramsAt;
};

static Run run (Engine& e, const Params& p, const std::vector<float>& in, double bpm, int block,
                Host h = {})
{
    Run r;
    r.out[0] = in; r.out[1] = in;
    const long N = (long) in.size();
    for (long s = 0; s < N; s += block)
    {
        const int n = (int) std::min<long> (block, N - s);
        float* io[2] = { r.out[0].data() + s, r.out[1].data() + s };
        Transport t;
        t.bpm = h.bpmAt ? h.bpmAt (s) : bpm;
        t.playing = h.playingAt ? h.playingAt (s) : true;
        t.hasPpq = true;
        t.ppq = h.ppqAt ? h.ppqAt (s) : s * bpm / (60.0 * SR);
        e.process (io, 2, n, h.paramsAt ? h.paramsAt (s) : p, t);
        for (const auto& sp : e.lastSpawns())
        {
            r.spawnAt.push_back (s + sp.sample);
            r.spawns.push_back (sp);
        }
    }
    return r;
}

static Lines lines (const char* times, const char* pitches = "0", const char* positions = "0")
{
    Lines l;
    parseTimes (times, l.times);
    parsePitches (pitches, l.pitches);
    parsePositions (positions, l.positions);
    return l;
}

static std::vector<float> ramp (long n) { std::vector<float> v ((size_t) n); for (long i = 0; i < n; ++i) v[(size_t) i] = (float) i; return v; }
static std::vector<float> dc (long n, float a) { return std::vector<float> ((size_t) n, a); }
static std::vector<float> sine (long n, double hz, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * M_PI * hz * i / SR));
    return v;
}

static Params patternParams()
{
    Params p;
    p.mode = Mode::pattern;
    p.sizeMs = 50.0;
    p.shape = Shape::sharp;
    p.dryGain = 0.0;
    p.wetGain = 1.0;
    return p;
}

// ------------------------------------------------------------------ test

static void testParse()
{
    std::printf ("lettura delle righe\n");
    TimeLine t;
    CHECK (parseTimes ("2 1 1 2r 2s", t) && t.size == 5, "tempi: %d", t.size);
    CHECK (t.steps[3].reverse && ! t.steps[3].rest && t.steps[4].rest, "suffissi r e s");
    CHECK (parseTimes ("2tr", t) && t.size == 1 && std::abs (t.steps[0].len16 - 4.0 / 3.0) < 1e-12 && t.steps[0].reverse, "2tr");
    CHECK (parseTimes ("2rt 1/2s 2rs", t) && t.size == 3 && t.steps[1].rest && std::abs (t.steps[1].len16 - 0.5) < 1e-12
           && t.steps[2].rest && ! t.steps[2].reverse, "combinazioni");
    CHECK (! parseTimes ("abc", t), "testo non valido");
    ValueLine v;
    CHECK (parsePitches ("0 7 12 -5 +3.5", v) && v.size == 5 && v.values[3] == -5.0 && v.values[4] == 3.5, "altezze");
    CHECK (parsePitches ("100", v) && v.values[0] == maxPitchSt, "altezza limitata");
    CHECK (parsePositions ("0 4 2t 1/2", v) && v.size == 4 && std::abs (v.values[2] - 4.0 / 3.0) < 1e-12 && v.values[3] == 0.5, "posizioni");
    CHECK (! parsePositions ("-3", v), "posizione negativa rifiutata");
    CHECK (fullCycleGrains (lines ("1 1 2", "0 1 2 3", "0 1 2")) == 12, "ciclo 12");
    CHECK (fullCycleGrains (lines ("1 1s 2", "0 1 2 3", "0 1 2")) == 12, "ciclo con rest 12");
    CHECK (fullCycleGrains (lines ("1s", "0", "0")) == 0, "solo pause");
    CHECK (formatSixteenths (16.0 / 3.0) == "5⅓" && formatSixteenths (8.0) == "8", "frazioni");
}

static void testPatternTiming()
{
    std::printf ("tempi dei grains a tempo costante (1 1 2 a 120 bpm)\n");
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1 1 2"));
        auto r = run (e, patternParams(), std::vector<float> (100000, 0.1f), 120.0, block);
        // Bordi a 0, 6000, 12000, poi ogni 24000.
        std::vector<long> expected;
        for (long c = 0; c < 5; ++c)
            for (long b : { 0L, 6000L, 12000L })
                if (c * 24000 + b < 100000) expected.push_back (c * 24000 + b);
        CHECK (r.spawnAt.size() == expected.size(), "blocco %d: %zu grani, attesi %zu", block, r.spawnAt.size(), expected.size());
        for (size_t i = 0; i < std::min (r.spawnAt.size(), expected.size()); ++i)
            CHECK (r.spawnAt[i] == expected[i], "blocco %d: grano %zu a %ld, atteso %ld", block, i, r.spawnAt[i], expected[i]);
    }

    std::printf ("rampa di tempo 120 -> 60 bpm\n");
    const long N = 300000;
    std::vector<double> q ((size_t) N + 1), bpmv ((size_t) N + 1);
    q[0] = 0.0;
    for (long i = 0; i <= N; ++i)
    {
        bpmv[(size_t) i] = 120.0 - 60.0 * (double) i / N;
        if (i > 0) q[(size_t) i] = q[(size_t) i - 1] + bpmv[(size_t) i - 1] / (60.0 * SR);
    }
    std::vector<long> expected;
    for (int k = 0; k < 200; ++k)
    {
        const double b = k * 0.25;
        for (long i = 0; i < N; ++i)
            if (q[(size_t) i] + 1e-9 >= b) { expected.push_back (i); break; }
    }
    for (int block : { 1, 512 })
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1"));
        Host h;
        h.ppqAt = [&] (long s) { return q[(size_t) s]; };
        h.bpmAt = [&] (long s) { return bpmv[(size_t) s]; };
        auto r = run (e, patternParams(), std::vector<float> ((size_t) N, 0.1f), 120.0, block, h);
        long worst = 0;
        const size_t m = std::min (r.spawnAt.size(), expected.size());
        for (size_t i = 0; i < m; ++i) worst = std::max (worst, std::labs (r.spawnAt[i] - expected[i]));
        CHECK (r.spawnAt.size() == expected.size(), "blocco %d: %zu grani, attesi %zu", block, r.spawnAt.size(), expected.size());
        CHECK (worst <= (block == 1 ? 0 : 2), "blocco %d: scarto massimo %ld campioni", block, worst);
        std::printf ("  blocco %d: %zu grani, scarto massimo %ld campioni\n", block, m, worst);
    }

    std::printf ("trasporto fermo: la griglia continua con il BPM comunicato\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1"));
        Host h; h.playingAt = [] (long) { return false; };
        auto r = run (e, patternParams(), std::vector<float> (60000, 0.1f), 120.0, 256, h);
        bool regular = r.spawnAt.size() >= 8;
        for (size_t i = 1; i < r.spawnAt.size(); ++i) regular = regular && r.spawnAt[i] - r.spawnAt[i - 1] == 6000;
        CHECK (regular, "%zu grani, non a 6000 campioni l'uno dall'altro", r.spawnAt.size());
    }
}

// Con ingresso a rampa (x[n] = n) l'uscita nel tratto piatto dell'inviluppo dice
// esattamente da dove legge il grano.
static long checkRampGrains (const Run& r, bool reverse, long& checked)
{
    long bad = 0;
    for (size_t i = 0; i < r.spawns.size(); ++i)
    {
        const auto& s = r.spawns[i];
        const long n0 = r.spawnAt[i];
        const double head = (double) n0 + 1.0;
        const int fadeIn = 48, fadeOut = std::min (240, s.length / 4);
        for (int a = fadeIn + 1; a < s.length - fadeOut - 1; ++a)
        {
            const long n = n0 + a;
            if (n >= (long) r.out[0].size()) break;
            const double expected = reverse ? head - s.delay - a : head - s.delay + a;
            if (expected < 2.0) continue;   // prima dell'inizio della registrazione: zeri
            ++checked;
            if (std::abs (r.out[0][(size_t) n] - expected) > 1e-3 * std::max (1.0, std::abs (expected)) && bad++ < 3)
                std::printf ("  n=%ld: %g invece di %g\n", n, (double) r.out[0][(size_t) n], expected);
        }
    }
    return bad;
}

static void testPositionsAndReverse()
{
    std::printf ("posizioni esatte (rampa, righe 0 e 4/16)\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("4", "0", "0 4"));
        auto r = run (e, patternParams(), ramp (200000), 120.0, 512);
        long checked = 0;
        const long bad = checkRampGrains (r, false, checked);
        CHECK (bad == 0 && checked > 5000, "%ld errori su %ld campioni", bad, checked);
        bool delaysOk = r.spawns.size() >= 6;
        for (size_t i = 0; i < r.spawns.size(); ++i)
        {
            // grano numero k = indice del passo: posizione 0 (minimo 4 campioni) o 24000
            const long k = r.spawnAt[i] / 24000;
            const double want = (k % 2 == 0) ? 4.0 : 24000.0;
            delaysOk = delaysOk && std::abs (r.spawns[i].delay - want) < 1e-9;
        }
        CHECK (delaysOk, "ritardi dei grains diversi da 4 e 24000");
    }
    std::printf ("grani reversed (rampa, 4r)\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("4r", "0", "0"));
        auto r = run (e, patternParams(), ramp (200000), 120.0, 512);
        long checked = 0;
        const long bad = checkRampGrains (r, true, checked);
        CHECK (bad == 0 && checked > 5000, "%ld errori su %ld campioni", bad, checked);
        bool neg = ! r.spawns.empty();
        for (auto& s : r.spawns) neg = neg && s.rate < 0.0;
        CHECK (neg, "velocita' non negativa");
    }
    std::printf ("direzione globale reversed\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("4", "0", "0"));
        auto p = patternParams(); p.direction = Direction::reverse;
        auto r = run (e, p, ramp (200000), 120.0, 512);
        long checked = 0;
        CHECK (checkRampGrains (r, true, checked) == 0 && checked > 5000, "direzione globale");
    }
}

static double measureFreq (const std::vector<float>& v, long from, long to)
{
    std::vector<double> crossings;
    for (long i = from + 1; i < to; ++i)
    {
        const double a = v[(size_t) i - 1], b = v[(size_t) i];
        if (a < 0.0 && b >= 0.0) crossings.push_back ((double) (i - 1) + a / (a - b));
    }
    if (crossings.size() < 3) return 0.0;
    return SR * (double) (crossings.size() - 1) / (crossings.back() - crossings.front());
}

static void testPitch()
{
    std::printf ("altezze (seno 440 Hz, legato, righe +7, -12, +12, +3,5)\n");
    for (double st : { 7.0, -12.0, 12.0, 3.5 })
    {
        Engine e; e.prepare (SR, 2);
        char buf[32]; std::snprintf (buf, sizeof buf, "%g", st);
        e.setLines (lines ("4", buf, "0"));
        auto p = patternParams(); p.legato = true;
        auto r = run (e, p, sine (200000, 440.0, 0.5), 120.0, 512);
        // Grano del terzo quarto (n = 48000 .. 72000): si misura nel mezzo.
        const double f = measureFreq (r.out[0], 50000, 70000);
        const double want = 440.0 * std::pow (2.0, st / 12.0);
        CHECK (std::abs (f - want) / want < 0.002, "%+g st: %.3f Hz invece di %.3f", st, f, want);
        std::printf ("  %+g semitoni: %.3f Hz (atteso %.3f)\n", st, f, want);
    }
    std::printf ("righe che scorrono con le pause (1 1s 2, altezze 0 12 7)\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1 1s 2", "0 12 7", "0"));
        auto r = run (e, patternParams(), sine (200000, 220.0, 0.5), 120.0, 512);
        // passi a 0, 6000 (pausa), 12000, 24000, ...: grani 0,1,2,3,... => 0,12,7,0,12,7
        const double rates[] = { 1.0, 2.0, std::pow (2.0, 7.0 / 12.0) };
        bool ok = r.spawns.size() >= 5;
        for (size_t i = 0; i < r.spawns.size(); ++i)
        {
            const long n = r.spawnAt[i];
            const long c = n / 24000, b = n % 24000;
            CHECK (b == 0 || b == 12000, "grano su una pausa a %ld", n);
            const long grainNo = c * 2 + (b == 0 ? 0 : 1);
            ok = ok && std::abs (r.spawns[i].rate - rates[grainNo % 3]) < 1e-9;
        }
        CHECK (ok, "altezze non nell'ordine 0 12 7");
    }
}

static void testFreeze()
{
    std::printf ("congelamento\n");
    Engine e; e.prepare (SR, 2); e.setLines (lines ("1", "0", "0"));
    auto p = patternParams();
    const long N = 200000, freezeAt = 512 * 188;
    auto in = ramp (N);
    for (long i = freezeAt; i < N; ++i) in[(size_t) i] = 0.0f;   // dopo il congelamento entra silenzio
    Host h;
    h.paramsAt = [&] (long s) { auto q = p; q.freeze = s >= freezeAt; return q; };
    int64_t writtenAtFreeze = -1;
    Run r;
    r.out[0] = in; r.out[1] = in;
    for (long s = 0; s < N; s += 512)
    {
        float* io[2] = { r.out[0].data() + s, r.out[1].data() + s };
        Transport t; t.playing = true; t.hasPpq = true; t.bpm = 120.0; t.ppq = s / 24000.0;
        e.process (io, 2, (int) std::min<long> (512, N - s), h.paramsAt (s), t);
        if (s == freezeAt) writtenAtFreeze = e.written();
    }
    CHECK (writtenAtFreeze == freezeAt && e.written() == freezeAt, "scritti %lld campioni, attesi %ld",
           (long long) e.written(), freezeAt);
    // Dopo il congelamento l'ingresso e' zero, ma i grani continuano a leggere la rampa congelata.
    double maxOut = 0.0, minPositive = 1e9;
    for (long i = freezeAt + 6000; i < N; ++i)
    {
        maxOut = std::max (maxOut, (double) r.out[0][(size_t) i]);
        if (r.out[0][(size_t) i] > 1.0f) minPositive = std::min (minPositive, (double) r.out[0][(size_t) i]);
    }
    CHECK (maxOut > 1000.0 && maxOut <= (double) freezeAt, "uscita dopo il congelamento: massimo %.1f", maxOut);
    std::printf ("  scritti %lld campioni, uscita congelata fra %.0f e %.0f\n", (long long) e.written(), minPositive, maxOut);
}

static void testLegato()
{
    std::printf ("legato: i grains si passano il testimone senza buchi (ingresso costante)\n");
    for (Shape sh : { Shape::soft, Shape::sharp })
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1 1 2", "0", "0"));
        auto p = patternParams(); p.legato = true; p.shape = sh;
        auto r = run (e, p, dc (200000, 1.0f), 120.0, 512);
        double worst = 0.0;
        for (long i = 30000; i < 190000; ++i) worst = std::max (worst, std::abs (r.out[0][(size_t) i] - 1.0));
        CHECK (worst < 1e-5, "forma %d: scarto massimo da 1: %g", (int) sh, worst);
    }
    std::printf ("legato con pausa: silenzio durante la pausa\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1 1s 2", "0", "0"));
        auto p = patternParams(); p.legato = true;
        auto r = run (e, p, dc (200000, 1.0f), 120.0, 512);
        // passo 1 (pausa) fra 30000 e 36000 nel secondo ciclo: dopo la dissolvenza deve tacere
        double m = 0.0;
        for (long i = 24000 + 6000 + 200; i < 24000 + 12000; ++i) m = std::max (m, (double) std::abs (r.out[0][(size_t) i]));
        CHECK (m < 1e-6, "durante la pausa: %g", m);
    }
}

static void testDeterminism()
{
    std::printf ("determinismo e seme\n");
    const auto in = sine (150000, 330.0, 0.5);
    for (Mode m : { Mode::pattern, Mode::cloud })
    {
        for (double rnd : { 0.0, 0.6 })
        {
            Params p = patternParams(); p.mode = m; p.randomness = rnd; p.shape = Shape::soft; p.positionMs = 50.0;
            Engine a; a.prepare (SR, 2); a.setLines (lines ("1 2 1r", "0 7 12", "0 4"));
            Engine b; b.prepare (SR, 2); b.setLines (lines ("1 2 1r", "0 7 12", "0 4"));
            auto ra = run (a, p, in, 120.0, 512);
            auto rb = run (b, p, in, 120.0, 333);
            long diff = 0;
            for (size_t i = 0; i < in.size(); ++i) if (ra.out[0][i] != rb.out[0][i]) ++diff;
            CHECK (diff == 0, "modo %d casualita' %.1f: %ld campioni diversi", (int) m, rnd, diff);
        }
        // casualita' diversa da zero cambia davvero qualcosa
        Params p0 = patternParams(); p0.mode = m; p0.shape = Shape::soft;
        Params p1 = p0; p1.randomness = 0.6;
        Engine a; a.prepare (SR, 2); a.setLines (lines ("1 2 1r", "0 7 12", "0 4"));
        Engine b; b.prepare (SR, 2); b.setLines (lines ("1 2 1r", "0 7 12", "0 4"));
        auto ra = run (a, p0, in, 120.0, 512), rb = run (b, p1, in, 120.0, 512);
        long diff = 0;
        for (size_t i = 0; i < in.size(); ++i) if (ra.out[0][i] != rb.out[0][i]) ++diff;
        CHECK (diff > 1000, "modo %d: la casualita' non cambia l'uscita", (int) m);
    }
    std::printf ("seme che riparte all'avvio del trasporto\n");
    {
        Params p = patternParams(); p.mode = Mode::cloud; p.randomness = 0.8; p.shape = Shape::soft;
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1"));
        const auto in = sine (96000, 330.0, 0.5);
        // due riproduzioni uguali separate da uno stop (bordi multipli del blocco)
        const long stopAt = 94 * 512, restartAt = 102 * 512;
        Host h; h.playingAt = [=] (long s) { return s < stopAt || s >= restartAt; };
        h.ppqAt = [=] (long s) { return (s < stopAt ? s : s - restartAt) / 24000.0; };
        std::vector<float> longIn ((size_t) restartAt + 48000);
        for (size_t i = 0; i < longIn.size(); ++i) longIn[i] = in[i % 48000];
        auto r = run (e, p, longIn, 120.0, 512, h);
        // i tempi dei grani dopo il riavvio coincidono con quelli del primo avvio
        std::vector<long> first, second;
        for (long s : r.spawnAt) { if (s < stopAt) first.push_back (s); else if (s >= restartAt) second.push_back (s - restartAt); }
        bool same = ! first.empty() && second.size() + 2 >= first.size();
        for (size_t i = 0; same && i < std::min (first.size(), second.size()); ++i) same = first[i] == second[i];
        CHECK (same, "tempi diversi dopo il riavvio (%zu e %zu grani)", first.size(), second.size());
    }
}

static double maxStep (const std::vector<float>& v, long from, long to)
{
    double m = 0.0;
    for (long i = std::max (1L, from); i < to; ++i) m = std::max (m, (double) std::abs (v[(size_t) i] - v[(size_t) i - 1]));
    return m;
}

static void testClicks()
{
    std::printf ("bordi dei grains senza click\n");
    {
        Params p = patternParams(); p.mode = Mode::cloud; p.density = 5.0; p.sizeMs = 100.0; p.shape = Shape::soft;
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1"));
        auto r = run (e, p, dc (150000, 1.0f), 120.0, 512);
        const double s = maxStep (r.out[0], 20000, 150000);
        CHECK (s < 0.002, "morbida su ingresso costante: salto %.5f", s);
        std::printf ("  morbida, ingresso costante: salto massimo %.5f\n", s);
        p.shape = Shape::sharp;
        Engine e2; e2.prepare (SR, 2); e2.setLines (lines ("1"));
        auto r2 = run (e2, p, dc (150000, 1.0f), 120.0, 512);
        const double s2 = maxStep (r2.out[0], 20000, 150000);
        CHECK (s2 < 0.03, "tagliente su ingresso costante: salto %.5f", s2);
        std::printf ("  tagliente, ingresso costante: salto massimo %.5f\n", s2);
    }
    {
        const auto in = sine (200000, 220.0, 0.5);
        const double natural = maxStep (in, 1, 200000);
        for (Shape sh : { Shape::soft, Shape::sharp })
        {
            Params p = patternParams(); p.legato = true; p.shape = sh;
            Engine e; e.prepare (SR, 2); e.setLines (lines ("1 1 2r 1t 1t 1t", "0 7 -5 12", "0 2 1"));
            auto r = run (e, p, in, 120.0, 512);
            const double s = maxStep (r.out[0], 30000, 200000);
            CHECK (s < 4.0 * natural, "legato forma %d sul seno: salto %.4f (seno %.4f)", (int) sh, s, natural);
            std::printf ("  legato forma %d, seno: salto massimo %.4f (seno %.4f)\n", (int) sh, s, natural);
        }
    }
}

static void testStress()
{
    std::printf ("stress: parametri, blocchi, tempi, loop, stop e congelamenti casuali\n");
    unsigned s = 4242u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double (1u << 24); };
    long nonFinite = 0; double maxAbs = 0.0; int drops = 0;
    for (int trial = 0; trial < 120; ++trial)
    {
        Engine e; e.prepare (rnd() < 0.5 ? 44100.0 : 96000.0, 2);
        const char* times[] = { "1 1 2", "1t 1t 1t 2r", "4 2s 2r", "1/2 1/2 1 3r", "16 1s", "1" };
        const char* pitches[] = { "0", "0 7 12", "-24 24", "12.5 -7.25", "0 0 36" };
        const char* poss[] = { "0", "0 4 8", "16 32 64", "1/2 1t" };
        e.setLines (lines (times[(int) (rnd() * 6)], pitches[(int) (rnd() * 5)], poss[(int) (rnd() * 4)]));
        Params p;
        p.mode = rnd() < 0.5 ? Mode::cloud : Mode::pattern;
        p.density = 1 + rnd() * 199;
        p.sizeMs = 5 + rnd() * 495;
        p.legato = rnd() < 0.5;
        p.shape = rnd() < 0.5 ? Shape::soft : Shape::sharp;
        p.positionMs = rnd() * 7000;
        p.pitchSt = -24 + rnd() * 48;
        p.direction = rnd() < 0.5 ? Direction::forward : Direction::reverse;
        p.randomness = rnd();
        p.dryGain = 1.0; p.wetGain = 1.0;
        const double bpm = 40 + rnd() * 200;
        const int block = 1 + (int) (rnd() * 2048);
        const auto in = sine (100000, 60 + rnd() * 3000, 1.0);
        Host h;
        const long loop = 20000 + (long) (rnd() * 40000);
        h.ppqAt = [&, loop] (long t) { return (t % loop) * bpm / (60.0 * 44100.0); };
        h.playingAt = [] (long t) { return (t / 30000) % 3 != 2; };
        h.paramsAt = [p] (long t) { auto q = p; q.freeze = (t / 25000) % 2 == 1; return q; };
        auto r = run (e, p, in, bpm, block, h);
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++nonFinite; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
        drops += e.droppedGrains();
    }
    CHECK (nonFinite == 0, "%ld campioni non finiti", nonFinite);
    CHECK (maxAbs < 12.0, "ampiezza massima %.3f", maxAbs);
    std::printf ("  ampiezza massima %.3f (ingresso 1.0, originale e grani a 0 dB), grani scartati %d\n", maxAbs, drops);
}


static void testDescribe()
{
    std::printf ("traduzione dal vivo delle righe\n");
    auto d = describeTimes ("3 2tr 2s 2x 0 1/0 2tt ~2");
    CHECK (d.size() == 8, "%zu parole", d.size());
    if (d.size() == 8)
    {
        CHECK (d[0].ok && d[0].what == "3/16", "'%s'", d[0].what.c_str());
        CHECK (d[1].ok && d[1].what == "1⅓/16 as triplet reversed", "'%s'", d[1].what.c_str());
        CHECK (d[2].ok && d[2].what == "rest 2/16", "'%s'", d[2].what.c_str());
        CHECK (! d[3].ok && d[3].what == "'2x': letter 'x' not recognised, use t, r or s at the end of the number", "'%s'", d[3].what.c_str());
        CHECK (! d[4].ok && d[4].what.find ("greater than zero") != std::string::npos, "'%s'", d[4].what.c_str());
        CHECK (! d[5].ok && d[5].what.find ("fraction") != std::string::npos, "'%s'", d[5].what.c_str());
        CHECK (! d[6].ok && d[6].what.find ("repeated") != std::string::npos, "'%s'", d[6].what.c_str());
        CHECK (! d[7].ok && d[7].what.find ("glide") != std::string::npos, "'%s'", d[7].what.c_str());
    }
    // Le parole valide della traduzione sono esattamente quelle lette dal plugin.
    for (const char* text : { "3 2tr 2s 2x 0 1/0", "16 16 16 16 4", "1/2 1t 2rs", "abc 1" })
    {
        TimeLine t; const bool ok = parseTimes (text, t);
        int good = 0; for (auto& i : describeTimes (text)) if (i.ok) ++good;
        CHECK ((ok ? t.size : 0) == good, "'%s': %d lette, %d valide nella traduzione", text, ok ? t.size : 0, good);
    }
    auto pd = describePitches ("0 7 -5.5 +3 x 99");
    CHECK (pd.size() == 6 && pd[1].what == "+7 st" && pd[2].what == "-5.5 st" && pd[0].what == "0 st"
           && ! pd[4].ok && pd[5].ok && pd[5].what == "+36 st (limited to +36 st)", "altezze");
    auto xd = describePositions ("0 4 2t 2r -1 q");
    CHECK (xd.size() == 6 && xd[0].what == "now" && xd[1].what == "4/16 back" && xd[2].what == "1⅓/16 back as triplet"
           && ! xd[3].ok && xd[3].what.find ("only in the times") != std::string::npos && ! xd[4].ok && ! xd[5].ok, "posizioni");
}

// Simula un host in cui l'interruttore Avvio cambia all'inizio di certi blocchi.
static Run runAvvio (Engine& e, Params base, long N, int block, std::function<bool (long)> runAt, double bpm = 120.0)
{
    Host h;
    h.paramsAt = [base, runAt] (long s) { auto q = base; q.run = runAt (s); return q; };
    return run (e, base, std::vector<float> ((size_t) N, 0.1f), bpm, block, h);
}

static void testStart()
{
    std::printf ("Avvio: accensione a meta' blocco con quantizzazione 1/16\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1"));
        Params p = patternParams(); p.startQuant = StartQuant::sixteenth;
        // spento fino al blocco che parte a 50176 (98 * 512): la prossima suddivisione e' 54000
        auto r = runAvvio (e, p, 100000, 512, [] (long s) { return s >= 98 * 512; });
        CHECK (! r.spawnAt.empty() && r.spawnAt[0] == 54000, "primo grano a %ld, atteso 54000", r.spawnAt.empty() ? -1L : r.spawnAt[0]);
        CHECK (54000 % 512 != 0, "il punto non cade a inizio blocco");
        bool grid = true;
        for (size_t i = 1; i < r.spawnAt.size(); ++i) grid = grid && r.spawnAt[i] - r.spawnAt[i - 1] == 6000;
        CHECK (grid, "dopo l'accensione i grains non seguono la griglia");
    }
    std::printf ("Avvio: accensione senza quantizzazione, riferimento avvio\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("3 1", "0 12", "0"));
        Params p = patternParams(); p.startQuant = StartQuant::none; p.refStart = true;
        const long on = 101 * 512;   // 51712: non e' su nessuna suddivisione
        auto r = runAvvio (e, p, 120000, 512, [=] (long s) { return s >= on; });
        const long expected[] = { on, on + 18000, on + 24000, on + 42000, on + 48000 };
        CHECK (r.spawnAt.size() >= 5, "%zu grani", r.spawnAt.size());
        for (size_t i = 0; i < std::min<size_t> (5, r.spawnAt.size()); ++i)
            CHECK (r.spawnAt[i] == expected[i], "grano %zu a %ld, atteso %ld", i, r.spawnAt[i], expected[i]);
        CHECK (! r.spawns.empty() && std::abs (r.spawns[0].rate - 1.0) < 1e-9 && r.spawns.size() > 1
               && std::abs (r.spawns[1].rate - 2.0) < 1e-9, "le altezze non ripartono dalla prima");
    }
    std::printf ("Avvio: spento e riacceso riparte da capo (riferimento avvio, 1/16)\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("3 1", "0 12 7", "0"));
        Params p = patternParams(); p.startQuant = StartQuant::sixteenth; p.refStart = true;
        const long off = 60 * 512, on2 = 150 * 512;   // 30720 spento, 76800 riacceso
        auto r = runAvvio (e, p, 140000, 512, [=] (long s) { return s < off || s >= on2; });
        // prima accensione a 0: grani a 0, 18000, 24000; poi spento; riacceso a 76800 -> 78000 (1/16)
        std::vector<long> after;
        std::vector<double> rates;
        for (size_t i = 0; i < r.spawnAt.size(); ++i)
            if (r.spawnAt[i] >= on2) { after.push_back (r.spawnAt[i]); rates.push_back (r.spawns[i].rate); }
        bool none = true;
        for (long s : r.spawnAt) none = none && (s < off || s >= on2);
        CHECK (none, "grani partiti mentre Start era spento");
        CHECK (after.size() >= 3 && after[0] == 78000 && after[1] == 78000 + 18000 && after[2] == 78000 + 24000,
               "dopo la riaccensione: %ld %ld %ld", after.size() > 0 ? after[0] : -1L, after.size() > 1 ? after[1] : -1L,
               after.size() > 2 ? after[2] : -1L);
        CHECK (rates.size() >= 3 && std::abs (rates[0] - 1.0) < 1e-9 && std::abs (rates[1] - 2.0) < 1e-9,
               "le altezze non ripartono dalla prima");
    }
    std::printf ("Avvio: riferimento brano, la griglia e le righe restano quelle del brano\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("3 1", "0 12 7", "0"));
        Params p = patternParams(); p.startQuant = StartQuant::none; p.refStart = false;
        const long off = 60 * 512, on2 = 150 * 512;
        auto r = runAvvio (e, p, 140000, 512, [=] (long s) { return s < off || s >= on2; });
        Engine ref; ref.prepare (SR, 2); ref.setLines (lines ("3 1", "0 12 7", "0"));
        auto rr = run (ref, p, std::vector<float> (140000, 0.1f), 120.0, 512);
        // dopo la riaccensione i grani coincidono con quelli di chi non ha mai spento
        std::vector<long> a, b; std::vector<double> ra, rb;
        for (size_t i = 0; i < r.spawnAt.size(); ++i)  if (r.spawnAt[i] >= on2)  { a.push_back (r.spawnAt[i]);  ra.push_back (r.spawns[i].rate); }
        for (size_t i = 0; i < rr.spawnAt.size(); ++i) if (rr.spawnAt[i] >= on2) { b.push_back (rr.spawnAt[i]); rb.push_back (rr.spawns[i].rate); }
        CHECK (a == b && ra == rb && ! a.empty(), "%zu e %zu grani dopo la riaccensione", a.size(), b.size());
    }
    std::printf ("Avvio: valori predefiniti identici al comportamento senza Avvio\n");
    {
        Params p = patternParams();   // run = true, 1/16, riferimento brano
        CHECK (p.run && p.startQuant == StartQuant::sixteenth && ! p.refStart, "valori predefiniti");
    }
    std::printf ("Start: i grains in corso si spengono da soli (niente taglio)\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("4"));
        Params p = patternParams(); p.sizeMs = 200.0;   // 9600 campioni
        auto in = dc (60000, 1.0f);
        Host h; h.paramsAt = [p] (long s) { auto q = p; q.run = s < 24064; return q; };   // spento poco dopo il grano a 24000
        auto r = run (e, p, in, 120.0, 512, h);
        CHECK (std::abs (r.out[0][24000 + 5000]) > 0.5f, "il grano a 24000 e' stato tagliato");
        CHECK (std::abs (r.out[0][48000 + 100]) < 1e-7f, "grano partito dopo lo spegnimento");
    }
    std::printf ("Avvio: nuvola spenta e riaccesa\n");
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1"));
        Params p = patternParams(); p.mode = Mode::cloud; p.density = 10; p.startQuant = StartQuant::bar;
        auto r = runAvvio (e, p, 200000, 512, [] (long s) { return s < 20000 || s >= 100000; });
        bool ok = true; long firstAfter = -1;
        for (long s : r.spawnAt) { if (s >= 20480 && s < 100352) ok = false; if (s >= 100352 && firstAfter < 0) firstAfter = s; }
        CHECK (ok, "grani della cloud mentre era spenta");
        CHECK (firstAfter == 192000, "prima nuvola dopo la riaccensione a %ld, attesa 192000 (battuta successiva)", firstAfter);
    }
}


// ------------------------------------------------------------------ nuovi test 0.2

static void testFormat()
{
    std::printf ("formato misto /16 (somme e durate)\n");
    struct { double v; const char* s; } cases[] = {
        { 13.0 / 2.0, "6½" }, { 16.0 / 3.0, "5⅓" }, { 2.0 / 3.0, "⅔" }, { 8.0, "8" }, { 0.125, "⅛" },
        { 7.0 / 4.0, "1¾" }, { 64.0, "64" }, { 1.0 + 1.0 / 6.0, "1⅙" }, { 7.0 / 24.0, "7/24" } };
    for (auto& c : cases)
        CHECK (formatSixteenths (c.v) == c.s, "%g: '%s' invece di '%s'", c.v, formatSixteenths (c.v).c_str(), c.s);
    TimeLine t;
    CHECK (parseTimes ("4 2 1/2", t) && formatSixteenths (timesSum16 (t)) + "/16" == "6½/16", "sum 6½/16");
    CHECK (parseTimes ("2t 2t 2t 2", t) && formatSixteenths (timesSum16 (t)) + "/16" == "6/16", "sum con terzine");
    // Nessuna frazione impropria nelle traduzioni: mai "13/2", sempre "/16" in fondo al numero.
    for (const char* text : { "13/2 2t 1/2r 5/3s 64", "4/3 3/2t 1/3" })
        for (auto& i : describeTimes (text))
        {
            CHECK (i.ok && i.what.find ("/16") != std::string::npos, "'%s': '%s'", i.text.c_str(), i.what.c_str());
            CHECK (i.what.find ("13/2") == std::string::npos && i.what.find ("4/3") == std::string::npos
                   && i.what.find ("3/2") == std::string::npos && i.what.find ("5/3") == std::string::npos,
                   "frazione impropria in '%s'", i.what.c_str());
        }
    auto d = describeTimes ("13/2 2t 1/16");
    CHECK (d.size() == 3 && d[0].what == "6½/16" && d[1].what == "1⅓/16 as triplet"
           && d[2].what == "⅛/16 (limited to ⅛/16)", "'%s' '%s' '%s'",
           d.size() > 0 ? d[0].what.c_str() : "", d.size() > 1 ? d[1].what.c_str() : "", d.size() > 2 ? d[2].what.c_str() : "");
    auto x = describePositions ("1/2 99");
    CHECK (x.size() == 2 && x[0].what == "½/16 back" && x[1].what == "64/16 back (limited to 64/16)", "posizioni");
    auto e = describeTimes ("s r");
    CHECK (e.size() == 2 && e[0].what == "'s': number missing, for example 2s" && e[1].what == "'r': number missing, for example 2r",
           "'%s' '%s'", e.size() > 0 ? e[0].what.c_str() : "", e.size() > 1 ? e[1].what.c_str() : "");
}

// Ampiezza della componente a 'hz' (DFT con finestra di Hann).
static double toneAmp (const std::vector<float>& v, long from, long n, double hz)
{
    double re = 0.0, im = 0.0, ws = 0.0;
    for (long i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * (i + 0.5) / n);
        const double ph = 2.0 * M_PI * hz * (double) i / SR;
        re += w * v[(size_t) (from + i)] * std::cos (ph);
        im -= w * v[(size_t) (from + i)] * std::sin (ph);
        ws += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / ws;
}

// Seno 'fin' trasposto di 'st' semitoni (riga delle altezze, legato morbido): ampiezza a 'fout'.
static double transposedAmp (bool aa, double st, double fin, double fout)
{
    Engine e; e.prepare (SR, 2); e.setAntiAliasing (aa);
    // Oltre +36 (limite della riga) il resto va nell'altezza globale.
    char b[32]; std::snprintf (b, sizeof b, "%g", std::min (st, maxPitchSt));
    e.setLines (lines ("4", b, "0"));
    auto p = patternParams(); p.legato = true; p.shape = Shape::soft;
    p.pitchSt = st - std::min (st, maxPitchSt);
    auto r = run (e, p, sine (480000, fin, 0.5), 120.0, 512);
    return toneAmp (r.out[0], 430000, 32768, fout);
}

static double dB (double a) { return 20.0 * std::log10 (std::max (1e-12, a)); }

static void testAntiAliasing()
{
    std::printf ("anti-aliasing in trasposizione verso l'alto (48 kHz, seno 0,5)\n");
    // Per ogni trasposizione: un seno che finisce in banda (riferimento) e uno che sopra
    // i 24 kHz si ripiegherebbe a 12 kHz. Livello del ripiegamento rispetto al riferimento.
    struct Case { double st, refIn, refOut, aliasIn, aliasOut; };
    const Case cases[] = {
        { 12.0, 4000.0,  8000.0, 18000.0, 12000.0 },   // 2x: 36 kHz -> 12 kHz
        { 24.0, 2000.0,  8000.0,  9000.0, 12000.0 },   // 4x: 36 kHz -> 12 kHz
        { 36.0, 1000.0,  8000.0,  4500.0, 12000.0 },   // 8x
        { 48.0,  500.0,  8000.0,  2250.0, 12000.0 },   // 16x (riga +36 e altezza +12, limite del motore)
        { 7.0,  4000.0,  4000.0 * std::pow (2.0, 7.0 / 12.0), 20000.0, 48000.0 - 20000.0 * std::pow (2.0, 7.0 / 12.0) },
    };
    for (const auto& c : cases)
    {
        double res[2], ref[2];
        for (int aa = 0; aa < 2; ++aa)
        {
            ref[aa] = transposedAmp (aa == 1, c.st, c.refIn, c.refOut);
            res[aa] = transposedAmp (aa == 1, c.st, c.aliasIn, c.aliasOut);
        }
        const double before = dB (res[0] / ref[0]), after = dB (res[1] / ref[1]);
        std::printf ("  %+3g st: seno %5.0f Hz, ripiegamento a %5.0f Hz: prima %6.1f dB, dopo %6.1f dB"
                     " (riferimento %4.0f -> %5.0f Hz: prima %5.2f dB, dopo %5.2f dB)\n",
                     c.st, c.aliasIn, c.aliasOut, before, after, c.refIn, c.refOut, dB (ref[0] / 0.5), dB (ref[1] / 0.5));
        CHECK (after < -60.0, "%+g st: ripiegamento a %.1f dB", c.st, after);
        CHECK (after < before - 20.0, "%+g st: miglioramento di soli %.1f dB", c.st, before - after);
        CHECK (std::abs (dB (ref[1] / ref[0])) < 0.3, "%+g st: riferimento cambiato di %.2f dB", c.st, dB (ref[1] / ref[0]));
    }

    std::printf ("banda passante: alti trasposti\n");
    for (auto c : { std::make_pair (12.0, 9000.0), std::make_pair (24.0, 4500.0), std::make_pair (12.0, 9500.0) })
    {
        const double fo = c.second * std::pow (2.0, c.first / 12.0);
        const double a = dB (transposedAmp (true, c.first, c.second, fo) / 0.5);
        const double h = dB (transposedAmp (false, c.first, c.second, fo) / 0.5);
        std::printf ("  %+3g st: %5.0f -> %5.0f Hz: prima %5.2f dB, dopo %5.2f dB\n", c.first, c.second, fo, h, a);
        CHECK (a > -1.5, "%+g st, %g Hz: %.2f dB", c.first, fo, a);
    }

    std::printf ("senza trasposizione verso l'alto la reading e' quella della 0.1 (bit per bit)\n");
    {
        auto pr = patternParams(); pr.legato = false; pr.sizeMs = 120.0; pr.shape = Shape::soft;
        auto pc = pr; pc.mode = Mode::cloud; pc.pitchSt = -7.0; pc.density = 30.0;
        auto pf = pr; pf.freeze = false; pf.direction = Direction::reverse;
        const Params ps[] = { pr, pc, pf };
        const char* pitchLines[] = { "0 -12 -5 -0.5", "0", "0 -7" };
        for (int i = 0; i < 3; ++i)
        {
            Run r[2];
            for (int aa = 0; aa < 2; ++aa)
            {
                Engine e; e.prepare (SR, 2); e.setAntiAliasing (aa == 1);
                e.setLines (lines ("2 1 1 2r 2s", pitchLines[i], "0 2 4"));
                r[aa] = run (e, ps[i], sine (200000, 330.0, 0.5), 120.0, 512);
            }
            long diff = 0;
            for (size_t n = 0; n < r[0].out[0].size(); ++n) diff += r[0].out[0][n] != r[1].out[0][n];
            CHECK (diff == 0, "caso %d: %ld campioni diversi", i, diff);
        }
    }

    std::printf ("margine dalla testa: i grains trasposti non leggono campioni non ancora scritti\n");
    {
        // 1 fino a N0, poi zeri: davanti alla testa ci sono gli uni di 8 secondi prima.
        // Se un grano leggesse oltre la testa, l'uscita non sarebbe zero.
        const long N0 = 400000, N = N0 + 200000;
        std::vector<float> in ((size_t) N, 0.0f);
        for (long i = 0; i < N0; ++i) in[(size_t) i] = 1.0f;
        Engine e; e.prepare (SR, 2);
        e.setLines (lines ("1 1r", "12 24 36 48 7 19 31 43", "0"));
        auto p = patternParams(); p.sizeMs = 20.0;
        auto r = run (e, p, in, 120.0, 512);
        double worst = 0.0;
        for (long i = N0 + 30000; i < N; ++i) worst = std::max (worst, (double) std::abs (r.out[0][(size_t) i]));
        CHECK (worst < 1e-6 && r.spawns.size() >= 50, "uscita %.3g dopo gli zeri (%zu grani)", worst, r.spawns.size());
        bool marginOk = true;
        for (auto& sp : r.spawns)
        {
            const double ar = std::abs (sp.rate);
            const double need = sp.rate > 0 ? (ar - 1.0) * sp.length + 4.0 + Engine::aaMargin (ar)
                                            : 3.0 + Engine::aaMargin (ar);
            marginOk = marginOk && sp.delay >= need - 1e-6;
        }
        CHECK (marginOk, "ritardo sotto il margine");
        std::printf ("  margini: %.0f campioni fino a 2x, %.0f a 4x, %.0f a 8x, %.0f a 16x\n",
                     Engine::aaMargin (2.0), Engine::aaMargin (4.0), Engine::aaMargin (8.0), Engine::aaMargin (16.0));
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

    // Valori non finiti: azzerati.
    lim.reset();
    std::vector<float> bad = { 0.1f, NAN, INFINITY, -INFINITY, 0.2f };
    r = runLim (bad, bad);
    bool fin = true;
    for (float v : r.first) fin = fin && std::isfinite (v) && std::abs (v) <= 1.0f;
    CHECK (fin, "valori non finiti in output");

    // Grani forti sommati all'originale: con il limitatore mai sopra 0 dBFS.
    {
        Engine e; e.prepare (SR, 2); e.setLines (lines ("1", "0 12 24", "0 1 2"));
        auto p = patternParams(); p.dryGain = 2.0; p.wetGain = 2.0; p.sizeMs = 300.0;
        auto rr = run (e, p, sine (200000, 220.0, 0.9), 120.0, 512);
        double before = 0.0;
        for (float v : rr.out[0]) before = std::max (before, (double) std::abs (v));
        lim.reset();
        auto lr = runLim (rr.out[0], rr.out[1]);
        double after = 0.0;
        for (float v : lr.first) after = std::max (after, (double) std::abs (v));
        for (float v : lr.second) after = std::max (after, (double) std::abs (v));
        std::printf ("  grani a +6 dB sull'originale: picco %.2f prima del limitatore, %.4f dopo\n", before, after);
        CHECK (before > 1.0 && after <= 1.0, "picco %.4f", after);
    }
}

int main()
{
    testParse();
    testPatternTiming();
    testPositionsAndReverse();
    testPitch();
    testFreeze();
    testLegato();
    testDeterminism();
    testClicks();
    testStress();
    testDescribe();
    testStart();
    testFormat();
    testAntiAliasing();
    testLimiter();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
