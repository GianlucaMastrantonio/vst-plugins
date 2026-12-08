// Test numerici del motore di Risonanze. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

using namespace riso;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.141592653589793;

static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
static double db (double x) { return 20.0 * std::log10 (std::max (1e-30, x)); }

static std::vector<float> noise (long n, unsigned seed, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) { seed = seed * 1664525u + 1013904223u; v[(size_t) i] = (float) (amp * ((seed >> 8) / 8388608.0 - 1.0)); }
    return v;
}

struct Run { std::vector<float> out[2]; std::vector<long> steps; };

static Run run (Engine& e, const Params& p, const std::vector<float>& in, int block, double bpm = 120.0,
                std::function<double (long)> bpmAt = nullptr, bool playing = true,
                std::function<void (long, Params&)> change = nullptr,
                std::function<void (long)> probe = nullptr)
{
    Run r;
    r.out[0] = in; r.out[1] = in;
    const long N = (long) in.size();
    double ppq = 0.0;
    Params pp = p;
    for (long s = 0; s < N; s += block)
    {
        const int n = (int) std::min<long> (block, N - s);
        if (change) change (s, pp);
        Transport t;
        t.playing = playing; t.hasPpq = playing; t.ppq = ppq;
        t.bpm = bpmAt ? bpmAt (s) : bpm;
        float* io[2] = { r.out[0].data() + s, r.out[1].data() + s };
        e.process (io, 2, n, pp, t);
        for (int k : e.lastStepStarts()) r.steps.push_back (s + k);
        if (probe) probe (s + n);
        ppq += n * t.bpm / (60.0 * SR);
    }
    return r;
}

// Modulo della DFT (finestra di Hann) di un tratto, alla frequenza hz.
static double respAt (const std::vector<float>& x, long a, long len, double hz)
{
    std::complex<double> s = 0.0;
    const std::complex<double> step = std::exp (std::complex<double> (0.0, -2.0 * PI * hz / SR));
    std::complex<double> ph = 1.0;
    for (long i = 0; i < len; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * PI * i / (len - 1));
        s += w * (double) x[(size_t) (a + i)] * ph;
        ph *= step;
        if ((i & 1023) == 0) ph /= std::abs (ph);
    }
    return std::abs (s) * 2.0 / (0.5 * len);
}

// Frequenza del massimo attorno a guess, entro +-width ottave (sezione aurea).
static double peakOf (const std::vector<float>& x, long a, long len, double guess, double width = 0.04)
{
    double lo = std::log2 (guess) - width, hi = std::log2 (guess) + width;
    const double gr = 0.6180339887498949;
    double c = hi - gr * (hi - lo), d = lo + gr * (hi - lo);
    for (int it = 0; it < 50; ++it)
    {
        if (respAt (x, a, len, std::exp2 (c)) > respAt (x, a, len, std::exp2 (d))) hi = d; else lo = c;
        c = hi - gr * (hi - lo); d = lo + gr * (hi - lo);
    }
    return std::exp2 (0.5 * (lo + hi));
}

static double rms (const std::vector<float>& x, long a, long len)
{
    double s = 0.0;
    for (long i = 0; i < len; ++i) s += (double) x[(size_t) (a + i)] * x[(size_t) (a + i)];
    return std::sqrt (s / std::max (1L, len));
}

static Params base (Kind k)
{
    Params p;
    p.kind = k; p.dryGain = 0.0; p.wetGain = 1.0; p.decaySec = 4.0; p.brightness = 0.5;
    p.startQuant = StartQuant::none;
    return p;
}

static void setLines (Engine& e, const char* times, const char* chords)
{
    TimeLine t; ChordLine c;
    if (times && parseTimes (times, t)) e.setTimes (t);
    if (chords && parseChords (chords, c)) e.setChords (c);
}

static std::vector<float> impulseAt (long n, long at, float a = 1.0f)
{
    std::vector<float> v ((size_t) n, 0.0f);
    v[(size_t) at] = a;
    return v;
}

// ---------------------------------------------------------------------------

static void testParsers()
{
    std::printf ("righe di testo\n");
    TimeLine t;
    CHECK (parseTimes ("4 2t 1/2 4s", t) && t.size == 4 && std::abs (t.steps[1].len16 - 4.0 / 3.0) < 1e-12
           && t.steps[3].rest && ! t.steps[0].rest, "times");
    CHECK (std::abs (timesSum16 (t) - (4 + 4.0 / 3.0 + 0.5 + 4)) < 1e-12, "somma times");
    auto dt = describeTimes ("3 2r ~ La3 4s");
    CHECK (dt.size() == 5 && dt[0].ok && ! dt[1].ok && ! dt[2].ok && ! dt[3].ok && dt[4].ok, "descrizione tempi");

    int m = 0; std::string why;
    CHECK (parseNoteName ("La3", m, why) && m == 69, "La3");
    CHECK (parseNoteName ("A3", m, why) && m == 69, "A3");
    CHECK (parseNoteName ("Do3", m, why) && m == 60, "Do3");
    CHECK (parseNoteName ("Mib3", m, why) && m == 63, "Mib3");
    CHECK (parseNoteName ("Bb2", m, why) && m == 58, "Bb2");
    CHECK (parseNoteName ("sol#4", m, why) && m == 80, "sol#4");
    CHECK (! parseNoteName ("A", m, why) && ! parseNoteName ("H3", m, why) && ! parseNoteName ("440", m, why), "notes non valide");

    ChordLine c;
    CHECK (parseChords ("La2 Do3+Mib3+Sol3 Mi3~ ~Sol2+Re3", c) && c.size == 4, "riga notes");
    CHECK (c.steps[0].size == 1 && c.steps[0].midi[0] == 57 && ! c.steps[0].glide, "La2");
    CHECK (c.steps[1].size == 3 && c.steps[1].midi[0] == 60 && c.steps[1].midi[1] == 63 && c.steps[1].midi[2] == 67, "accordo");
    CHECK (c.steps[2].glide && c.steps[3].glide && c.steps[3].size == 2, "scivolate");
    auto dc = describeChords ("Do3+ La 4 Do3+Mi3+Sol3+Si3+Re4 ~La3~ Re1~Mi1 Do3+Mi3+Sol3+Si3 4s Do-3");
    CHECK (dc.size() == 9, "conteggio %d", (int) dc.size());
    if (dc.size() == 9)
    {
        CHECK (! dc[0].ok && ! dc[1].ok && ! dc[2].ok && ! dc[3].ok && ! dc[4].ok && ! dc[5].ok, "errori note");
        CHECK (dc[6].ok && ! dc[7].ok && ! dc[8].ok, "accordo da 4 valido, 4s e Do-3 no");
        for (auto& d : dc) std::printf ("    %-22s %s %s\n", d.text.c_str(), d.ok ? "ok " : "ERR", d.what.c_str());
    }
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓", "formato sedicesimi");
}

// Corda: la fondamentale e le armoniche sono esatte.
static void testStringPitch()
{
    std::printf ("corda: fondamentale e armoniche\n");
    for (const char* name : { "La0", "La1", "Mi2", "La3", "Do#4", "La5", "Do7" })
    {
        for (double br : { 0.0, 0.5, 1.0 })
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "64", name);
            ChordLine c; parseChords (name, c);
            const double f0 = midiToHz (c.steps[0].midi[0]);
            Params p = base (Kind::string); p.decaySec = 8.0; p.brightness = br;
            auto r = run (e, p, impulseAt (48000, 10), 512);
            const long a = 2400, len = 40000;
            const double pk = peakOf (r.out[0], a, len, f0);
            double worst = std::abs (cents (pk, f0));
            int nh = 0;
            for (int h = 2; h <= 6; ++h)
            {
                if (h * f0 > 6000.0) break;   // sopra i 6 kHz conta la dispersione del Lagrange
                const double ph = peakOf (r.out[0], a, len, h * f0, 0.02);
                const double rel = respAt (r.out[0], a, len, ph) / respAt (r.out[0], a, len, pk);
                if (rel < 1e-4) break;   // armonica troppo debole per misurarla bene
                worst = std::max (worst, std::abs (cents (ph, h * f0)));
                ++nh;
            }
            std::printf ("  %-5s %8.2f Hz brill %.1f: fondamentale %+.3f cent, peggiore su %d armoniche %.3f cent\n",
                         name, f0, br, cents (pk, f0), nh, worst);
            CHECK (std::abs (cents (pk, f0)) < 2.0, "fondamentale %s", name);
            CHECK (worst < 3.0, "armoniche %s", name);
        }
    }
}

// Campana: la nota scritta e' la prima, gli altri modi stanno ai rapporti del modello.
static void testBellPitch()
{
    std::printf ("campana: modi ai rapporti del modello\n");
    for (const char* name : { "La1", "Do3", "La3", "Mi5", "Do6" })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "64", name);
        ChordLine c; parseChords (name, c);
        const double f0 = midiToHz (c.steps[0].midi[0]);
        Params p = base (Kind::bell); p.decaySec = 8.0; p.brightness = 1.0;
        auto r = run (e, p, impulseAt (48000, 10), 512);
        const long a = 2400, len = 40000;
        double worst = 0.0, prime = 0.0;
        int nm = 0;
        for (int k = 0; k < numBellModes; ++k)
        {
            const double fk = f0 * bellModes()[(size_t) k].ratio;
            if (fk > 0.4 * SR || fk < 25.0) continue;
            const double pk = peakOf (r.out[0], a, len, fk, 0.015);
            const double cc = cents (pk, fk);
            if (k == 1) prime = cc;
            worst = std::max (worst, std::abs (cc));
            ++nm;
        }
        std::printf ("  %-4s %8.2f Hz: prima %+.3f cent, peggiore su %d modi %.3f cent\n", name, f0, prime, nm, worst);
        CHECK (std::abs (prime) < 1.0, "prima %s", name);
        CHECK (worst < 2.0, "modi %s", name);
        // nessun picco armonico finto: a 2*f0 c'e' il modo nominale, a 3*f0 no (c'e' 3,011)
        const double h3 = respAt (r.out[0], a, len, 3.0 * f0), m3 = respAt (r.out[0], a, len, 3.011 * f0);
        if (3.011 * f0 < 0.4 * SR && 0.011 * f0 > 4.0 * SR / len)
            CHECK (h3 < 0.3 * m3, "%s: 3*f0 non deve essere un modo (%.3g contro %.3g)", name, h3, m3);
    }
}

// Decadimento: la fondamentale cala di 60 dB nel tempo impostato.
static void testDecay()
{
    std::printf ("decadimento (T60 della fondamentale)\n");
    for (Kind k : { Kind::string, Kind::bell })
        for (double T : { 0.05, 0.5, 2.0, 6.0 })
            for (const char* name : { "La1", "La3", "La5" })
            {
                Engine e; e.prepare (SR, 2);
                setLines (e, "64", name);
                ChordLine c; parseChords (name, c);
                const double f0 = midiToHz (c.steps[0].midi[0]);
                Params p = base (k); p.decaySec = T; p.brightness = 0.5;
                const long N = (long) (SR * (0.3 + 0.9 * T)) + 20000;
                auto r = run (e, p, impulseAt (N, 10), 256);
                long len = std::max (1200L, std::min (9600L, (long) (0.08 * T * SR)));
                if (len < (long) (8.0 * SR / f0)) len = (long) (8.0 * SR / f0);
                const long a1 = 600, a2 = a1 + (long) (0.6 * T * SR);
                if (a2 + len > N) continue;
                if (T * f0 < 10.0 || len > 0.5 * T * SR)
                {
                    std::printf ("  %-7s %-4s T60 impostato %5.2f s: meno di 10 periodi, non misurabile cosi'\n",
                                 k == Kind::string ? "corda" : "campana", name, T);
                    continue;
                }
                const double l1 = respAt (r.out[0], a1, len, f0), l2 = respAt (r.out[0], a2, len, f0);
                const double slope = (db (l1) - db (l2)) / ((a2 - a1) / SR);
                const double T60 = 60.0 / slope;
                std::printf ("  %-7s %-4s T60 impostato %5.2f s: misurato %6.3f s (%+.1f%%)\n",
                             k == Kind::string ? "corda" : "campana", name, T, T60, 100.0 * (T60 / T - 1.0));
                CHECK (std::abs (T60 / T - 1.0) < 0.1, "T60 %s %.2f", name, T);
            }
}


static void testBrightness()
{
    std::printf ("brillantezza e decadimento istantaneo\n");
    for (Kind k : { Kind::string, Kind::bell })
    {
        double rel[2];
        for (int i = 0; i < 2; ++i)
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "64", "La1");
            Params p = base (k); p.decaySec = 1.5; p.brightness = i == 0 ? 0.0 : 1.0;
            auto r = run (e, p, impulseAt (48000, 10), 512);
            const double hi = k == Kind::string ? 8.0 * 110.0 : 4.166 * 110.0;
            rel[i] = db (respAt (r.out[0], 2400, 24000, hi)) - db (respAt (r.out[0], 2400, 24000, 110.0));
        }
        std::printf ("  %s La1: parziale alta rispetto alla nota, cupo %.1f dB, brillante %.1f dB\n",
                     k == Kind::string ? "corda   (8a armonica)" : "campana (modo 4,166) ", rel[0], rel[1]);
        CHECK (rel[1] - rel[0] > 6.0, "la brillantezza schiarisce");
    }
    for (Kind k : { Kind::string, Kind::bell })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "64", "La2");
        Params p = base (k); p.decaySec = 0.02;
        auto r = run (e, p, impulseAt (24000, 10), 512);
        double pk = 0.0; for (long i = 0; i < 2400; ++i) pk = std::max (pk, (double) std::abs (r.out[0][(size_t) i]));
        const double late = rms (r.out[0], 2400 + 10, 4800);
        std::printf ("  %s decadimento 0,02 s: dopo 50 ms %.1f dB sotto il picco\n", k == Kind::string ? "corda  " : "campana", db (pk) - db (late));
        CHECK (db (pk) - db (late) > 60.0, "decadimento istantaneo");
    }
}

static void testChord()
{
    std::printf ("accordi\n");
    for (Kind k : { Kind::string, Kind::bell })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "64", "Do3+Mib3+Sol3+Sib3");
        Params p = base (k); p.decaySec = 8.0;
        auto r = run (e, p, impulseAt (48000, 10), 512);
        CHECK (e.usedSlots() == 4, "quattro voci, %d", e.usedSlots());
        const long a = 2400, len = 40000;
        double lev[4];
        for (int i = 0; i < 4; ++i)
        {
            const double f = midiToHz (60 + (i == 0 ? 0 : i == 1 ? 3 : i == 2 ? 7 : 10));
            const double pk = peakOf (r.out[0], a, len, f, 0.015);
            lev[i] = respAt (r.out[0], a, len, pk);
            std::printf ("  %s nota %d: %.2f Hz atteso %.2f (%+.3f cent), livello %.1f dB\n",
                         k == Kind::string ? "corda  " : "campana", i, pk, f, cents (pk, f), db (lev[i]));
            CHECK (std::abs (cents (pk, f)) < 2.0, "nota %d dell'accordo", i);
        }
        const double mx = *std::max_element (lev, lev + 4), mn = *std::min_element (lev, lev + 4);
        CHECK (db (mx) - db (mn) < 6.0, "note dell'accordo equilibrate (%.1f dB)", db (mx) - db (mn));
    }
}

static void testGlide()
{
    std::printf ("scivolata (~)\n");
    for (Kind k : { Kind::string, Kind::bell })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "8 8", "A2 ~A3");
        Params p = base (k); p.decaySec = 10.0; p.glide = 0.5;
        // passi da 8/16 a 120 bpm = 1 s; scivolata da 1,0 a 1,5 s
        std::vector<double> hz;
        auto r = run (e, p, impulseAt (2 * 48000 - 4800, 10), 48, 120.0, nullptr, true, nullptr,
                      [&] (long s) { hz.push_back (e.currentNoteHz (0)); (void) s; });
        const double atMid = hz[(size_t) (60000 / 48 - 1)], atEnd = hz[(size_t) (73000 / 48)];
        std::printf ("  %s La2 ~La3: a meta' scivolata %.2f Hz (atteso %.2f), alla fine %.3f Hz\n",
                     k == Kind::string ? "corda  " : "campana", atMid, std::sqrt (220.0 * 440.0), atEnd);
        CHECK (std::abs (cents (atMid, std::sqrt (220.0 * 440.0))) < 5.0, "meta' scivolata");
        CHECK (std::abs (cents (atEnd, 440.0)) < 0.01, "arrivo della scivolata");
        CHECK (e.usedSlots() == 1, "la scivolata usa la stessa voce (%d)", e.usedSlots());
        const double pk = peakOf (r.out[0], 74400, 16000, 440.0, 0.03);
        std::printf ("    suono dopo la scivolata %.3f Hz (%+.3f cent)\n", pk, cents (pk, 440.0));
        CHECK (std::abs (cents (pk, 440.0)) < 3.0, "il suono arriva a 440 Hz");
        CHECK (rms (r.out[0], 74400, 16000) > 0.05 * rms (r.out[0], 4800, 16000), "la risonanza continua dopo la scivolata");
    }
}

static void testRingDamp()
{
    std::printf ("al cambio di nota: lascia suonare e smorza\n");
    for (Kind k : { Kind::string, Kind::bell })
        for (OnChange oc : { OnChange::ring, OnChange::damp })
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "8 8", "La2 Mi3");
            Params p = base (k); p.decaySec = 4.0; p.onChange = oc;
            auto r = run (e, p, impulseAt (72000, 10), 128);
            const double before = rms (r.out[0], 43000, 4800);           // poco prima del cambio (1 s)
            const double after = rms (r.out[0], 48000 + 1440, 4800);     // da 30 ms dopo il cambio
            std::printf ("  %s %s: prima %.1f dB, dopo 30 ms %.1f dB\n", k == Kind::string ? "corda  " : "campana",
                         oc == OnChange::ring ? "lascia suonare" : "smorza        ", db (before), db (after));
            if (oc == OnChange::damp) CHECK (db (after) - db (before) < -60.0, "smorza deve spegnere in pochi ms");
            else CHECK (db (after) - db (before) > -3.0, "lascia suonare deve continuare");
        }
}

static void testRest()
{
    std::printf ("step silent (s)\n");
    Engine e; e.prepare (SR, 2);
    setLines (e, "8 8s", "La2 Mi3");
    Params p = base (Kind::string); p.decaySec = 0.3;
    std::vector<double> hz;
    auto r = run (e, p, noise (4 * 48000, 7, 0.3), 64, 120.0, nullptr, true, nullptr,
                  [&] (long) { hz.push_back (e.currentNoteHz (0)); });
    const double during = rms (r.out[0], 24000, 24000), lateRest = rms (r.out[0], 48000 + 38400, 9600);
    std::printf ("  rumore continuo: passo suonato %.1f dB, fine del passo muto %.1f dB\n", db (during), db (lateRest));
    CHECK (db (lateRest) - db (during) < -60.0, "nel step silent la resonance non viene eccitata");
    const double c2 = hz[(size_t) (2 * 48000 + 4800) / 64];   // secondo giro, primo passo
    std::printf ("  secondo giro: nota %.2f Hz (attesa Mi3 %.2f: il passo muto non consuma note)\n", c2, midiToHz (64));
    CHECK (std::abs (cents (c2, midiToHz (64))) < 0.01, "il step silent non consuma la riga delle notes");
}

// Inizio dei passi: esatto al campione con rampa di tempo e blocchi diversi.
static void testStepTimes()
{
    std::printf ("inizio dei steps con rampa di tempo\n");
    const char* times = "3 1t 2 4s 1/2 5";
    TimeLine tl; parseTimes (times, tl);
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, times, "La2 Do3+Mi3 ~Sol2");
        Params p = base (Kind::string);
        auto bpmAt = [] (long s) { return 90.0 + 60.0 * s / (8.0 * SR); };
        const long N = (long) (8 * SR);
        auto r = run (e, p, std::vector<float> ((size_t) N, 0.0f), block, 120.0, bpmAt);
        // atteso: stesso ppq per campione che vede l'host
        std::vector<long> want;
        double ppq = 0.0, bound = 0.0;
        int idx = 0;
        for (long s = 0; s < N; s += block)
        {
            const int n = (int) std::min<long> (block, N - s);
            const double bpm = bpmAt (s), dq = bpm / (60.0 * SR);
            for (int i = 0; i < n; ++i)
            {
                const double q = ppq + i * dq;
                while (q + 1e-9 >= bound)
                {
                    want.push_back (s + i);
                    bound += tl.steps[(size_t) idx].len16 / 4.0;
                    idx = (idx + 1) % tl.size;
                }
            }
            ppq += n * dq;
        }
        bool same = want.size() == r.steps.size();
        long maxErr = 0;
        for (size_t i = 0; same && i < want.size(); ++i) maxErr = std::max (maxErr, std::abs (want[i] - r.steps[i]));
        std::printf ("  blocchi da %3d: %zu passi, attesi %zu, errore massimo %ld campioni\n", block, r.steps.size(), want.size(), maxErr);
        CHECK (same && maxErr == 0, "inizio dei steps esatto");
    }
}

static void testStability()
{
    std::printf ("stabilita': ingresso forte, decadimento lungo\n");
    for (Kind k : { Kind::string, Kind::bell })
        for (double br : { 0.0, 1.0 })
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "1 1t 2 1/2", "La0 Do3+Mib3+Sol3+Sib3 ~Do7 La-1~ ~Sol5+Re6");
            Params p = base (k); p.decaySec = 20.0; p.brightness = br; p.inputGain = 4.0; p.glide = 1.0;
            const long N = (long) (20 * SR);
            auto in = noise (N, 11, 1.0);
            for (long i = N - 4 * 48000; i < N; ++i) in[(size_t) i] = 0.0f;
            auto r = run (e, p, in, 512, 180.0);
            bool finite = true; double peak = 0.0;
            for (float v : r.out[0]) { finite = finite && std::isfinite (v); peak = std::max (peak, (double) std::abs (v)); }
            for (float v : r.out[1]) { finite = finite && std::isfinite (v); }
            std::printf ("  %s brill %.0f: finito %s, picco %.3f, ultimo secondo %.1f dB\n", k == Kind::string ? "corda  " : "campana",
                         br, finite ? "si" : "NO", peak, db (rms (r.out[0], N - 48000, 48000)));
            CHECK (finite && peak <= 1.0001, "uscita finita e limitata");
        }
}

static void testRun()
{
    std::printf ("Avvio\n");
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "La2 Mi3");
        Params p = base (Kind::bell); p.run = false; p.dryGain = 1.0;
        auto in = noise (48000, 3, 0.5);
        auto r = run (e, p, in, 256);
        double maxd = 0.0;
        for (size_t i = 0; i < in.size(); ++i) maxd = std::max (maxd, (double) std::abs (r.out[0][i] - in[i]));
        std::printf ("  Avvio spento: differenza massima uscita/ingresso %.3g\n", maxd);
        CHECK (maxd == 0.0, "con Avvio spento passa solo l'originale");
    }
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "La2 Mi3");
        Params p = base (Kind::string); p.decaySec = 1.0;
        auto in = noise (3 * 48000, 3, 0.3);
        for (long i = 48000; i < 3 * 48000; ++i) in[(size_t) i] = 0.0f;
        // si spegne Avvio a 1 s, quando smette anche l'ingresso: la coda deve finire da sola
        auto r = run (e, p, in, 256, 120.0, nullptr, true, [] (long s, Params& pp) { pp.run = s < 48000; });
        const double a = rms (r.out[0], 48000, 4800), b = rms (r.out[0], 48000 + 24000, 4800);
        std::printf ("  Avvio spento a 1 s: subito dopo %.1f dB, mezzo secondo dopo %.1f dB (atteso circa -30 dB in piu')\n", db (a), db (b));
        CHECK (a > 1e-3 && db (b) - db (a) < -20.0 && db (b) - db (a) > -45.0, "la risonanza finisce in modo naturale");
    }
    for (StartQuant sq : { StartQuant::none, StartQuant::sixteenth, StartQuant::bar })
        for (bool ref : { false, true })
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "3 5", "La2 Mi3");
            Params p = base (Kind::string); p.startQuant = sq; p.refStart = ref;
            const long onAt = 26400;   // 0,55 s = 1,1 quarti a 120 bpm
            long firstExcite = -1;
            auto r = run (e, p, std::vector<float> (4 * 48000, 0.0f), 1, 120.0, nullptr, true,
                          [&] (long s, Params& pp) { pp.run = s >= onAt; },
                          [&] (long s) { if (firstExcite < 0 && e.excitedSlots() > 0) firstExcite = s - 1; });
            const long first = r.steps.empty() ? -1 : r.steps[0];
            // l'avvio cade al momento quantizzato; con riferimento brano si entra nel passo che il
            // brano sta suonando (qui il secondo, da 0,75 a 2 quarti) e il primo inizio di passo
            // vero e' a 2 quarti; con riferimento avvio il primo passo comincia all'avvio
            const double startQ = sq == StartQuant::none ? 1.1 : sq == StartQuant::sixteenth ? 1.25 : 4.0;
            const long want = (long) std::ceil (startQ * 24000.0 - 1e-6);
            const long wantStep = ref ? want : (startQ < 2.0 ? 48000 : 96000);
            std::printf ("  quantizza %-8s riferimento %-6s: suona dal campione %ld (atteso %ld), primo inizio di passo %ld (atteso %ld)\n",
                         sq == StartQuant::none ? "nessuna" : sq == StartQuant::sixteenth ? "1/16" : "battuta",
                         ref ? "avvio" : "brano", firstExcite, want, first, wantStep);
            CHECK (std::abs (firstExcite - want) <= 1, "avvio quantizzato");
            CHECK (std::abs (first - wantStep) <= 1, "primo inizio di step");
            if (ref && r.steps.size() >= 2)
                CHECK (std::abs (r.steps[1] - (want + 3 * 6000)) <= 1, "con riferimento avvio il cycle parte dall'avvio");
        }
}

static void testStress()
{
    std::printf ("stress: righe, parametri e blocchi a caso\n");
    std::mt19937 rng (1234);
    auto uni = [&] (double a, double b) { return std::uniform_real_distribution<double> (a, b) (rng); };
    const char* tl[] = { "1", "1/8 1/8 1/4", "4 4s 2t 2t 2t", "64", "3 5 1/2s 7", "1t 1t 1t 4s" };
    const char* cl[] = { "La0", "Do3+Mi3+Sol3+Si3", "~La2 La6~ ~Do-1", "Sol5+Re6 Fa1 ~Si3+Mi4+Sol4", "C8 A-1 ~G2" };
    bool ok = true;
    double peak = 0.0;
    for (int it = 0; it < 60; ++it)
    {
        Engine e; e.prepare (it % 3 == 0 ? 44100.0 : it % 3 == 1 ? 48000.0 : 96000.0, 2);
        setLines (e, tl[it % 6], cl[it % 5]);
        Params p;
        p.kind = (it & 1) ? Kind::bell : Kind::string;
        p.decaySec = std::exp (uni (std::log (0.02), std::log (20.0)));
        p.brightness = uni (0, 1); p.inputGain = uni (0, 4); p.glide = uni (0, 1);
        p.onChange = (it & 2) ? OnChange::damp : OnChange::ring;
        p.dryGain = uni (0, 1); p.wetGain = uni (0, 2);
        p.startQuant = (StartQuant) (it % 3); p.refStart = (it & 4) != 0;
        const long N = 48000 * 2;
        auto in = noise (N, (unsigned) it, uni (0, 1.5));
        Run r;
        const int block = 1 + (int) uni (0, 700);
        r = run (e, p, in, block, uni (40, 240), nullptr, (it % 7) != 0, [&] (long s, Params& pp)
        {
            if ((s / block) % 17 == 0) { pp.kind = pp.kind == Kind::string ? Kind::bell : Kind::string; pp.run = ! pp.run || (it & 8); }
            pp.decaySec = std::exp (uni (std::log (0.02), std::log (20.0)));
            pp.brightness = uni (0, 1);
            if ((s / block) % 23 == 5) { setLines (e, tl[(it + s) % 6], cl[(it + s) % 5]); }
        });
        for (int c = 0; c < 2; ++c)
            for (float v : r.out[c]) { ok = ok && std::isfinite (v); peak = std::max (peak, (double) std::abs (v)); }
    }
    std::printf ("  60 prove: tutto finito %s, picco %.3f\n", ok ? "si" : "NO", peak);
    CHECK (ok, "uscita finita");
    CHECK (peak < 1.5 + 1.5 * 1.0 + 1e-3, "uscita limitata");
}

static void testLevels()
{
    std::printf ("livello della resonance con rumore in ingresso\n");
    for (Kind k : { Kind::string, Kind::bell })
        for (const char* n : { "La1", "La3", "La5" })
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "64", n);
            Params p = base (k); p.decaySec = 1.5;
            auto in = noise (96000, 5, 0.3);
            auto r = run (e, p, in, 512);
            const double g = db (rms (r.out[0], 48000, 48000)) - db (rms (in, 48000, 48000));
            std::printf ("  %s %s: risonanza %+.1f dB rispetto all'ingresso\n", k == Kind::string ? "corda  " : "campana", n, g);
            CHECK (g > -20.0 && g < 3.0, "livello ragionevole");
        }
}

int main()
{
    testParsers();
    testStringPitch();
    testBellPitch();
    testDecay();
    testBrightness();
    testChord();
    testGlide();
    testRingDamp();
    testRest();
    testStepTimes();
    testStability();
    testRun();
    testLevels();
    testStress();
    std::printf (failures == 0 ? "TUTTI I TEST PASSATI\n" : "%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
