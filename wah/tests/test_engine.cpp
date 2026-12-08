// Test numerici del motore del Wah. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace wah;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.141592653589793;

static double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }

static std::vector<float> sine (long n, double hz, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * PI * hz * i / SR));
    return v;
}

static std::vector<float> noise (long n, unsigned seed, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) { seed = seed * 1664525u + 1013904223u; v[(size_t) i] = (float) (amp * ((seed >> 8) / 8388608.0 - 1.0)); }
    return v;
}

// Corda pizzicata sintetica: armoniche esatte che si spengono (le acute prima).
static void pluck (std::vector<float>& v, long at, long len, double f0, double amp)
{
    for (long i = 0; i < len && at + i < (long) v.size(); ++i)
    {
        const double t = i / SR;
        double s = 0.0;
        for (int h = 1; h <= 12; ++h)
            if (h * f0 < 0.45 * SR) s += std::exp (-t * (2.0 + 1.5 * h)) / h * std::sin (2.0 * PI * h * f0 * t);
        v[(size_t) (at + i)] += (float) (amp * s);
    }
}

struct Run { std::vector<float> out[2]; std::vector<long> steps, onsets; std::vector<double> freq, q; };

static Run run (Engine& e, const Params& p, const std::vector<float>& in, int block, double bpm = 120.0,
                std::function<double (long)> bpmAt = nullptr, bool playing = true,
                std::function<void (long, Params&)> change = nullptr)
{
    Run r;
    r.out[0] = in; r.out[1] = in;
    r.freq.assign (in.size(), 0.0);
    r.q.assign (in.size(), 0.0);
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
        for (int k : e.lastOnsets()) r.onsets.push_back (s + k);
        for (int i = 0; i < n; ++i) { r.freq[(size_t) (s + i)] = e.lastFreq(); r.q[(size_t) (s + i)] = e.lastQ(); }
        ppq += n * t.bpm / (60.0 * SR);
    }
    return r;
}

// Modulo della risposta in frequenza da un tratto di risposta all'impulso.
static double respAt (const std::vector<float>& x, long a, long len, double hz)
{
    std::complex<double> s = 0.0;
    for (long i = 0; i < len; ++i)
        s += (double) x[(size_t) (a + i)] * std::exp (std::complex<double> (0.0, -2.0 * PI * hz * i / SR));
    return std::abs (s);
}

// Frequenza del massimo della risposta, cercata attorno a 'guess' (sezione aurea in log).
static double peakOf (const std::vector<float>& x, long a, long len, double guess)
{
    double lo = std::log2 (guess) - 0.25, hi = std::log2 (guess) + 0.25;
    const double gr = 0.6180339887498949;
    double c = hi - gr * (hi - lo), d = lo + gr * (hi - lo);
    for (int it = 0; it < 60; ++it)
    {
        if (respAt (x, a, len, std::exp2 (c)) > respAt (x, a, len, std::exp2 (d))) hi = d; else lo = c;
        c = hi - gr * (hi - lo); d = lo + gr * (hi - lo);
    }
    return std::exp2 (0.5 * (lo + hi));
}

static Params base()
{
    Params p;
    p.mix = 1.0; p.outGain = 1.0; p.usePattern = false; p.curveOn = false;
    p.mode = PosMode::levels;
    return p;
}

static void setLines (Engine& e, const char* times, const char* levels, const char* notes, const char* accents)
{
    TimeLine t; PosLine l, n; AccentLine a;
    if (times && parseTimes (times, t)) e.setTimes (t);
    if (levels && parseLevels (levels, l)) e.setLevels (l);
    if (notes && parseNotes (notes, n)) e.setNotes (n);
    if (accents && parseAccents (accents, a)) e.setAccents (a);
}

static void testParsers()
{
    std::printf ("righe di testo\n");
    TimeLine t;
    CHECK (parseTimes ("4 2t 1/2 4s", t) && t.size == 4 && std::abs (t.steps[1].len16 - 4.0 / 3.0) < 1e-12 && t.steps[3].rest, "times");
    auto dt = describeTimes ("3 2r ~ >");
    CHECK (dt.size() == 4 && dt[0].ok && ! dt[1].ok && ! dt[2].ok && ! dt[3].ok, "descrizione tempi");

    PosLine l;
    CHECK (parseLevels ("0 100~ ~40 150", l) && l.size == 4 && l.steps[1].glide && l.steps[2].glide && l.steps[3].value == 1.0, "positions");
    auto dl = describeLevels ("50 4s La3 ~~5");
    CHECK (dl.size() == 4 && dl[0].ok && ! dl[1].ok && ! dl[2].ok && ! dl[3].ok, "descrizione posizioni");

    int m = 0; std::string why;
    CHECK (parseNoteName ("La3", m, why) && m == 69, "La3 = 69");
    CHECK (parseNoteName ("A3", m, why) && m == 69, "A3 = 69");
    CHECK (parseNoteName ("Do3", m, why) && m == 60, "Do3 = 60");
    CHECK (parseNoteName ("Sib2", m, why) && m == 58, "Sib2 = 58");
    CHECK (parseNoteName ("Bb2", m, why) && m == 58, "Bb2 = 58");
    CHECK (parseNoteName ("F#3", m, why) && m == 66, "F#3 = 66");
    CHECK (parseNoteName ("sol#4", m, why) && m == 80, "sol#4 = 80");
    CHECK (parseNoteName ("Eb4", m, why) && m == 75, "Eb4 = 75");
    CHECK (parseNoteName ("Re-1", m, why) && m == 14, "Re-1 = 14");
    CHECK (! parseNoteName ("A", m, why) && ! parseNoteName ("H3", m, why) && ! parseNoteName ("440", m, why), "notes non valide");
    PosLine n;
    CHECK (parseNotes ("La3 Mi4~ Do5", n) && n.size == 3 && std::abs (n.steps[0].value - 440.0) < 1e-9 && n.steps[1].glide
           && std::abs (n.steps[2].value - 1046.5022612) < 1e-4, "riga delle notess");
    CHECK (noteName (69) == "A3" && noteName (61) == "C#3" && noteName (36) == "C1", "nomi delle note");

    AccentLine a;
    CHECK (parseAccents ("> . - >.-", a) && a.size == 6 && a.steps[0] == Accent::strong && a.steps[1] == Accent::weak && a.steps[5] == Accent::normal, "accents");
    auto da = describeAccents ("> x 4");
    CHECK (da.size() == 3 && da[0].ok && ! da[1].ok && ! da[2].ok, "descrizione accenti");

    Curve c;
    CHECK (parseCurve ("0.2:0 0.5:1 0.9:0.5", c) && c.size == 3 && c.x[0] == 0.0 && c.x[2] == 1.0, "curve");
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓", "formato sedicesimi");
}

// Risposta all'impulso con il pedale fermo su una posizione.
static void testLevelsPeak()
{
    std::printf ("picco del filter per le positions 0..100 (pedale fermo)\n");
    for (double lv : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        Engine e; e.prepare (SR, 2);
        Params p = base(); p.pedal = lv; p.resonance = 0.45;
        std::vector<float> in (48000, 0.0f);
        in[24000] = 1.0f;
        auto r = run (e, p, in, 512);
        const double expected = levelToHz (lv, p.closedHz, p.openHz);
        const double pk = peakOf (r.out[0], 24000, 20000, expected);
        const double gain = respAt (r.out[0], 24000, 20000, pk);
        std::printf ("  posizione %3.0f: atteso %7.2f Hz, picco %7.2f Hz (%+.3f cent), guadagno al picco %.4f\n",
                     lv * 100.0, expected, pk, cents (pk, expected), gain);
        CHECK (std::abs (cents (pk, expected)) < 1.0, "picco a %.0f", lv * 100.0);
        CHECK (std::abs (gain - 1.0) < 1e-3, "guadagno al picco %.4f", gain);
    }
}

static void testNotes()
{
    std::printf ("modo note: il picco si accorda sulle note\n");
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", nullptr, "La3 Mi4 Do5", "-");
        Params p = base(); p.usePattern = true; p.mode = PosMode::notes;
        auto r = run (e, p, std::vector<float> (3 * 24000, 0.0f), 64);
        const double want[3] = { 440.0, 659.2551138, 1046.5022612 };
        for (int k = 0; k < 3; ++k)
        {
            const double f = r.freq[(size_t) (k * 24000 + 20000)];
            std::printf ("  passo %d: %.4f Hz, atteso %.4f (%+.4f cent)\n", k, f, want[k], cents (f, want[k]));
            CHECK (std::abs (cents (f, want[k])) < 0.5, "nota %d", k);
        }
    }
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "16", nullptr, "Do5", "-");
        Params p = base(); p.usePattern = true; p.mode = PosMode::notes;
        std::vector<float> in (48000, 0.0f);
        in[24000] = 1.0f;
        auto r = run (e, p, in, 512);
        const double pk = peakOf (r.out[0], 24000, 20000, 1046.5);
        std::printf ("  Do5 nella risposta all'impulso: picco %.3f Hz (%+.3f cent)\n", pk, cents (pk, 1046.5022612));
        CHECK (std::abs (cents (pk, 1046.5022612)) < 1.0, "picco di Do5");
    }
}

static void testGlides()
{
    std::printf ("scivolate: arrivano a destinazione nel tempo giusto\n");
    for (double gl : { 1.0, 0.5 })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4 4", "0 100~", nullptr, "-");
        Params p = base(); p.usePattern = true; p.glide = gl;
        auto r = run (e, p, std::vector<float> (96000, 0.0f), 1);
        const double lo = std::log2 (levelToHz (0.0, p.closedHz, p.openHz)), hi = std::log2 (levelToHz (1.0, p.closedHz, p.openHz));
        double maxErr = 0.0;
        for (double frac : { 0.1, 0.25, 0.5, 0.75, 0.9, 1.0 })
        {
            const long at = 24000 + (long) std::lround (frac * 24000.0) - 1;
            const double want = lo + (hi - lo) * std::min (1.0, frac / gl);
            const double got = std::log2 (r.freq[(size_t) at]);
            maxErr = std::max (maxErr, std::abs (got - want));
        }
        // punto di arrivo: entro 10 ms dalla fine della scivolata il pedale e' a destinazione
        // con scivolata piena l'arrivo coincide con la fine del passo: si misura sull'ultimo campione,
        // dove resta solo il ritardo della levigatura di 1,5 ms
        const long arrive = gl < 1.0 ? 24000 + (long) std::lround (gl * 24000.0) + 480 : 47999;
        const double arrTol = gl < 1.0 ? 1e-3 : 0.012;
        const double arrErr = std::abs (std::log2 (r.freq[(size_t) arrive]) - hi);
        std::printf ("  scivolata %.0f%% del passo: scarto massimo lungo la scivolata %.4f ottave, all'arrivo %.6f ottave\n",
                     gl * 100.0, maxErr, arrErr);
        CHECK (maxErr < 0.03, "scivolata %.0f: %.4f", gl * 100.0, maxErr);
        CHECK (arrErr < arrTol, "arrivo %.0f: %.6f", gl * 100.0, arrErr);
        // nel primo passo (senza ~) salta: subito a 0
        CHECK (std::abs (std::log2 (r.freq[2000]) - lo) < 1e-3, "il primo step salta");
    }
}

static void testJumpsNoClick()
{
    std::printf ("salti senza click\n");
    Engine e; e.prepare (SR, 2);
    setLines (e, "1 1", "0 100", nullptr, "-");
    Params p = base(); p.usePattern = true; p.resonance = 0.7;
    const auto in = sine (96000, 330.0, 0.5);
    auto r = run (e, p, in, 256);
    double mx = 0.0;
    for (long i = 4800; i < 96000; ++i) mx = std::max (mx, (double) std::abs (r.out[0][(size_t) i] - r.out[0][(size_t) i - 1]));
    const double steady = 2.0 * PI * 330.0 / SR * 0.5;   // pendenza massima di un seno di ampiezza 0,5 (picco 1)
    std::printf ("  salto massimo fra campioni %.4f, pendenza massima del seno all'ingresso %.4f\n", mx, steady);
    CHECK (mx < 2.0 * steady, "salto %.4f", mx);
}

static void testAccents()
{
    std::printf ("accents: risonanza e volume sul step\n");
    Engine e; e.prepare (SR, 2);
    setLines (e, "8", "50", nullptr, "> . -");
    Params p = base(); p.usePattern = true; p.resonance = 0.45; p.accent = 0.6;
    const long stepLen = 48000;   // 8/16 a 120 BPM
    std::vector<float> in (3 * stepLen, 0.0f);
    for (int k = 0; k < 3; ++k) in[(size_t) (k * stepLen + 10000)] = 1.0f;
    auto r = run (e, p, in, 128);
    const double q0 = resonanceToQ (0.45);
    const double fc = levelToHz (0.5, p.closedHz, p.openHz);
    const Accent kinds[3] = { Accent::strong, Accent::weak, Accent::normal };
    const char* names[3] = { "strong", "weak", "normal" };
    for (int k = 0; k < 3; ++k)
    {
        const double qWant = q0 * accentQFactor (kinds[k], 0.6);
        const double qGot = r.q[(size_t) (k * stepLen + 9000)];
        const double gPeak = respAt (r.out[0], k * stepLen + 10000, 30000, fc);
        const double gOct = respAt (r.out[0], k * stepLen + 10000, 30000, 2.0 * fc);
        const double gOctWant = accentGain (kinds[k], 0.6) * bandpassGain (2.0 * fc, fc, qWant, SR);
        std::printf ("  %-7s: Q %.3f (atteso %.3f), guadagno al picco %+.2f dB (atteso %+.2f), un'ottava sopra %.4f (atteso %.4f)\n",
                     names[k], qGot, qWant, 20 * std::log10 (gPeak), 20 * std::log10 (accentGain (kinds[k], 0.6)), gOct, gOctWant);
        CHECK (std::abs (qGot / qWant - 1.0) < 1e-3, "Q %s", names[k]);
        CHECK (std::abs (gPeak / accentGain (kinds[k], 0.6) - 1.0) < 2e-3, "guadagno %s", names[k]);
        CHECK (std::abs (gOct / gOctWant - 1.0) < 5e-3, "forma %s", names[k]);
    }
}

static void testFollow()
{
    std::printf ("segue la notes\n");
    {
        Engine e; e.prepare (SR, 2);
        CHECK (e.latencyFor (PosMode::follow) == 480 && e.latencyFor (PosMode::levels) == 0, "latenze");
        Params p = base(); p.mode = PosMode::follow; p.ratio = 2.0;
        auto r = run (e, p, sine (48000, 220.0, 0.3), 256);
        std::printf ("  seno 220 Hz, rapporto 2: nota %.3f Hz, picco %.3f Hz\n", e.lastPitch(), e.lastFreq());
        CHECK (std::abs (cents (e.lastPitch(), 220.0)) < 3.0, "nota del seno");
        CHECK (std::abs (cents (e.lastFreq(), 440.0)) < 3.0, "picco = 2 x notes");
        CHECK (e.currentLatency() == 480, "latenza attiva");
    }
    {
        Engine e; e.prepare (SR, 2);
        Params p = base(); p.mode = PosMode::follow; p.ratio = 3.0;
        std::vector<float> in (96000, 0.0f);
        pluck (in, 0, 48000, 110.0, 0.4);
        pluck (in, 48000, 48000, 164.8137785, 0.4);
        std::vector<double> pitch (in.size());
        Run r; r.out[0] = in; r.out[1] = in;
        double ppq = 0.0;
        for (long s = 0; s < 96000; s += 128)
        {
            Transport t; t.playing = true; t.hasPpq = true; t.ppq = ppq; t.bpm = 120.0;
            float* io[2] = { r.out[0].data() + s, r.out[1].data() + s };
            e.process (io, 2, 128, p, t);
            for (int i = 0; i < 128; ++i) pitch[(size_t) (s + i)] = e.lastFreq();
            ppq += 128 * 2.0 / SR;
        }
        const double f1 = pitch[40000], f2 = pitch[48000 + 3840];
        std::printf ("  chitarra sintetica La1 poi Mi2, rapporto 3: %.2f Hz (atteso 330), 80 ms dopo il cambio %.2f Hz (atteso 494,4)\n", f1, f2);
        CHECK (std::abs (cents (f1, 330.0)) < 5.0, "prima notes");
        CHECK (std::abs (cents (f2, 3.0 * 164.8137785)) < 5.0, "seconda notes");
    }
    {
        // mix 0: l'uscita e' l'ingresso ritardato della latenza dichiarata
        Engine e; e.prepare (SR, 2);
        Params p = base(); p.mode = PosMode::follow; p.mix = 0.0;
        const auto in = sine (48000, 1234.0, 0.4);
        auto r = run (e, p, in, 512);
        double err = 0.0;
        for (long i = 24000; i < 48000; ++i) err = std::max (err, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) (i - 480)]));
        std::printf ("  mix 0 in segue la nota: scarto dall'ingresso ritardato di 480 campioni %.2e\n", err);
        CHECK (err < 1e-6, "ritardo");
    }
}

static void testCurve()
{
    std::printf ("curve per notes\n");
    Engine e; e.prepare (SR, 2);
    Curve c; parseCurve ("0:0 1:1", c); e.setCurve (c);
    Params p = base(); p.pedal = 0.5; p.curveOn = true; p.curveMs = 200.0; p.curveDepthOct = 2.0;
    std::vector<float> in (3 * 24000, 0.0f);
    for (int k = 0; k < 3; ++k)
        for (long i = 0; i < 20000; ++i) in[(size_t) (k * 24000 + 2000 + i)] = (float) (0.5 * std::exp (-i / 4000.0) * std::sin (2.0 * PI * 196.0 * i / SR));
    auto r = run (e, p, in, 64);
    CHECK (r.onsets.size() == 3, "attacchi %zu", r.onsets.size());
    const double baseLog = std::log2 (levelToHz (0.5, p.closedHz, p.openHz));
    double maxErr = 0.0;
    for (size_t k = 0; k < r.onsets.size(); ++k)
    {
        const long o = r.onsets[k];
        // all'attacco il ritorno al punto iniziale e' levigato in 1,5 ms: si misura da 15 ms in poi
        for (double ms : { 15.0, 50.0, 100.0, 150.0, 199.0, 250.0 })
        {
            const long at = o + (long) std::lround (ms * SR / 1000.0);
            const double want = baseLog + (std::min (1.0, ms / 200.0) - 1.0) * 2.0;
            maxErr = std::max (maxErr, std::abs (std::log2 (r.freq[(size_t) at]) - want));
        }
    }
    std::printf ("  3 attacchi trovati a %ld, %ld, %ld; scarto massimo dalla curva %.4f ottave\n",
                 r.onsets.size() > 0 ? r.onsets[0] : -1, r.onsets.size() > 1 ? r.onsets[1] : -1, r.onsets.size() > 2 ? r.onsets[2] : -1, maxErr);
    CHECK (maxErr < 0.02, "curva %.4f", maxErr);
    for (size_t k = 0; k < r.onsets.size(); ++k) CHECK (std::abs (r.onsets[k] - (long) (k * 24000 + 2000)) < 48, "attacco %zu a %ld", k, r.onsets[k]);
}

static void testStepTimes()
{
    std::printf ("times dei steps, anche con rampa di tempo\n");
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "3 3 2", "0 50 100", nullptr, "-");
        Params p = base(); p.usePattern = true;
        auto bpmAt = [] (long s) { return 120.0 - 60.0 * std::min (1.0, s / (4.0 * SR)); };
        auto r = run (e, p, std::vector<float> (5 * 48000, 0.0f), block, 120.0, bpmAt);
        // atteso: stessa aritmetica dell'host simulato
        std::vector<long> want;
        double ppq = 0.0, bnd = 0.0;
        const double lens[3] = { 0.75, 0.75, 0.5 };
        int k = 0;
        for (long s = 0; s < 5 * 48000; s += block)
        {
            const int n = (int) std::min<long> (block, 5 * 48000 - s);
            const double bpm = bpmAt (s), dq = bpm / (60.0 * SR);
            for (int i = 0; i < n; ++i)
            {
                const double q = ppq + i * dq;
                while (q + 1e-9 >= bnd) { want.push_back (s + i); bnd += lens[k]; k = (k + 1) % 3; }
            }
            ppq += n * dq;
        }
        long diff = 0;
        const size_t m = std::min (want.size(), r.steps.size());
        for (size_t i = 0; i < m; ++i) diff = std::max (diff, std::abs (want[i] - r.steps[i]));
        std::printf ("  blocchi da %d: %zu passi (attesi %zu), scarto massimo %ld campioni\n", block, r.steps.size(), want.size(), diff);
        CHECK (r.steps.size() == want.size() && diff == 0, "passi con blocchi da %d", block);
    }
}

static void testRestHolds()
{
    std::printf ("s: il pedale resta still e non consuma positions\n");
    Engine e; e.prepare (SR, 2);
    setLines (e, "4 4s 4", "0 100", nullptr, "> .");
    Params p = base(); p.usePattern = true;
    auto r = run (e, p, std::vector<float> (4 * 24000, 0.0f), 128);
    const double lo = levelToHz (0.0, p.closedHz, p.openHz), hi = levelToHz (1.0, p.closedHz, p.openHz);
    // passi: 0 (pos 0, >), fermo (resta a 0, normale), 100 (.), poi ricomincia: 0 (>)
    CHECK (std::abs (cents (r.freq[20000], lo)) < 0.5 && std::abs (cents (r.freq[44000], lo)) < 0.5, "still sulla position precedente");
    CHECK (std::abs (cents (r.freq[68000], hi)) < 0.5, "poi la posizione successiva");
    const double q0 = resonanceToQ (p.resonance);
    CHECK (std::abs (r.q[20000] / (q0 * accentQFactor (Accent::strong, p.accent)) - 1.0) < 1e-3, "accento strong");
    CHECK (std::abs (r.q[44000] / q0 - 1.0) < 1e-3, "nessun accent sul step fermo");
    CHECK (std::abs (r.q[68000] / (q0 * accentQFactor (Accent::weak, p.accent)) - 1.0) < 1e-3, "accento weak");
    std::printf ("  ok: fermo a %.1f Hz, poi %.1f Hz; Q %.2f / %.2f / %.2f\n", r.freq[44000], r.freq[68000], r.q[20000], r.q[44000], r.q[68000]);
}

static void testStability()
{
    std::printf ("stabilita': risonanze e frequenze estreme\n");
    long bad = 0; double mx = 0.0;
    for (int trial = 0; trial < 40; ++trial)
    {
        Engine e; e.prepare (trial % 2 ? 96000.0 : 44100.0, 2);
        setLines (e, "1/2 1 1t", "0 100~ 50 0~ 100", nullptr, "> > . -");
        Params p = base(); p.usePattern = true;
        p.resonance = 1.0; p.accent = 1.0; p.closedHz = 30.0; p.openHz = 20000.0;
        p.glide = 0.05 + 0.9 * (trial % 5) / 4.0;
        const auto in = noise (48000, 1234u + (unsigned) trial, 1.0);
        auto r = run (e, p, in, 1 + 97 * (trial % 7));
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++bad; mx = std::max (mx, (double) std::abs (v)); }
    }
    std::printf ("  40 prove con Q fino a %.0f e salti fra 30 Hz e 20 kHz: valori non finiti %ld, ampiezza massima %.2f\n",
                 resonanceToQ (1.0) * accentQFactor (Accent::strong, 1.0), bad, mx);
    CHECK (bad == 0 && mx < 20.0, "stabilita'");
}

static void testStart()
{
    std::printf ("Avvio\n");
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "0 100", nullptr, "-");
        Params p = base(); p.usePattern = true; p.run = false;
        const auto in = sine (48000, 500.0, 0.4);
        auto r = run (e, p, in, 512);
        double err = 0.0;
        for (long i = 4800; i < 48000; ++i) err = std::max (err, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) i]));
        std::printf ("  Avvio spento: scarto dall'ingresso %.2e\n", err);
        CHECK (err < 1e-6, "pulito");
    }
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "0 100", nullptr, "-");
        Params p = base(); p.usePattern = true; p.run = false; p.refStart = true; p.startQuant = StartQuant::sixteenth;
        auto r = run (e, p, std::vector<float> (48000, 0.0f), 500, 120.0, nullptr, true,
                      [] (long s, Params& pp) { if (s >= 10000) pp.run = true; });
        std::printf ("  accensione a 10000 con quantizza 1/16 e riferimento avvio: primo passo a %ld (atteso 12000)\n", r.steps.empty() ? -1 : r.steps[0]);
        CHECK (! r.steps.empty() && r.steps[0] == 12000, "avvio quantizzato");
    }
}

static void testStress()
{
    std::printf ("stress\n");
    unsigned s = 99u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; };
    long bad = 0; double mx = 0.0;
    for (int trial = 0; trial < 60; ++trial)
    {
        Engine e; e.prepare (rnd() < 0.5 ? 44100.0 : 96000.0, 2);
        setLines (e, "3 1s 2t 1/2", "0 100~ 30", "La2 Mi4~ Do5 Sib3", "> . - .");
        Curve c; parseCurve ("0:0 0.2:1 1:0.4", c); e.setCurve (c);
        Params p = base();
        p.mode = (PosMode) (int) (rnd() * 3); p.usePattern = rnd() < 0.8; p.pedal = rnd();
        p.resonance = rnd(); p.accent = rnd(); p.glide = rnd(); p.ratio = 0.5 + 6 * rnd();
        p.curveOn = rnd() < 0.5; p.curveDepthOct = 4 * rnd(); p.mix = rnd(); p.outGain = 0.5 + rnd();
        p.refStart = rnd() < 0.3; p.run = rnd() < 0.9;
        std::vector<float> in (36000, 0.0f);
        pluck (in, 0, 20000, 82.4 + 300 * rnd(), 0.5);
        pluck (in, 18000, 18000, 110.0 + 200 * rnd(), 0.5);
        auto r = run (e, p, in, 1 + (int) (rnd() * 1024), 60 + 120 * rnd());
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++bad; mx = std::max (mx, (double) std::abs (v)); }
    }
    std::printf ("  60 prove: valori non finiti %ld, ampiezza massima %.2f\n", bad, mx);
    CHECK (bad == 0, "valori non finiti");
}

int main()
{
    testParsers();
    testLevelsPeak();
    testNotes();
    testGlides();
    testJumpsNoClick();
    testAccents();
    testFollow();
    testCurve();
    testStepTimes();
    testRestHolds();
    testStability();
    testStart();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
