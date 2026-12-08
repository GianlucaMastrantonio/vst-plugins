// Test numerici del motore di Errori. Uscita 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <set>
#include <vector>

using namespace errori;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;

struct Run
{
    std::vector<float> out[2];
    std::vector<long> at;
    std::vector<EventInfo> ev;
};

struct Host
{
    std::function<double (long)> bpmAt;        // tempo del blocco che parte a s
    std::function<bool (long)> playingAt;
    std::function<Params (long)> paramsAt;
    bool integratePpq = false;                 // ppq accumulato blocco per blocco (rampe)
    std::vector<double>* blockPpq = nullptr;   // per i test: ppq all'inizio di ogni blocco
};

static Run run (Engine& e, const Params& p, const std::vector<float>& in, double bpm, int block, Host h = {})
{
    Run r;
    r.out[0] = in; r.out[1] = in;
    const long N = (long) in.size();
    double ppq = 0.0;
    for (long s = 0; s < N; s += block)
    {
        const int n = (int) std::min<long> (block, N - s);
        float* io[2] = { r.out[0].data() + s, r.out[1].data() + s };
        Transport t;
        t.bpm = h.bpmAt ? h.bpmAt (s) : bpm;
        t.playing = h.playingAt ? h.playingAt (s) : true;
        t.hasPpq = true;
        t.ppq = h.integratePpq ? ppq : s * bpm / (60.0 * SR);
        if (h.blockPpq) h.blockPpq->push_back (t.ppq);
        e.process (io, 2, n, h.paramsAt ? h.paramsAt (s) : p, t);
        ppq += n * t.bpm / (60.0 * SR);
        for (const auto& ev : e.lastEvents()) { r.at.push_back (s + ev.sample); r.ev.push_back (ev); }
    }
    return r;
}

static Sequence seqOf (const char* s) { Sequence q; parseSequence (s, q); return q; }
static std::vector<float> ramp (long n) { std::vector<float> v ((size_t) n); for (long i = 0; i < n; ++i) v[(size_t) i] = (float) i; return v; }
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
static Params exact()   // senza dissolvenze
{
    Params p;
    p.fadeMs = 0.0;
    return p;
}

static void testParse()
{
    std::printf ("lettura della sequence\n");
    Sequence s;
    CHECK (parseSequence ("skip - - hole loop - bit -", s) && s.size == 8, "esempio: %d", s.size);
    CHECK (s.steps[0] == Kind::skip && s.steps[1] == Kind::none && s.steps[3] == Kind::hole
           && s.steps[4] == Kind::loop && s.steps[6] == Kind::bits, "tipi");
    CHECK (parseSequence ("sa lo bu bi", s) && s.size == 4 && s.steps[0] == Kind::skip && s.steps[1] == Kind::loop
           && s.steps[2] == Kind::hole && s.steps[3] == Kind::bits, "abbreviazioni");
    CHECK (parseSequence ("SKIP Hole bits", s) && s.size == 3 && s.steps[1] == Kind::hole, "inglese e maiuscole");
    CHECK (! parseSequence ("s t r ~", s), "lettere comuni rifiutate");
    CHECK (! parseSequence ("b 3 xyz", s), "parole non valide");
    const auto d = describeSequence ("skip s b 3 bi xyz -");
    CHECK (d.size() == 7, "%zu parole", d.size());
    CHECK (d[0].ok && d[0].what == "skip", "skip");
    CHECK (! d[1].ok && d[1].what.find ("t, r, s and ~") != std::string::npos, "s: %s", d[1].what.c_str());
    CHECK (! d[2].ok && d[2].what.find ("two letters") != std::string::npos, "b: %s", d[2].what.c_str());
    CHECK (! d[3].ok && d[3].what.find ("numbers") != std::string::npos, "3: %s", d[3].what.c_str());
    CHECK (d[4].ok && d[4].what == "bit", "bi");
    CHECK (! d[5].ok, "xyz");
    CHECK (d[6].ok && d[6].what == "none", "-");
    // Le parole valide nella traduzione sono quelle lette dal plugin.
    const char* texts[] = { "skip - - hole loop - bit -", "sa x lo 4 bu", "- - -", "bi bits bit" };
    for (const char* t : texts)
    {
        Sequence q; const bool ok = parseSequence (t, q);
        int valid = 0; for (const auto& i : describeSequence (t)) if (i.ok) ++valid;
        CHECK ((ok ? q.size : 0) == valid, "'%s': %d contro %d", t, ok ? q.size : 0, valid);
    }
}

static void testGrid()
{
    std::printf ("errori ai campioni della grid (120 bpm)\n");
    for (double stepQ : { 0.25, 0.125, 0.0625 })
        for (int block : { 512, 1, 333 })
        {
            Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("hole"));
            Params p = exact(); p.stepQ = stepQ; p.kinds[2].steps = 0.25;
            auto r = run (e, p, std::vector<float> (60000, 0.5f), 120.0, block);
            const long step = (long) std::lround (stepQ * 24000.0);
            bool ok = ! r.at.empty();
            for (size_t i = 0; i < r.at.size(); ++i) ok = ok && r.at[i] == (long) i * step;
            CHECK (ok && (long) r.at.size() == (60000 + step - 1) / step, "passo %g blocco %d: %zu errori, primo %ld",
                   stepQ, block, r.at.size(), r.at.empty() ? -1L : r.at[0]);
        }

    std::printf ("rampa di tempo 120 -> 60 bpm\n");
    for (int block : { 1, 512 })
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("ho"));
        Params p = exact(); p.kinds[2].steps = 0.25;
        Host h;
        h.integratePpq = true;
        h.bpmAt = [] (long s) { return 120.0 - 60.0 * std::min (1.0, s / 192000.0); };
        std::vector<double> bp; h.blockPpq = &bp;
        auto r = run (e, p, std::vector<float> (240000, 0.5f), 120.0, block, h);
        // Atteso: primo campione di ogni blocco in cui la posizione supera k * 0.25.
        std::vector<long> expected;
        long k = 0;
        for (size_t b = 0; b < bp.size(); ++b)
        {
            const long s0 = (long) b * block;
            const int n = (int) std::min<long> (block, 240000 - s0);
            const double dq = h.bpmAt (s0) / (60.0 * SR);
            for (int i = 0; i < n; ++i)
                while (std::floor ((bp[b] + i * dq) / 0.25 + 1e-9) >= (double) k) { expected.push_back (s0 + i); ++k; }
        }
        int match = 0; long worst = 0;
        for (size_t i = 0; i < std::min (expected.size(), r.at.size()); ++i)
        {
            worst = std::max (worst, std::labs (expected[i] - r.at[i]));
            if (expected[i] == r.at[i]) ++match;
        }
        CHECK (r.at.size() == expected.size() && worst == 0, "blocco %d: %zu errori contro %zu, scarto %ld",
               block, r.at.size(), expected.size(), worst);
        std::printf ("  blocco %d: %d errori su %zu al campione atteso\n", block, match, expected.size());
    }

    std::printf ("trasporto fermo: la grid continua con il BPM comunicato\n");
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("ho"));
        Params p = exact(); p.kinds[2].steps = 0.25;
        Host h; h.playingAt = [] (long) { return false; };
        auto r = run (e, p, std::vector<float> (30000, 0.5f), 120.0, 256, h);
        CHECK (r.at.size() == 5 && r.at[1] == 6000, "%zu errori", r.at.size());
    }
}

static void testKinds()
{
    std::printf ("skip: fragment ripetuto a jumps (ingresso a rampa, senza dissolvenze)\n");
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("- skip"));
        Params p = exact(); p.kinds[0].fragmentMs = 40.0; p.kinds[0].repeats = 3;   // 1920 x 3 = 5760
        auto r = run (e, p, ramp (60000), 120.0, 512);
        long bad = 0;
        for (long n = 0; n < 60000; ++n)
        {
            const long t0 = (n / 12000) * 12000 + 6000;
            double expected = (double) n;
            if (n >= t0 && n < t0 + 5760) expected = (double) (t0 - 1920 + (n - t0) % 1920);
            if (r.out[0][(size_t) n] != (float) expected && bad++ < 3)
                std::printf ("  n=%ld: %g invece di %g\n", n, (double) r.out[0][(size_t) n], expected);
        }
        CHECK (bad == 0, "%ld campioni sbagliati", bad);
        CHECK (! r.ev.empty() && r.ev[0].length == 5760 && r.ev[0].fragment == 1920, "lunghezze");
    }

    std::printf ("loop: fragment minuscolo per tutta la length\n");
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("- loop"));
        Params p = exact(); p.kinds[1].fragmentMs = 20.0; p.kinds[1].steps = 1.0;   // 960, 6000
        auto r = run (e, p, ramp (60000), 120.0, 333);
        long bad = 0;
        for (long n = 0; n < 60000; ++n)
        {
            const long t0 = (n / 12000) * 12000 + 6000;
            double expected = (double) n;
            if (n >= t0 && n < t0 + 6000) expected = (double) (t0 - 960 + (n - t0) % 960);
            if (r.out[1][(size_t) n] != (float) expected) ++bad;
        }
        CHECK (bad == 0, "%ld campioni sbagliati", bad);
    }

    std::printf ("hole: zero esatto\n");
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("- hole"));
        Params p = exact(); p.kinds[2].steps = 0.5;   // 3000
        const auto in = sine (60000, 330.0, 0.8);
        auto r = run (e, p, in, 120.0, 512);
        long bad = 0;
        for (long n = 0; n < 60000; ++n)
        {
            const long t0 = (n / 12000) * 12000 + 6000;
            const bool inHole = n >= t0 && n < t0 + 3000;
            const float expected = inHole ? 0.0f : in[(size_t) n];
            if (r.out[0][(size_t) n] != expected) ++bad;
        }
        CHECK (bad == 0, "%ld campioni sbagliati", bad);
    }

    std::printf ("bit: meno risoluzione e campionamento ridotto\n");
    {
        const auto in = sine (48000, 220.0, 0.9);
        double prevErr = 0.0;
        for (double amount : { 0.2, 0.5, 1.0 })
        {
            Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("bit"));
            Params p = exact(); p.kinds[3].amount = amount; p.kinds[3].steps = 1.0;   // sempre in errore
            auto r = run (e, p, in, 120.0, 512);
            const int bits = (int) std::lround (16.0 - 14.0 * amount);
            const int hold = 1 + (int) std::lround (amount * 31.0);
            const double scale = std::ldexp (1.0, bits - 1);
            long offGrid = 0, changesInside = 0;
            double err2 = 0.0;
            for (long n = 0; n < 48000; ++n)
            {
                const double y = r.out[0][(size_t) n];
                if (std::abs (y * scale - std::round (y * scale)) > 1e-6) ++offGrid;
                const long local = n % 6000;   // ogni passo un errore nuovo che riparte
                if (local % hold != 0 && n > 0 && r.out[0][(size_t) n] != r.out[0][(size_t) n - 1]) ++changesInside;
                err2 += (y - in[(size_t) n]) * (y - in[(size_t) n]);
            }
            const double rmsErr = std::sqrt (err2 / 48000.0);
            const double flipRate = (double) changesInside / 48000.0;
            CHECK (offGrid == 0, "quantita' %g: %ld campioni fuori dalla griglia di %d bit", amount, offGrid, bits);
            CHECK (flipRate <= 2.5 * 0.02 * amount + 0.002, "quantita' %g: cambi dentro la tenuta %.4f", amount, flipRate);
            CHECK (rmsErr > prevErr, "quantita' %g: errore %.5f non maggiore di %.5f", amount, rmsErr, prevErr);
            std::printf ("  quantita' %.1f: %d bit, tenuta %d campioni, errore rms %.4f\n", amount, bits, hold, rmsErr);
            prevErr = rmsErr;
        }
    }
}

static void testRandom()
{
    std::printf ("casualita' 0: deterministico; stesso seme: stessa uscita\n");
    const auto in = sine (96000, 247.0, 0.7);
    {
        Params p; p.stepQ = 0.125;
        Engine a; a.prepare (SR, 2); a.setSequence (seqOf ("skip - loop hole - bit"));
        Engine b; b.prepare (SR, 2); b.setSequence (seqOf ("skip - loop hole - bit"));
        auto ra = run (a, p, in, 120.0, 512), rb = run (b, p, in, 120.0, 97);
        CHECK (ra.out[0] == rb.out[0], "casualita' 0 con blocchi diversi");
        // Il tipo di ogni errore e' quello scritto.
        const Kind order[] = { Kind::skip, Kind::none, Kind::loop, Kind::hole, Kind::none, Kind::bits };
        bool ok = true;
        for (const auto& ev : ra.ev) ok = ok && ev.kind == order[ev.step % 6];
        CHECK (ok && ra.ev.size() == 21, "%zu errori nell'ordine scritto", ra.ev.size());
    }
    {
        Params p; p.stepQ = 0.125; p.randomness = 0.6;
        Engine a; a.prepare (SR, 2); a.setSequence (seqOf ("skip - loop hole"));
        Engine b; b.prepare (SR, 2); b.setSequence (seqOf ("skip - loop hole"));
        auto ra = run (a, p, in, 120.0, 512), rb = run (b, p, in, 120.0, 512);
        CHECK (ra.out[0] == rb.out[0], "stesso seme, stessa uscita");
        a.reset();
        auto rc = run (a, p, in, 120.0, 512);
        CHECK (rc.out[0] == ra.out[0], "dopo il reset riparte uguale");
        Params p0 = p; p0.randomness = 0.0;
        Engine c; c.prepare (SR, 2); c.setSequence (seqOf ("skip - loop hole"));
        auto r0 = run (c, p0, in, 120.0, 512);
        CHECK (r0.out[0] != ra.out[0], "la casualita' cambia qualcosa");
    }

    std::printf ("pesi rispettati (20000 passi, casualita' 100%%)\n");
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("-"));
        Params p = exact(); p.randomness = 1.0; p.stepQ = 0.0625;
        p.weights = { 1.0, 3.0, 0.0, 6.0, 0.0 };
        for (auto& k : p.kinds) { k.steps = 0.25; k.fragmentMs = 5.0; k.repeats = 1; }
        const long steps = 20000, spStep = 300;   // 600 bpm, 1/64 = 300 campioni
        auto r = run (e, p, std::vector<float> ((size_t) (steps * spStep), 0.1f), 600.0, 2048);
        double c[4] = {};
        for (const auto& ev : r.ev) c[(int) ev.kind] += 1.0;
        const double tot = (double) r.ev.size();
        CHECK (std::abs (tot - steps) < 2, "%g errori", tot);
        CHECK (std::abs (c[0] / tot - 0.1) < 0.01 && std::abs (c[1] / tot - 0.3) < 0.015
               && c[2] == 0.0 && std::abs (c[3] / tot - 0.6) < 0.015,
               "frazioni %.3f %.3f %.3f %.3f", c[0] / tot, c[1] / tot, c[2] / tot, c[3] / tot);
        std::printf ("  salto %.3f, loop %.3f, buco %.3f, bit %.3f (attesi 0,1 0,3 0 0,6)\n",
                     c[0] / tot, c[1] / tot, c[2] / tot, c[3] / tot);
    }
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("skip"));
        Params p = exact(); p.randomness = 1.0; p.stepQ = 0.0625;
        p.weights = { 0.0, 0.0, 0.0, 0.0, 1.0 };   // solo "nessun errore"
        auto r = run (e, p, std::vector<float> (300000, 0.1f), 600.0, 512);
        CHECK (r.ev.empty(), "peso di nessun errore: %zu errori", r.ev.size());
    }
}

static void testFades()
{
    std::printf ("dissolvenze contro i click (seno 220 Hz)\n");
    const auto in = sine (120000, 220.0, 0.5);
    const double natural = maxStep (in);
    const char* seqs[] = { "skip -", "loop -", "hole -", "skip loop hole -" };
    for (const char* s : seqs)
    {
        Params p; p.fadeMs = 2.0; p.stepQ = 0.25;
        p.kinds[0].fragmentMs = 37.0; p.kinds[1].fragmentMs = 23.0;
        Engine a; a.prepare (SR, 2); a.setSequence (seqOf (s));
        const double withFade = maxStep (run (a, p, in, 117.0, 480).out[0]);
        p.fadeMs = 0.0;
        Engine b; b.prepare (SR, 2); b.setSequence (seqOf (s));
        const double noFade = maxStep (run (b, p, in, 117.0, 480).out[0]);
        CHECK (withFade < 3.0 * natural, "'%s': salto massimo %.4f (seno %.4f)", s, withFade, natural);
        CHECK (noFade > withFade, "'%s': senza dissolvenza %.4f non peggiore", s, noFade);
        std::printf ("  '%s': salto massimo %.4f con 2 ms, %.4f senza (seno %.4f)\n", s, withFade, noFade, natural);
    }
}

static void testStart()
{
    std::printf ("Avvio\n");
    // Spento: uscita identica all'ingresso, nessun errore.
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("hole"));
        Params p = exact(); p.run = false;
        const auto in = sine (30000, 200.0, 0.5);
        auto r = run (e, p, in, 120.0, 512);
        CHECK (r.ev.empty() && r.out[0] == in, "spento: %zu errori", r.ev.size());
    }
    // Acceso a meta' blocco con quantizzazione 1/16: parte al sedicesimo successivo.
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("skip loop hole bit"));
        Params off = exact(); off.run = false; off.refStart = true; off.stepQ = 0.125;
        Params on = off; on.run = true;
        Host h; h.paramsAt = [&] (long s) { return s < 50000 ? off : on; };
        auto r = run (e, off, std::vector<float> (90000, 0.2f), 120.0, 1000, h);
        // Il blocco che parte a 50000 (q = 2,0833) porta l'accensione: prossimo 1/16 a q = 2,25 -> 54000.
        CHECK (! r.at.empty() && r.at[0] == 54000 && r.ev[0].kind == Kind::skip, "primo errore a %ld (%s)",
               r.at.empty() ? -1L : r.at[0], r.ev.empty() ? "-" : kindName (r.ev[0].kind));
        CHECK (r.at.size() > 3 && r.at[1] == 57000 && r.ev[1].kind == Kind::loop && r.ev[2].kind == Kind::hole,
               "griglia dall'accensione");
    }
    // Senza quantizzazione, riferimento avvio: origine all'inizio del blocco dell'accensione.
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("hole"));
        Params off = exact(); off.run = false; off.refStart = true; off.startQuant = StartQuant::none;
        off.kinds[2].steps = 0.25;
        Params on = off; on.run = true;
        Host h; h.paramsAt = [&] (long s) { return s < 50000 ? off : on; };
        auto r = run (e, off, std::vector<float> (80000, 0.2f), 120.0, 1000, h);
        CHECK (r.at.size() >= 3 && r.at[0] == 50000 && r.at[1] == 56000 && r.at[2] == 62000,
               "senza quantizzazione: %ld %ld", r.at.empty() ? -1L : r.at[0], r.at.size() > 1 ? r.at[1] : -1L);
    }
    // Spegnere e riaccendere (riferimento avvio) riparte dal primo passo.
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("skip loop hole bit"));
        Params on = exact(); on.refStart = true; on.stepQ = 0.25;
        Params off = on; off.run = false;
        Host h; h.paramsAt = [&] (long s) { return (s >= 30000 && s < 40000) ? off : on; };
        auto r = run (e, on, std::vector<float> (80000, 0.2f), 120.0, 1000, h);
        size_t i = 0;
        while (i < r.at.size() && r.at[i] < 40000) ++i;
        CHECK (i < r.at.size() && r.at[i] == 42000 && r.ev[i].kind == Kind::skip,
               "dopo la riaccensione: %ld %s", i < r.at.size() ? r.at[i] : -1L, i < r.ev.size() ? kindName (r.ev[i].kind) : "-");
    }
    // Riferimento brano: la sequenza resta agganciata alla posizione nel brano.
    {
        Engine e; e.prepare (SR, 2); e.setSequence (seqOf ("skip loop hole bit"));
        Params on = exact(); on.stepQ = 0.25;
        Params off = on; off.run = false;
        Host h; h.paramsAt = [&] (long s) { return (s >= 30000 && s < 40000) ? off : on; };
        auto r = run (e, on, std::vector<float> (80000, 0.2f), 120.0, 1000, h);
        bool ok = true;
        for (size_t i = 0; i < r.ev.size(); ++i)
            ok = ok && (int) r.ev[i].kind == (int) (r.at[i] / 6000 % 4);
        CHECK (ok, "tipi agganciati al brano");
    }
}

static void testStress()
{
    std::printf ("stress\n");
    unsigned s = 4242u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double (1u << 24); };
    long nonFinite = 0; double maxAbs = 0.0;
    const char* seqs[] = { "skip - - hole loop - bit -", "lo lo lo", "bi - bu", "-", "sa bu" };
    for (int trial = 0; trial < 120; ++trial)
    {
        Engine e; e.prepare (rnd() < 0.5 ? 44100.0 : 96000.0, 2);
        e.setSequence (seqOf (seqs[(int) (rnd() * 5)]));
        Params p;
        const double steps[] = { 0.25, 0.125, 0.0625 };
        p.stepQ = steps[(int) (rnd() * 3)];
        for (auto& k : p.kinds)
        {
            k.steps = 0.25 + rnd() * 8.0;
            k.fragmentMs = 5.0 + rnd() * 245.0;
            k.repeats = 1 + (int) (rnd() * 8);
            k.amount = rnd();
        }
        p.randomness = rnd();
        for (auto& w : p.weights) w = rnd();
        p.fadeMs = rnd() < 0.3 ? 0.0 : rnd() * 20.0;
        p.run = rnd() < 0.9;
        p.refStart = rnd() < 0.5;
        p.startQuant = (StartQuant) (int) (rnd() * 3);
        const double bpm = 40.0 + rnd() * 200.0;
        const auto in = sine (60000, 40.0 + rnd() * 3000.0, 1.0);
        Host h;
        h.playingAt = [&] (long x) { return (x / 20000) % 3 != 2; };
        auto r = run (e, p, in, bpm, 1 + (int) (rnd() * 2048), h);
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++nonFinite; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
    }
    CHECK (nonFinite == 0, "%ld campioni non finiti", nonFinite);
    CHECK (maxAbs <= 2.01, "ampiezza massima %.3f", maxAbs);
    std::printf ("  120 prove, ampiezza massima %.3f con ingresso 1.0\n", maxAbs);
}

int main()
{
    testParse();
    testGrid();
    testKinds();
    testRandom();
    testFades();
    testStart();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
