// Test numerici del motore di Distorsioni. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace dist;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.141592653589793;

static std::vector<float> sine (long n, double hz, double amp, double sr = SR)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) v[(size_t) i] = (float) (amp * std::sin (2.0 * PI * hz * i / sr));
    return v;
}

static std::vector<float> pink (long n, unsigned seed)
{
    std::vector<float> v ((size_t) n);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (long i = 0; i < n; ++i)
    {
        seed = seed * 1664525u + 1013904223u;
        const double w = ((seed >> 8) / 8388608.0 - 1.0);
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        v[(size_t) i] = (float) (0.05 * (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362));
        b6 = w * 0.115926;
    }
    return v;
}

struct Run { std::vector<float> out[2]; std::vector<long> steps, onsets; std::vector<double> amount; };

static Run run (Engine& e, const Params& p, const std::vector<float>& in, int block, double bpm = 120.0,
                std::function<double (long)> bpmAt = nullptr, bool playing = true,
                std::function<void (long, Params&)> change = nullptr)
{
    Run r;
    r.out[0] = in; r.out[1] = in;
    r.amount.assign (in.size(), 0.0);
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
        for (int i = 0; i < n; ++i) r.amount[(size_t) (s + i)] = e.lastAmount();
        ppq += n * t.bpm / (60.0 * SR);
    }
    return r;
}

// Ampiezza di una frequenza in una finestra (Hann), normalizzata per un seno.
static double amplitudeAt (const std::vector<float>& x, long a, long len, double hz)
{
    double re = 0, im = 0, wsum = 0;
    for (long i = 0; i < len; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * PI * i / (len - 1));
        const double ph = 2.0 * PI * hz * (a + i) / SR;
        re += w * x[(size_t) (a + i)] * std::cos (ph);
        im += w * x[(size_t) (a + i)] * std::sin (ph);
        wsum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / wsum;
}

static double db (double v) { return 20.0 * std::log10 (std::max (v, 1e-12)); }

static double rms (const std::vector<float>& x, long a, long b)
{
    double s = 0; for (long i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / std::max (1L, b - a));
}

static Params base (Type t, double amount)
{
    Params p;
    p.type = t; p.amount = amount; p.mix = 1.0; p.compensate = false; p.outGain = 1.0;
    p.usePattern = false; p.followNote = false; p.toneHz = 20000.0;
    return p;
}

static void testParsers()
{
    std::printf ("righe di testo\n");
    HarmonicList h;
    CHECK (parseHarmonics ("2 3:-6 5:-12", h) && h.size == 3 && h.order[2] == 5 && h.gainDb[1] == -6.0, "harmonics");
    CHECK (! parseHarmonics ("1", h), "1 rifiutato");
    CHECK (! parseHarmonics ("10 2.5 x", h), "fuori intervallo");
    CHECK (parseHarmonics ("3 3:-9", h) && h.size == 1 && h.gainDb[0] == -9.0, "ripetuta vale l'ultima");
    auto dh = describeHarmonics ("1 2 7:+3");
    CHECK (dh.size() == 3 && ! dh[0].ok && dh[1].ok && dh[2].ok && dh[2].what.find ("limited") != std::string::npos, "descrizione armoniche");

    TimeLine t;
    CHECK (parseTimes ("4 2t 1/2 4s", t) && t.size == 4 && std::abs (t.steps[1].len16 - 4.0 / 3.0) < 1e-12 && t.steps[3].rest, "tempi");
    auto dt = describeTimes ("3 2r ~");
    CHECK (dt.size() == 3 && dt[0].ok && ! dt[1].ok && ! dt[2].ok, "descrizione tempi");

    AmountLine a;
    CHECK (parseAmounts ("0 100~ ~40 150", a) && a.size == 4 && a.steps[1].glide && a.steps[2].glide && a.steps[3].value == 1.0, "quantita'");
    auto da = describeAmounts ("50 4s x ~~5");
    CHECK (da.size() == 4 && da[0].ok && ! da[1].ok && ! da[2].ok && ! da[3].ok, "descrizione quantita' %zu", da.size());

    Curve c;
    CHECK (parseCurve ("0.2:0 0.5:1 0.9:0.5", c) && c.size == 3 && c.x[0] == 0.0 && c.x[2] == 1.0, "curva");
    CHECK (std::abs (curveValue (c, 0.25) - 0.5) < 1e-12, "valore della curva");
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓", "formato sedicesimi");
}

static void testLatencyAndIdentity()
{
    std::printf ("latenza e quantita' 0: uscita = ingresso ritardato\n");
    // somma di seni fino a 16 kHz (la banda passante del sovracampionamento arriva a circa 0,4 fs)
    std::vector<float> in (96000, 0.0f);
    const double fs[] = { 97.0, 1000.0, 4999.0, 12001.0, 16000.0 };
    for (long i = 0; i < 96000; ++i) { double v = 0; for (double f : fs) v += 0.12 * std::sin (2.0 * PI * f * i / SR + f); in[(size_t) i] = (float) v; }
    for (Type ty : { Type::harmonics, Type::crossover, Type::fold, Type::phase })
    {
        Engine e; e.prepare (SR, 2);
        const int L = e.latencySamples();
        auto r = run (e, base (ty, 0.0), in, 512);
        double err = 0, ref = 0;
        for (long i = 4800; i < 96000; ++i) { const double d = r.out[0][(size_t) i] - in[(size_t) (i - L)]; err += d * d; ref += (double) in[(size_t) (i - L)] * in[(size_t) (i - L)]; }
        const double rel = 10.0 * std::log10 (err / ref);
        CHECK (rel < (ty == Type::phase ? -200.0 : -60.0), "tipo %d: errore %.1f dB", (int) ty, rel);
        std::printf ("  tipo %d: latenza %d campioni, errore rispetto all'ingresso ritardato %.1f dB\n", (int) ty, L, rel);
    }
    // risposta in frequenza del percorso sovracampionato
    std::printf ("  risposta del sovracampionamento a 48 kHz:");
    for (double f : { 1000.0, 10000.0, 16000.0, 18000.0, 19000.0, 20000.0, 21000.0 })
    {
        Engine e; e.prepare (SR, 2);
        auto r = run (e, base (Type::harmonics, 0.0), sine (48000, f, 0.5), 512);
        std::printf (" %.0f kHz %+.2f dB%s", f / 1000.0, db (amplitudeAt (r.out[0], 12000, 32768, f) / 0.5), f < 21000.0 ? "," : "\n");
        if (f <= 16000.0) CHECK (std::abs (db (amplitudeAt (r.out[0], 12000, 32768, f) / 0.5)) < 0.05, "banda passante a %.0f Hz", f);
    }
}

static void testHarmonics()
{
    std::printf ("armoniche: un seno produce le armoniche scelte a qualunque volume\n");
    HarmonicList h; parseHarmonics ("2 3:-6 5:-12", h);
    for (double amp : { 0.5, 0.05 })
    {
        Engine e; e.prepare (SR, 2); e.setHarmonics (h);
        auto r = run (e, base (Type::harmonics, 1.0), sine (48000, 440.0, amp), 512);
        const long a = 12000, len = 32768;
        const double f1 = amplitudeAt (r.out[0], a, len, 440.0);
        const double rel[] = { 0, db (amplitudeAt (r.out[0], a, len, 880.0) / f1), db (amplitudeAt (r.out[0], a, len, 1320.0) / f1),
                               db (amplitudeAt (r.out[0], a, len, 1760.0) / f1), db (amplitudeAt (r.out[0], a, len, 2200.0) / f1),
                               db (amplitudeAt (r.out[0], a, len, 2640.0) / f1) };
        std::printf ("  ampiezza %.2f: nota %.3f, 2a %.2f dB, 3a %.2f dB, 4a %.1f dB, 5a %.2f dB, 6a %.1f dB\n",
                     amp, f1, rel[1], rel[2], rel[3], rel[4], rel[5]);
        CHECK (std::abs (db (f1 / amp)) < 0.1, "la nota resta");
        CHECK (std::abs (rel[1]) < 0.2 && std::abs (rel[2] + 6.0) < 0.2 && std::abs (rel[4] + 12.0) < 0.2, "livelli delle armoniche");
        CHECK (rel[3] < -60.0 && rel[5] < -60.0, "harmonics non chieste");
    }
}

static void testCrossover()
{
    std::printf ("crossover\n");
    // sopra la soglia la funzione non cambia niente, sotto distorce
    bool same = true, changed = false;
    for (double x = -1.0; x <= 1.0; x += 0.0007)
    {
        const double y = crossoverShape (x, 0.1, 1.0);
        if (std::abs (x) >= 0.1 && y != x) same = false;
        if (std::abs (x) < 0.09 && std::abs (x) > 0.005 && std::abs (y - x) > 1e-4) changed = true;
    }
    CHECK (same && changed, "funzione");
    // nell'effetto: un seno forte resta quasi pulito, uno debole si sgretola
    for (double amp : { 0.5, 0.02 })
    {
        Engine e; e.prepare (SR, 2);
        Params p = base (Type::crossover, 1.0); p.threshold = std::pow (10.0, -30.0 / 20.0);
        auto r = run (e, p, sine (48000, 220.0, amp), 512);
        const long a = 12000, len = 32768;
        const double f1 = amplitudeAt (r.out[0], a, len, 220.0);
        double harm = 0;
        for (int k = 2; k <= 15; ++k) { const double v = amplitudeAt (r.out[0], a, len, 220.0 * k); harm += v * v; }
        const double thd = db (std::sqrt (harm) / f1);
        std::printf ("  seno a %.0f dBFS, soglia -30 dB: distorsione armonica %.1f dB\n", db (amp), thd);
        if (amp > 0.1) CHECK (thd < -25.0, "seno forte troppo distorto");
        else CHECK (thd > -12.0, "seno debole poco distorto");
    }
}

static int countExtrema (std::function<double (double)> f)
{
    int n = 0; double prev = f (0.0), prevD = 0;
    for (int i = 1; i <= 20000; ++i)
    {
        const double x = (double) i / 20000.0;
        const double v = f (x);
        const double d = v - prev;
        if (i > 1 && ((d > 0) != (prevD > 0)) && std::abs (d) > 1e-12) ++n;
        prev = v; prevD = d;
    }
    return n;
}

static void testFold()
{
    std::printf ("wavefold: numero di pieghe\n");
    for (int folds = 1; folds <= 6; ++folds)
    {
        // mezzo periodo di un seno (da 0 a pi): estremi interni = 2*pieghe + 1
        const int ext = countExtrema ([&] (double x) { return foldShape (std::sin (PI * x), folds, 0.0, 1.0); });
        CHECK (ext == 2 * folds + 1, "pieghe %d: %d estremi", folds, ext);
    }
    CHECK (std::abs (foldShape (0.3, 4, 0.0, 0.0) - 0.3) < 1e-12, "quantita' 0 = identita'");
    // nell'effetto, uguale a qualunque volume
    for (double amp : { 0.5, 0.05 })
    {
        Engine e; e.prepare (SR, 2);
        Params p = base (Type::fold, 1.0); p.folds = 2;
        auto r = run (e, p, sine (48000, 220.0, amp), 512);
        const double f1 = amplitudeAt (r.out[0], 12000, 32768, 220.0), f3 = amplitudeAt (r.out[0], 12000, 32768, 660.0);
        std::printf ("  ampiezza %.2f: 3a armonica a %.1f dB dalla nota\n", amp, db (f3 / f1));
        CHECK (db (f3 / f1) > -20.0, "ripiegamento senza armoniche");
    }
}

static void testPhase()
{
    std::printf ("fase: il suono modula il proprio ritardo\n");
    Engine e; e.prepare (SR, 2);
    Params p = base (Type::phase, 1.0); p.colourHz = 300.0;
    const auto in = sine (48000, 440.0, 0.4);
    auto r = run (e, p, in, 512);
    const double f1 = amplitudeAt (r.out[0], 12000, 32768, 440.0);
    double side = 0;
    for (int k = 2; k <= 8; ++k) { const double v = amplitudeAt (r.out[0], 12000, 32768, 440.0 * k); side += v * v; }
    const double lev = db (rms (r.out[0], 12000, 44000) / rms (in, 12000, 44000));
    std::printf ("  componenti nuove %.1f dB dalla nota, livello %+.2f dB\n", db (std::sqrt (side) / f1), lev);
    CHECK (db (std::sqrt (side) / f1) > -40.0, "nessuna modulazione");
    CHECK (std::abs (lev) < 1.0, "il livello cambia troppo");
    double peak = 0; for (long i = 12000; i < 44000; ++i) peak = std::max (peak, (double) std::abs (r.out[0][(size_t) i]));
    CHECK (peak < 0.42, "satura: picco %.3f", peak);
}

static void testAliasing()
{
    std::printf ("aliasing con il sovracampionamento\n");
    {
        // 9a armonica di 3 kHz = 27 kHz, sopra Nyquist: senza sovracampionamento tornerebbe a 21 kHz
        HarmonicList h; parseHarmonics ("9", h);
        Engine e; e.prepare (SR, 2); e.setHarmonics (h);
        auto r = run (e, base (Type::harmonics, 1.0), sine (48000, 3000.0, 0.5), 512);
        const double f1 = amplitudeAt (r.out[0], 12000, 32768, 3000.0);
        const double alias = amplitudeAt (r.out[0], 12000, 32768, 21000.0);
        std::printf ("  armonica 9 di 3 kHz: ritorno a 21 kHz a %.1f dB dalla nota\n", db (alias / f1));
        CHECK (db (alias / f1) < -60.0, "aliasing armoniche");
    }
    {
      for (double f0 : { 440.0, 2500.0 })
      {
        // ripiegamento forte: energia fuori dalle armoniche sotto 18 kHz
        Engine e; e.prepare (SR, 2);
        Params p = base (Type::fold, 1.0); p.folds = 6;
        auto r = run (e, p, sine (48000, f0, 0.5), 512);
        double harm = 0, other = 0;
        for (double f = 100.0; f < 18000.0; f += 25.0)
        {
            const double v = amplitudeAt (r.out[0], 12000, 16384, f);
            const double k = f / f0;
            if (std::abs (f - std::round (k) * f0) < 30.0) harm += v * v; else other += v * v;
        }
        std::printf ("  ripiegamento 6 pieghe su %.0f Hz: energia non armonica %.1f dB sotto le armoniche\n", f0, db (std::sqrt (other / harm)));
        CHECK (db (std::sqrt (other / harm)) < (f0 > 1000.0 ? -30.0 : -50.0), "aliasing ripiegamento");
      }
    }
}

static void testCompensation()
{
    std::printf ("compensazione del volume su rumore rosa\n");
    const auto in = pink (5 * 48000, 7u);
    const double rin = rms (in, 2 * 48000, 5 * 48000);
    HarmonicList h; parseHarmonics ("2 3 4 5", h);
    for (Type ty : { Type::harmonics, Type::crossover, Type::fold, Type::phase })
    {
        Engine e; e.prepare (SR, 2); e.setHarmonics (h);
        Params p = base (ty, 0.8); p.compensate = true; p.threshold = 0.05; p.folds = 4;
        auto r = run (e, p, in, 512);
        const double d = db (rms (r.out[0], 2 * 48000, 5 * 48000) / rin);
        Params q = p; q.compensate = false;
        Engine e2; e2.prepare (SR, 2); e2.setHarmonics (h);
        auto r2 = run (e2, q, in, 512);
        const double d2 = db (rms (r2.out[0], 2 * 48000, 5 * 48000) / rin);
        std::printf ("  tipo %d: senza compensazione %+.1f dB, con compensazione %+.2f dB\n", (int) ty, d2, d);
        CHECK (std::abs (d) < 1.0, "tipo %d fuori di %.2f dB", (int) ty, d);
    }
}

static void testPattern()
{
    std::printf ("quantita' a pattern\n");
    TimeLine t; parseTimes ("4 2 2", t);
    AmountLine a; parseAmounts ("0 100 50", a);
    Params p = base (Type::harmonics, 1.0); p.usePattern = true;
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2); e.setTimes (t); e.setAmounts (a);
        auto r = run (e, p, std::vector<float> (96000, 0.0f), block);
        // 120 BPM: 6000 campioni a sedicesimo; passi a 0, 24000, 36000, 48000, ...
        const long exp[] = { 0, 24000, 36000, 48000, 72000, 84000 };
        bool ok = r.steps.size() >= 6;
        for (int i = 0; i < 6 && ok; ++i) ok = r.steps[(size_t) i] == exp[i];
        CHECK (ok, "blocco %d: passi sbagliati", block);
        // quantita' a meta' dei passi
        CHECK (r.amount[12000] < 0.01 && std::abs (r.amount[30000] - 1.0) < 0.01 && std::abs (r.amount[42000] - 0.5) < 0.01,
               "blocco %d: quantita' %.3f %.3f %.3f", block, r.amount[12000], r.amount[30000], r.amount[42000]);
    }
    {
        // rampa di tempo 120 -> 60 in 2 s: i passi seguono la posizione musicale
        Engine e; e.prepare (SR, 2); e.setTimes (t); e.setAmounts (a);
        auto bpmAt = [] (long s) { return 120.0 - 60.0 * std::min (1.0, s / 96000.0); };
        auto r = run (e, p, std::vector<float> (144000, 0.0f), 1, 120.0, bpmAt);
        // posizione attesa: integrale del tempo
        double q = 0; long k = 0; int checked = 0, bad = 0;
        std::vector<long> expect;
        double next = 0.0; const double lens[] = { 1.0, 0.5, 0.5 }; int idx = 0;
        for (long s = 0; s < 144000 && expect.size() < 12; ++s)
        {
            if (q + 1e-9 >= next) { expect.push_back (s); next += lens[idx]; idx = (idx + 1) % 3; }
            q += bpmAt (s) / (60.0 * SR);
        }
        for (size_t i = 0; i < expect.size() && i < r.steps.size(); ++i) { ++checked; if (std::abs (r.steps[i] - expect[i]) > 1) ++bad; }
        (void) k;
        std::printf ("  rampa 120 -> 60 BPM: %d passi su %d al campione atteso\n", checked - bad, checked);
        CHECK (bad == 0 && checked >= 6, "rampa: %d sbagliati su %d", bad, checked);
    }
    {
        // scivolata: a meta' del passo la quantita' e' a meta' strada
        AmountLine g; parseAmounts ("0 100~", g);
        TimeLine t2; parseTimes ("4 4", t2);
        Engine e; e.prepare (SR, 2); e.setTimes (t2); e.setAmounts (g);
        auto r = run (e, p, std::vector<float> (60000, 0.0f), 1);
        std::printf ("  scivolata 0 -> 100: a 1/4 %.3f, a 1/2 %.3f, a 3/4 %.3f del passo\n", r.amount[24000 + 6000], r.amount[24000 + 12000], r.amount[24000 + 18000]);
        CHECK (std::abs (r.amount[36000] - 0.5) < 0.01 && std::abs (r.amount[30000] - 0.25) < 0.01, "scivolata");
    }
    {
        // passo pulito: uscita uguale all'ingresso ritardato
        TimeLine t3; parseTimes ("4 4s", t3);
        AmountLine full; parseAmounts ("100", full);
        HarmonicList h; parseHarmonics ("2 3", h);
        Engine e; e.prepare (SR, 2); e.setTimes (t3); e.setAmounts (full); e.setHarmonics (h);
        const auto in = sine (96000, 300.0, 0.4);
        auto r = run (e, p, in, 512);
        const int L = e.latencySamples();
        double errRest = 0, errOn = 0;
        for (long i = 24000 + L + 2400; i < 48000 + L - 100; ++i) errRest = std::max (errRest, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) (i - L)]));
        for (long i = 6000 + L; i < 18000 + L; ++i) errOn = std::max (errOn, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) (i - L)]));
        std::printf ("  passo pulito: scarto dall'originale %.1e (nel passo attivo %.2f)\n", errRest, errOn);
        CHECK (errRest < 1e-3 && errOn > 0.1, "step pulito");
    }
}

static void testFollowNote()
{
    std::printf ("follows the note\n");
    // note di piano sintetico ogni 0,5 s
    std::vector<float> in (144000, 0.0f);
    for (int k = 0; k < 6; ++k)
        for (long i = 0; i < 20000; ++i)
        {
            const long s = 3000 + k * 24000 + i;
            if (s >= (long) in.size()) break;
            in[(size_t) s] += (float) (0.5 * std::exp (-i / 4000.0) * std::sin (2.0 * PI * 220.0 * i / SR));
        }
    Curve c; parseCurve ("0:0 1:1", c);
    Params p = base (Type::harmonics, 1.0); p.followNote = true; p.curveMs = 400.0;
    Engine e; e.prepare (SR, 2); e.setCurve (c);
    auto r = run (e, p, in, 512);
    int found = 0; double worst = 0;
    for (int k = 0; k < 6; ++k)
        for (long o : r.onsets)
            if (std::abs (o - (3000 + k * 24000)) < 480) { ++found; worst = std::max (worst, std::abs (o - (3000.0 + k * 24000)) / SR * 1000.0); break; }
    std::printf ("  attacchi trovati %d su 6 (falsi %zu), scarto massimo %.2f ms\n", found, r.onsets.size() - (size_t) found, worst);
    CHECK (found == 6 && r.onsets.size() == 6, "attacchi");
    const long o = r.onsets.empty() ? 3000 : r.onsets[1];
    std::printf ("  curva 0 -> 1 in 400 ms: dopo 10 ms %.3f, dopo 200 ms %.3f, dopo 300 ms %.3f\n",
                 r.amount[(size_t) (o + 480)], r.amount[(size_t) (o + 9600)], r.amount[(size_t) (o + 14400)]);
    CHECK (r.amount[(size_t) (o + 480)] < 0.05 && std::abs (r.amount[(size_t) (o + 9600)] - 0.5) < 0.02 && std::abs (r.amount[(size_t) (o + 14400)] - 0.75) < 0.02, "curva");
}

static void testAvvio()
{
    std::printf ("Avvio\n");
    HarmonicList h; parseHarmonics ("2 3", h);
    const auto in = sine (72000, 300.0, 0.4);
    {
        Engine e; e.prepare (SR, 2); e.setHarmonics (h);
        Params p = base (Type::harmonics, 1.0); p.run = false;
        auto r = run (e, p, in, 512);
        const int L = e.latencySamples();
        double err = 0; for (long i = 2000; i < 72000; ++i) err = std::max (err, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) (i - L)]));
        std::printf ("  spento: scarto dall'originale %.1e\n", err);
        CHECK (err < 1e-6, "Start spento non pulito");
    }
    {
        // acceso a meta' blocco con quantizzazione 1/16: parte al sedicesimo successivo
        TimeLine t; parseTimes ("4", t);
        AmountLine a; parseAmounts ("100", a);
        Engine e; e.prepare (SR, 2); e.setHarmonics (h); e.setTimes (t); e.setAmounts (a);
        Params p = base (Type::harmonics, 1.0); p.usePattern = true; p.run = false; p.refStart = true;
        auto r = run (e, p, std::vector<float> (72000, 0.0f), 512, 120.0, nullptr, true,
                      [] (long s, Params& pp) { if (s >= 25000) pp.run = true; });
        std::printf ("  acceso a 25088 con riferimento avvio: primo passo a %ld (atteso 30000)\n", r.steps.empty() ? -1L : r.steps[0]);
        CHECK (! r.steps.empty() && r.steps[0] == 30000, "avvio quantizzato");
    }
}

static void testStress()
{
    std::printf ("stress: parametri, blocchi e tempi variabili\n");
    unsigned s = 99u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double (1u << 24); };
    long bad = 0; double maxAbs = 0;
    for (int trial = 0; trial < 120; ++trial)
    {
        Engine e; e.prepare (rnd() < 0.5 ? 44100.0 : 96000.0, 2);
        HarmonicList h; parseHarmonics ("2 3:-3 5:-6 9", h); e.setHarmonics (h);
        TimeLine t; parseTimes ("2 1t 3s 1/2", t); e.setTimes (t);
        AmountLine a; parseAmounts ("0 100~ 30", a); e.setAmounts (a);
        Curve c; parseCurve ("0:1 0.3:0 1:0.6", c); e.setCurve (c);
        Params p;
        p.type = (Type) (int) (rnd() * 4); p.amount = rnd(); p.threshold = std::pow (10.0, -60.0 * rnd() / 20.0);
        p.folds = 1 + (int) (rnd() * 8); p.symmetry = 2 * rnd() - 1; p.colourHz = 20 + rnd() * 5000;
        p.usePattern = rnd() < 0.5; p.followNote = rnd() < 0.5; p.curveMs = 20 + rnd() * 3000;
        p.toneHz = 500 + rnd() * 19500; p.mix = rnd(); p.compensate = rnd() < 0.5; p.outGain = 1.0;
        std::vector<float> in = pink (40000, (unsigned) trial + 1u);
        const auto sn = sine (40000, 50 + rnd() * 3000, 0.9);
        for (size_t i = 0; i < in.size(); ++i) in[i] = 0.5f * in[i] + sn[i];
        auto r = run (e, p, in, 1 + (int) (rnd() * 1024), 40 + rnd() * 160);
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++bad; maxAbs = std::max (maxAbs, (double) std::abs (v)); }
    }
    std::printf ("  ampiezza massima %.2f\n", maxAbs);
    CHECK (bad == 0, "%ld campioni non finiti", bad);
    CHECK (maxAbs < 16.0, "ampiezza %.2f", maxAbs);
}

static void testPatternCompensation()
{
    std::printf ("compensazione con il pattern: volume uguale nei steps distorti e in quelli puliti\n");
    struct Case { const char* times; const char* amounts; };
    for (int type = 0; type < 4; ++type)
        for (auto cs : { Case { "2 2", "100 30" }, Case { "4 4", "100 0" }, Case { "8 8", "100 30~" } })
        {
            dist::Engine e; e.prepare (48000.0, 2);
            dist::HarmonicList h; dist::parseHarmonics ("2 3:-6", h); e.setHarmonics (h);
            dist::TimeLine t; dist::parseTimes (cs.times, t); e.setTimes (t);
            dist::AmountLine a; dist::parseAmounts (cs.amounts, a); e.setAmounts (a);
            dist::Curve c; dist::parseCurve ("0:1 1:1", c); e.setCurve (c);
            dist::Params p; p.amount = 1.0; p.usePattern = true; p.startQuant = dist::StartQuant::none;
            p.type = (dist::Type) type; p.folds = 3;
            dist::Transport tr; tr.playing = true; tr.hasPpq = true;
            const int N = 48000 * 8;
            std::vector<float> L ((size_t) N), R ((size_t) N), D ((size_t) N);
            for (int i = 0; i < N; ++i) L[(size_t) i] = R[(size_t) i] = D[(size_t) i] = (float) (0.3 * std::sin (2.0 * M_PI * 220.0 * i / 48000.0));
            for (int b = 0; b < N; b += 512) { float* io[2] = { L.data() + b, R.data() + b }; tr.ppq = b * 2.0 / 48000.0; e.process (io, 2, 512, p, tr); }
            const int lat = e.latencySamples();
            double worst = 0.0;
            for (int s = 8; s < 30; ++s)   // finestre di 1/8 (12000 campioni) dopo 2 secondi
            {
                const int a0 = s * 12000 + lat + 600, a1 = (s + 1) * 12000 + lat - 600;
                double so = 0, sd = 0;
                for (int i = a0; i < a1; ++i) { so += (double) L[(size_t) i] * L[(size_t) i]; sd += (double) D[(size_t) (i - lat)] * D[(size_t) (i - lat)]; }
                worst = std::max (worst, std::abs (10.0 * std::log10 (so / sd)));
            }
            std::printf ("  tipo %d, tempi \"%s\", quantita' \"%s\": scarto massimo di volume %.2f dB\n", type, cs.times, cs.amounts, worst);
            CHECK (worst < 0.5, "tipo %d: %.2f dB", type, worst);
        }
}

int main()
{
    testParsers();
    testLatencyAndIdentity();
    testHarmonics();
    testCrossover();
    testFold();
    testPhase();
    testAliasing();
    testCompensation();
    testPatternCompensation();
    testPattern();
    testFollowNote();
    testAvvio();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
