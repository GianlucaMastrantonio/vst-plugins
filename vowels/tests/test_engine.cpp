// Test numerici del motore di Vocali. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <vector>

using namespace vocali;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.141592653589793;

static double dB (double g) { return 20.0 * std::log10 (std::max (g, 1e-30)); }

static std::vector<float> noise (long n, unsigned seed, double amp)
{
    std::vector<float> v ((size_t) n);
    for (long i = 0; i < n; ++i) { seed = seed * 1664525u + 1013904223u; v[(size_t) i] = (float) (amp * ((seed >> 8) / 8388608.0 - 1.0)); }
    return v;
}

// Rumore rosa (filtro di Paul Kellet sul rumore bianco).
static std::vector<float> pink (long n, unsigned seed, double amp)
{
    auto w = noise (n, seed, 1.0);
    std::vector<float> v ((size_t) n);
    double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (long i = 0; i < n; ++i)
    {
        const double x = w[(size_t) i];
        b0 = 0.99886 * b0 + x * 0.0555179; b1 = 0.99332 * b1 + x * 0.0750759;
        b2 = 0.96900 * b2 + x * 0.1538520; b3 = 0.86650 * b3 + x * 0.3104856;
        b4 = 0.55000 * b4 + x * 0.5329522; b5 = -0.7616 * b5 - x * 0.0168980;
        v[(size_t) i] = (float) (amp * 0.11 * (b0 + b1 + b2 + b3 + b4 + b5 + b6 + x * 0.5362));
        b6 = x * 0.115926;
    }
    return v;
}

// Dente di sega a banda limitata (armoniche fino a 'top' Hz).
static std::vector<float> saw (long n, double f0, double amp, double top = 8000.0)
{
    std::vector<float> v ((size_t) n, 0.0f);
    for (int h = 1; h * f0 < top; ++h)
        for (long i = 0; i < n; ++i) v[(size_t) i] += (float) (amp * (2.0 / PI) / h * std::sin (2.0 * PI * h * f0 * i / SR));
    return v;
}

static double rms (const std::vector<float>& x, long a, long b)
{
    double s = 0.0;
    for (long i = a; i < b; ++i) s += (double) x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / std::max (1L, b - a));
}

struct Run { std::vector<float> out[2]; std::vector<long> steps; std::vector<double> f1, f2, w; };

static Run run (Engine& e, const Params& p, const std::vector<float>& in, int block, double bpm = 120.0,
                std::function<double (long)> bpmAt = nullptr, bool playing = true,
                std::function<void (long, Params&)> change = nullptr, double sr = SR, int channels = 2)
{
    Run r;
    r.out[0] = in; r.out[1] = in;
    r.f1.assign (in.size(), 0.0); r.f2.assign (in.size(), 0.0); r.w.assign (in.size(), 0.0);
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
        e.process (io, channels, n, pp, t);
        for (int k : e.lastStepStarts()) r.steps.push_back (s + k);
        for (int i = 0; i < n; ++i)
        {
            r.f1[(size_t) (s + i)] = e.lastFormants().hz[0];
            r.f2[(size_t) (s + i)] = e.lastFormants().hz[1];
            r.w[(size_t) (s + i)] = e.lastFilterWeight();
        }
        ppq += n * t.bpm / (60.0 * sr);
    }
    return r;
}

// Un campione alla volta: traccia esatta di forma e peso.
static Run runFine (Engine& e, const Params& p, const std::vector<float>& in, double bpm = 120.0)
{
    return run (e, p, in, 1, bpm);
}

static std::complex<double> dft (const std::vector<float>& x, long a, long len, double hz, double sr = SR)
{
    std::complex<double> s = 0.0;
    const std::complex<double> step = std::exp (std::complex<double> (0.0, -2.0 * PI * hz / sr));
    std::complex<double> ph = 1.0;
    for (long i = 0; i < len; ++i) { s += (double) x[(size_t) (a + i)] * ph; ph *= step; if ((i & 1023) == 0) ph /= std::abs (ph); }
    return s;
}

static Params base()
{
    Params p;
    p.mix = 1.0; p.outGain = 1.0; p.compensate = false; p.voce = 0.0; p.nettezza = 50.0;
    p.glide = 1.0; p.run = true; p.startQuant = StartQuant::none; p.refStart = false;
    return p;
}

static void setLines (Engine& e, const char* times, const char* vow)
{
    TimeLine t; VowelLine v;
    if (times && parseTimes (times, t)) e.setTimes (t);
    if (vow && parseVowels (vow, v)) e.setVowels (v);
}

// ------------------------------------------------------------------ test

static void testParsers()
{
    std::printf ("righe di testo\n");
    TimeLine t;
    CHECK (parseTimes ("4 2t 1/2 4s", t) && t.size == 4 && std::abs (t.steps[1].len16 - 4.0 / 3.0) < 1e-12 && t.steps[3].rest, "times");
    auto dt = describeTimes ("3 2r ~ > 4a");
    CHECK (dt.size() == 5 && dt[0].ok && ! dt[1].ok && ! dt[2].ok && ! dt[3].ok && ! dt[4].ok, "descrizione tempi");
    CHECK (dt[4].what.find ("vowels") != std::string::npos, "vocale nella riga dei tempi: %s", dt[4].what.c_str());

    VowelLine v;
    CHECK (parseVowels ("a o i ~u e", v) && v.size == 5 && v.steps[3].vowel == 4 && v.steps[3].glide && ! v.steps[2].glide, "vowels");
    CHECK (parseVowels ("aoi~ue", v) && v.size == 5 && v.steps[3].glide, "vocali attaccate");
    CHECK (parseVowels ("u~ A È", v) && v.size == 3 && v.steps[0].glide && v.steps[1].vowel == 0 && v.steps[2].vowel == 1, "~ dopo, maiuscole, accenti");
    auto dv = describeVowels ("a 4 r x ~~a ~ ao~ > ~i");
    CHECK (dv.size() == 9, "gettoni %zu", dv.size());
    const bool okWant[9] = { true, false, false, false, false, false, false, false, true };
    for (size_t i = 0; i < dv.size() && i < 9; ++i)
    {
        CHECK (dv[i].ok == okWant[i], "gettone %zu '%s'", i, dv[i].text.c_str());
        std::printf ("  %-4s %s\n", dv[i].text.c_str(), dv[i].what.c_str());
    }
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓" && formatSixteenths (4.0) == "4", "formato sedicesimi");
}

// La risposta del banco nel motore coincide con quella calcolata, e i picchi cadono sulle
// frequenze di riferimento.
static void testFormantPeaks()
{
    std::printf ("formanti: picchi alle frequenze di riferimento (voce 0, nettezza 50)\n");
    double worstMatch = 0.0, worst123 = 0.0, worst45 = 0.0;
    for (int vv = 0; vv < numVowels; ++vv)
    {
        Engine e; e.prepare (SR, 2);
        const char line[2] = { vowelName (vv), 0 };
        setLines (e, "4", line);
        Params p = base();
        std::vector<float> in (4800 + 48000, 0.0f);
        in[4800] = 1.0f;
        auto r = run (e, p, in, 256);
        const auto fs = filterFormants (vv, 0.0, 50.0, SR);
        // confronto risposta misurata e calcolata su 40 frequenze
        for (int k = 0; k < 40; ++k)
        {
            const double f = 100.0 * std::pow (60.0, k / 39.0);
            const double m = std::abs (dft (r.out[0], 4800, 48000, f));
            worstMatch = std::max (worstMatch, std::abs (dB (m) - dB (bankResponse (fs, f, SR))));
        }
        std::printf ("  %c:", vowelName (vv));
        const auto& d = vowelData (vv);
        for (int i = 0; i < numFormants; ++i)
        {
            const double F = d.f[(size_t) i].hz, B = d.f[(size_t) i].bw;
            // massimo locale della risposta misurata vicino alla formante, a passi di 0,5 Hz
            double best = F, bestM = -1.0;
            for (double f = F - 0.6 * B; f <= F + 0.6 * B; f += 0.5)
            {
                const double m = bankResponse (fs, f, SR);
                if (m > bestM) { bestM = m; best = f; }
            }
            // affina sulla risposta misurata
            double lo = best - 1.0, hi = best + 1.0;
            for (int it = 0; it < 30; ++it)
            {
                const double c = lo + (hi - lo) / 3.0, dd = hi - (hi - lo) / 3.0;
                if (std::abs (dft (r.out[0], 4800, 48000, c)) > std::abs (dft (r.out[0], 4800, 48000, dd))) hi = dd; else lo = c;
            }
            const double pk = 0.5 * (lo + hi);
            const bool interior = pk > F - 0.59 * B && pk < F + 0.59 * B;
            std::printf ("  F%d %.0f→%.1f%s", i + 1, F, pk, interior ? "" : "(nessun picco)");
            if (i < 3) worst123 = std::max (worst123, std::abs (pk - F));
            else if (interior) worst45 = std::max (worst45, std::abs (pk - F));
            if (i < 3) CHECK (std::abs (pk - F) < 5.0, "%c F%d picco %.1f invece di %.0f", vowelName (vv), i + 1, pk, F);
        }
        std::printf ("\n");
    }
    std::printf ("  scarto massimo F1-F3 %.1f Hz, F4-F5 (dove c'e' un picco) %.1f Hz; misura contro calcolo %.3f dB\n", worst123, worst45, worstMatch);
    CHECK (worstMatch < 0.05, "risposta misurata contro calcolata %.3f dB", worstMatch);

    // guadagni dei filtri: quelli della tabella; livelli della risposta ai picchi: un poco
    // piu' alti dove la gonna della formante vicina si somma (come in Csound)
    double worstGain = 0.0, worstLevel = 0.0;
    for (int vv = 0; vv < numVowels; ++vv)
    {
        const auto fs = filterFormants (vv, 0.0, 50.0, SR);
        const auto& d = vowelData (vv);
        for (int i = 0; i < numFormants; ++i) worstGain = std::max (worstGain, std::abs (dB (fs.gain[(size_t) i]) - d.f[(size_t) i].db));
        std::printf ("  %c, livello ai picchi meno tabella:", vowelName (vv));
        for (int i = 0; i < 3; ++i)
        {
            const double l = dB (bankResponse (fs, d.f[(size_t) i].hz, SR)) - d.f[(size_t) i].db;
            worstLevel = std::max (worstLevel, std::abs (l));
            std::printf (" F%d %+.2f dB", i + 1, l);
        }
        std::printf ("\n");
    }
    std::printf ("  guadagni dei filtri contro tabella %.1e dB; livelli ai picchi di F1-F3 al massimo %.2f dB sopra la tabella\n", worstGain, worstLevel);
    CHECK (worstGain < 1e-9, "guadagni %.2e", worstGain);
    CHECK (worstLevel < 5.0, "livelli %.2f dB", worstLevel);
}

static void testVoice()
{
    std::printf ("voce: tutte le formanti moltiplicate per 2^(voce/100)\n");
    for (double voce : { -100.0, -50.0, 25.0, 50.0, 100.0 })
    {
        const double want = std::exp2 (voce / 100.0);
        double worst = 0.0;
        double peakRatio = 0.0;
        for (int vv = 0; vv < numVowels; ++vv)
        {
            Engine e; e.prepare (SR, 2);
            const char line[2] = { vowelName (vv), 0 };
            setLines (e, "4", line);
            Params p = base(); p.voce = voce;
            std::vector<float> in (4800 + 48000, 0.0f);
            in[4800] = 1.0f;
            auto r = run (e, p, in, 256);
            for (int i = 0; i < numFormants; ++i)
                worst = std::max (worst, std::abs (e.lastFormants().hz[(size_t) i] / (filterFormants (vv, 0.0, 50.0, SR).hz[(size_t) i] * want) - 1.0));
            if (vv == 0)
            {
                // picco di F1 della a misurato
                const double F = 650.0 * want;
                double best = F, bm = -1.0;
                for (double f = 0.9 * F; f <= 1.1 * F; f += 0.25)
                {
                    const double m = std::abs (dft (r.out[0], 4800, 48000, f));
                    if (m > bm) { bm = m; best = f; }
                }
                Engine e0; e0.prepare (SR, 2); setLines (e0, "4", "a");
                auto r0 = run (e0, base(), in, 256);
                double b0 = 650.0, m0 = -1.0;
                for (double f = 600.0; f <= 700.0; f += 0.25)
                {
                    const double m = std::abs (dft (r0.out[0], 4800, 48000, f));
                    if (m > m0) { m0 = m; b0 = f; }
                }
                peakRatio = best / b0;
            }
        }
        std::printf ("  voce %+4.0f: fattore atteso %.4f, formanti fuori dal fattore %.1e, picco F1 della a misurato %.4f\n",
                     voce, want, worst, peakRatio);
        CHECK (worst < 1e-9, "voce %.0f", voce);
        CHECK (std::abs (peakRatio / want - 1.0) < 0.003, "picco con voce %.0f: %.4f", voce, peakRatio);
    }
    // limite in alto: niente oltre 0,45 * sr
    {
        Engine e; e.prepare (22050.0, 2);
        setLines (e, "4", "e");
        Params p = base(); p.voce = 100.0;
        run (e, p, std::vector<float> (2000, 0.0f), 256, 120.0, nullptr, true, nullptr, 22050.0);
        double top = 0.0;
        for (int i = 0; i < numFormants; ++i) top = std::max (top, e.lastFormants().hz[(size_t) i]);
        std::printf ("  a 22050 Hz con voce +100 la formante piu' alta e' %.0f Hz (limite %.0f)\n", top, 0.45 * 22050.0);
        CHECK (top <= 0.45 * 22050.0 + 1e-6, "limite");
    }
}

static void testClarity()
{
    std::printf ("nettezza: larghezze per 2^((50-n)/25)\n");
    for (double n : { 0.0, 25.0, 50.0, 75.0, 100.0 })
    {
        const auto s = vowelFormants (0, 0.0, n, SR);
        const double f = std::exp2 ((50.0 - n) / 25.0);
        double worst = 0.0;
        for (int i = 0; i < numFormants; ++i) worst = std::max (worst, std::abs (s.bw[(size_t) i] / (vowelData (0).f[(size_t) i].bw * f) - 1.0));
        // larghezza a -3 dB misurata su F1 della i (formante isolata)
        const auto si = filterFormants (2, 0.0, n, SR);
        const double pk = bankResponse (si, si.hz[0], SR);
        double lo = si.hz[0], hi = si.hz[0];
        while (bankResponse (si, lo, SR) > pk / std::sqrt (2.0)) lo -= 0.05;
        while (bankResponse (si, hi, SR) > pk / std::sqrt (2.0)) hi += 0.05;
        std::printf ("  nettezza %3.0f: fattore %.3f, F1 della i larga %.1f Hz a -3 dB (atteso %.1f)\n", n, f, hi - lo, 40.0 * f);
        CHECK (worst < 1e-9, "nettezza %.0f", n);
        CHECK (std::abs ((hi - lo) / (40.0 * f) - 1.0) < 0.06, "larghezza misurata %.1f", hi - lo);
    }
}

static void testGlides()
{
    std::printf ("scivolate: arrivano alla vocale nel tempo giusto\n");
    for (double gl : { 1.0, 0.5, 0.25 })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4 4", "a ~u");
        Params p = base(); p.glide = gl;
        const long L = 24000;   // 4/16 a 120 BPM
        auto r = runFine (e, p, std::vector<float> (2 * L + 4800, 0.0f));
        const double f2a = filterFormants (0, 0.0, 50.0, SR).hz[1], f2u = filterFormants (4, 0.0, 50.0, SR).hz[1];
        const long tEnd = L + (long) std::lround (gl * L);
        const double mid = r.f2[(size_t) (L + (long) std::lround (0.5 * gl * L))];
        const double wantMid = std::sqrt (f2a * f2u);
        const double atEnd5 = r.f2[(size_t) std::min (2 * L - 1, tEnd + 240)];
        const double before = r.f2[(size_t) (L - 1)];
        // istante in cui F2 arriva entro l'1% della u
        long reach = -1;
        for (long i = L; i < (long) r.f2.size(); ++i) if (std::abs (r.f2[(size_t) i] / f2u - 1.0) < 0.01) { reach = i; break; }
        std::printf ("  scivolata %3.0f%%: F2 %.1f prima, %.1f a meta' (atteso %.1f), fine prevista dopo %.1f ms, poco dopo %.1f (u %.1f)\n",
                     gl * 100, before, mid, wantMid, (tEnd - L) * 1000.0 / SR, atEnd5, f2u);
        CHECK (std::abs (before / f2a - 1.0) < 1e-6, "partenza");
        CHECK (std::abs (mid / wantMid - 1.0) < 0.01, "meta' %.1f", mid);
        const double reachWant = (1.0 - std::log (1.01) / std::log (f2a / f2u)) * gl * L;
        std::printf ("    arrivo entro l'1%% atteso dopo %.1f ms, misurato %.1f ms\n", reachWant * 1000.0 / SR, (reach - L) * 1000.0 / SR);
        CHECK (reach > 0 && std::abs ((reach - L) - reachWant) < 0.002 * SR, "arrivo %ld", reach - L);
        CHECK (std::abs (atEnd5 / f2u - 1.0) < 0.003, "fine %.2f", atEnd5);
    }
}

// Picco di "derivata seconda" su finestre di 1 ms: un click e' energia a larga banda.
static double hfMax (const std::vector<float>& x, long a, long b)
{
    double mx = 0.0;
    for (long w = a; w + 48 <= b; w += 24)
    {
        double s = 0.0;
        for (long i = w; i < w + 48; ++i) { const double d = x[(size_t) i] - 2.0 * x[(size_t) i - 1] + x[(size_t) i - 2]; s += d * d; }
        mx = std::max (mx, std::sqrt (s / 48.0));
    }
    return mx;
}

static void testNoClicks()
{
    std::printf ("salti e scivolate senza click (dente di sega a 110 Hz)\n");
    struct Case { const char* name; const char* times; const char* vow; };
    for (const Case c : { Case { "salto a→i", "4", "a i" }, Case { "salto i→u", "4", "i u" }, Case { "scivolata a→i", "4", "a ~i" },
                          Case { "s fra a e o", "4 4s", "a o" } })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, c.times, c.vow);
        Params p = base(); p.compensate = true;
        const auto in = saw (4 * 24000, 110.0, 0.3);
        auto r = run (e, p, in, 64);
        // stato fermo: tratti centrali dei passi; transizioni: 10 ms attorno all'inizio dei passi
        double steady = 0.0, trans = 0.0;
        for (size_t k = 1; k < r.steps.size(); ++k)
        {
            const long s0 = r.steps[k];
            trans = std::max (trans, hfMax (r.out[0], s0 - 480, std::min ((long) in.size(), s0 + 960)));
        }
        for (size_t k = 0; k + 1 < r.steps.size(); ++k)
            steady = std::max (steady, hfMax (r.out[0], r.steps[k] + 6000, r.steps[k + 1] - 2000));
        steady = std::max (steady, hfMax (in, 2000, 20000));   // anche il suono pulito
        std::printf ("  %-14s: picco nelle transizioni %.5f, picco nei tratti fermi %.5f (rapporto %.2f)\n", c.name, trans, steady, trans / steady);
        CHECK (trans < 1.25 * steady, "%s: %.2f", c.name, trans / steady);
    }
}

static void testRests()
{
    std::printf ("s: step senza filtro, con sfumatura, e non consuma vowels\n");
    Engine e; e.prepare (SR, 2);
    setLines (e, "4 4s 4", "a o");
    Params p = base();
    const long L = 24000;
    const auto in = saw (4 * L, 110.0, 0.3);
    auto r = runFine (e, p, in);
    const long fade = (long) std::lround (restFadeMs / 1000.0 * SR);
    double err = 0.0;
    for (long i = L + fade; i < 2 * L - fade; ++i) err = std::max (err, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) i]));
    const double wHalf = r.w[(size_t) (L + fade / 2)], wEndIn = r.w[(size_t) (2 * L - fade / 2)], wStart = r.w[(size_t) (2 * L)];
    const double f1Third = r.f1[(size_t) (2 * L + 12000)], f1Fourth = r.f1[(size_t) (3 * L + 12000)];
    std::printf ("  dentro la s scarto dall'ingresso %.1e; peso a meta' sfumatura %.3f, 2,5 ms prima della fine %.3f, all'inizio del passo dopo %.3f\n",
                 err, wHalf, wEndIn, wStart);
    const double f1o = filterFormants (3, 0.0, 50.0, SR).hz[0], f1a = filterFormants (0, 0.0, 50.0, SR).hz[0];
    std::printf ("  terzo passo F1 %.1f Hz (o %.1f), quarto passo F1 %.1f Hz (a %.1f)\n", f1Third, f1o, f1Fourth, f1a);
    CHECK (err == 0.0, "s pulita %.2e", err);
    CHECK (std::abs (wHalf - 0.5) < 0.01 && std::abs (wEndIn - 0.5) < 0.01 && wStart == 1.0, "sfumature");
    CHECK (std::abs (f1Third - f1o) < 0.01 && std::abs (f1Fourth - f1a) < 0.01, "la s non consuma vowels");

    // tutte s: sempre pulito
    Engine e2; e2.prepare (SR, 2);
    setLines (e2, "4s 2s", "a");
    auto r2 = run (e2, p, in, 128);
    double err2 = 0.0;
    for (long i = 0; i < (long) in.size(); ++i) err2 = std::max (err2, (double) std::abs (r2.out[0][(size_t) i] - in[(size_t) i]));
    std::printf ("  riga di sole s: scarto dall'ingresso %.1e\n", err2);
    CHECK (err2 == 0.0, "sole s");
}

static void testStepTimes()
{
    std::printf ("times dei steps, anche con rampa di tempo\n");
    for (int block : { 512, 1, 333 })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "3 3s 2t 1/2", "a e i");
        Params p = base();
        auto bpmAt = [] (long s) { return 120.0 - 60.0 * std::min (1.0, s / (4.0 * SR)); };
        auto r = run (e, p, std::vector<float> (5 * 48000, 0.0f), block, 120.0, bpmAt);
        std::vector<long> want;
        double ppq = 0.0, bnd = 0.0;
        const double lens[4] = { 0.75, 0.75, 2.0 / 3.0 / 4.0 * 2.0, 0.125 };
        int k = 0;
        for (long s = 0; s < 5 * 48000; s += block)
        {
            const int n = (int) std::min<long> (block, 5 * 48000 - s);
            const double bpm = bpmAt (s), dq = bpm / (60.0 * SR);
            for (int i = 0; i < n; ++i)
            {
                const double q = ppq + i * dq;
                while (q + 1e-9 >= bnd) { want.push_back (s + i); bnd += lens[k]; k = (k + 1) % 4; }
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

static void testPhasing()
{
    std::printf ("sfasamento: 3 tempi contro 2 vocali\n");
    Engine e; e.prepare (SR, 2);
    setLines (e, "4 4 4", "a i");
    Params p = base();
    const long L = 24000;
    auto r = run (e, p, std::vector<float> (6 * L, 0.0f), 128);
    std::string seq;
    for (int k = 0; k < 6; ++k)
    {
        const double f1 = r.f1[(size_t) (k * L + 20000)];
        seq += std::abs (f1 - filterFormants (0, 0.0, 50.0, SR).hz[0]) < 0.01 ? 'a' : std::abs (f1 - filterFormants (2, 0.0, 50.0, SR).hz[0]) < 0.01 ? 'i' : '?';
    }
    std::printf ("  sequenza sentita: %s (attesa aiaiai)\n", seq.c_str());
    CHECK (seq == "aiaiai", "sfasamento %s", seq.c_str());
}

static void testStability()
{
    std::printf ("stabilita' a ogni nettezza, voce e frequenza di campionamento\n");
    long bad = 0; double mx = 0.0; int trials = 0;
    for (double sr : { 22050.0, 44100.0, 48000.0, 96000.0, 192000.0 })
        for (double n : { 0.0, 25.0, 50.0, 75.0, 100.0 })
            for (double voce : { -100.0, -50.0, 0.0, 50.0, 100.0 })
            {
                Engine e; e.prepare (sr, 2);
                setLines (e, "1/2 1 1t", "~a ~e i ~o u ~i a");
                Params p = base(); p.nettezza = n; p.voce = voce; p.compensate = true; p.glide = 0.3;
                const auto in = noise (12000, 77u + (unsigned) trials, 1.0);
                auto r = run (e, p, in, 1 + 61 * (trials % 9), 160.0, nullptr, true, nullptr, sr);
                for (float v : r.out[0]) { if (! std::isfinite (v)) ++bad; mx = std::max (mx, (double) std::abs (v)); }
                ++trials;
            }
    std::printf ("  %d prove su rumore a piena scala con compensazione: valori non finiti %ld, ampiezza massima %.2f\n", trials, bad, mx);
    CHECK (bad == 0 && mx <= 1.0, "stabilita': ampiezza %.3f", mx);
}

static void testCompensation()
{
    std::printf ("compensazione: livello su rumore rosa rispetto all'originale\n");
    const auto in = pink (96000, 5u, 0.25);
    const double rin = rms (in, 24000, 96000);
    double worst = 0.0;
    for (double n : { 0.0, 50.0, 100.0 })
    {
        std::printf ("  nettezza %3.0f:", n);
        for (int vv = 0; vv < numVowels; ++vv)
        {
            Engine e; e.prepare (SR, 2);
            const char line[2] = { vowelName (vv), 0 };
            setLines (e, "4", line);
            Params p = base(); p.compensate = true; p.nettezza = n;
            auto r = run (e, p, in, 512);
            const double d = dB (rms (r.out[0], 24000, 96000) / rin);
            // guadagno che servirebbe senza tetto (stessa formula di compensationGain)
            const auto fs = vowelFormants (vv, 0.0, n, SR);
            double rr = 0.0;
            for (int i = 0; i < numFormants; ++i) rr += fs.gain[(size_t) i] * fs.gain[(size_t) i] * (PI / 2.0) * fs.bw[(size_t) i] / fs.hz[(size_t) i];
            rr /= std::log (1000.0);
            const double need = compTrimDb - 10.0 * std::log10 (rr);
            const double missing = std::max (0.0, need - maxCompDb);   // dB che il tetto non concede
            worst = std::max (worst, std::abs (d + missing));
            std::printf ("  %c %+.1f dB (guadagno %+.1f, servirebbe %+.1f)", vowelName (vv), d, dB (e.lastComp()), need);
        }
        std::printf ("\n");
    }
    std::printf ("  scarto massimo dall'originale, tolto quanto nega il tetto di +%.0f dB: %.1f dB\n", maxCompDb, worst);
    CHECK (worst < 1.5, "compensazione %.1f dB", worst);
    // solo per informazione: su un dente di sega lo spettro scende piu' in fretta del rosa
    const auto sw = saw (96000, 110.0, 0.3);
    const double rs = rms (sw, 24000, 96000);
    std::printf ("  dente di sega a 110 Hz, nettezza 50:");
    for (int vv = 0; vv < numVowels; ++vv)
    {
        Engine e; e.prepare (SR, 2);
        const char line[2] = { vowelName (vv), 0 };
        setLines (e, "4", line);
        Params p = base(); p.compensate = true;
        auto r = run (e, p, sw, 512);
        std::printf ("  %c %+.1f dB", vowelName (vv), dB (rms (r.out[0], 24000, 96000) / rs));
    }
    std::printf ("\n");
}

static void testStart()
{
    std::printf ("Avvio\n");
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "a o");
        Params p = base(); p.run = false;
        const auto in = saw (48000, 110.0, 0.4);
        auto r = run (e, p, in, 512);
        double err = 0.0;
        const long fade = (long) std::lround (runFadeMs / 1000.0 * SR);
        for (long i = fade; i < 48000; ++i) err = std::max (err, (double) std::abs (r.out[0][(size_t) i] - in[(size_t) i]));
        std::printf ("  Avvio spento: dopo %ld campioni scarto dall'ingresso %.1e\n", fade, err);
        CHECK (err == 0.0, "pulito");
    }
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "a o");
        Params p = base(); p.run = true;
        const auto in = saw (48000, 110.0, 0.4);
        auto r = runFine (e, p, in);
        // acceso, poi spento a 24000: rampa lineare di 10 ms
        Engine e2; e2.prepare (SR, 2); setLines (e2, "4", "a o");
        auto r2 = run (e2, p, in, 1, 120.0, nullptr, true, [] (long s, Params& pp) { pp.run = s < 24000; });
        const double w5 = r2.w[(size_t) (24000 + 240)], w10 = r2.w[(size_t) (24000 + 480)];
        std::printf ("  spento a meta': peso dopo 5 ms %.3f, dopo 10 ms %.3f\n", w5, w10);
        CHECK (std::abs (w5 - 0.5) < 0.01 && w10 == 0.0, "rampa di spegnimento");
        (void) r;
    }
    struct Q { StartQuant q; bool ref; long want; const char* name; };
    for (const Q c : { Q { StartQuant::sixteenth, true, 12000, "1/16, riferimento avvio" },
                       Q { StartQuant::none, true, 10000, "nessuna, riferimento avvio" },
                       Q { StartQuant::bar, true, 96000, "1 battuta, riferimento avvio" },
                       Q { StartQuant::sixteenth, false, 24000, "1/16, riferimento brano" } })
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, c.ref ? "4" : "4 4", "a o");
        Params p = base(); p.run = false; p.refStart = c.ref; p.startQuant = c.q;
        auto r = run (e, p, std::vector<float> (120000, 0.0f), 500, 120.0, nullptr, true,
                      [] (long s, Params& pp) { if (s >= 10000) pp.run = true; });
        // con riferimento brano il primo passo intero e' all'inizio del passo dopo (24000)
        long first = -1;
        for (long s : r.steps) if (s >= 10000) { first = s; break; }
        std::printf ("  accensione a 10000, %s: primo passo a %ld (atteso %ld)\n", c.name, first, c.want);
        CHECK (first == c.want, "%s", c.name);
    }
}

static void testMono()
{
    std::printf ("mono\n");
    Engine e; e.prepare (SR, 1);
    setLines (e, "2", "a e i o u");
    Params p = base(); p.compensate = true;
    const auto in = saw (24000, 110.0, 0.4);
    auto r = run (e, p, in, 256, 120.0, nullptr, true, nullptr, SR, 1);
    bool ok = true;
    for (float v : r.out[0]) if (! std::isfinite (v)) ok = false;
    std::printf ("  un canale: %s, livello %.3f\n", ok ? "ok" : "valori non finiti", rms (r.out[0], 0, 24000));
    CHECK (ok, "mono");
}

static void testStress()
{
    std::printf ("stress\n");
    unsigned s = 99u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; };
    const char* tl[] = { "4 2t 2t 2t 4s", "1/8 1/8 64", "3 1s 2t 1/2", "16", "1s 1" };
    const char* vl[] = { "a o i ~u e", "~a~e~i~o~u", "u", "i~a", "a e" };
    long bad = 0; double mx = 0.0;
    for (int trial = 0; trial < 80; ++trial)
    {
        const double sr = rnd() < 0.5 ? 44100.0 : 96000.0;
        Engine e; e.prepare (sr, 2);
        setLines (e, tl[(int) (rnd() * 5)], vl[(int) (rnd() * 5)]);
        Params p = base();
        p.voce = -100 + 200 * rnd(); p.nettezza = 100 * rnd(); p.glide = rnd(); p.mix = rnd();
        p.outGain = 0.25 + 2 * rnd(); p.compensate = rnd() < 0.7; p.refStart = rnd() < 0.3; p.run = rnd() < 0.9;
        p.startQuant = (StartQuant) (int) (rnd() * 3);
        const auto in = noise (30000, 3u + (unsigned) trial, 0.8);
        auto r = run (e, p, in, 1 + (int) (rnd() * 2048), 40 + 200 * rnd(), nullptr, rnd() < 0.8,
                      [&] (long, Params& pp)
                      {
                          if (rnd() < 0.05) { pp.voce = -100 + 200 * rnd(); pp.nettezza = 100 * rnd(); }
                          if (rnd() < 0.02) pp.run = ! pp.run;
                          if (rnd() < 0.03) setLines (e, tl[(int) (rnd() * 5)], vl[(int) (rnd() * 5)]);
                          if (rnd() < 0.01) e.reset();
                      }, sr);
        for (float v : r.out[0]) { if (! std::isfinite (v)) ++bad; mx = std::max (mx, (double) std::abs (v)); }
    }
    std::printf ("  80 prove con righe e parametri che cambiano: valori non finiti %ld, ampiezza massima %.2f\n", bad, mx);
    CHECK (bad == 0 && mx <= 1.0, "stress: ampiezza %.3f", mx);
}

// Sicurezza: tetto della compensazione a +12 dB e limitatore finale che non supera 0 dBFS.
static void testSafety()
{
    std::printf ("sicurezza: tetto della compensazione e limitatore finale\n");
    // tetto: per ogni vocale, nettezza e voce la compensazione resta entro +12 dB
    double worstComp = 0.0;
    for (int vv = 0; vv < numVowels; ++vv)
        for (double n : { 0.0, 50.0, 75.0, 100.0 })
            for (double voce : { -100.0, 0.0, 100.0 })
                worstComp = std::max (worstComp, 20.0 * std::log10 (compensationGain (vowelFormants (vv, voce, n, SR))));
    std::printf ("  compensazione massima %.2f dB (tetto %.0f dB)\n", worstComp, maxCompDb);
    CHECK (worstComp <= maxCompDb + 1e-9, "compensazione oltre il tetto: %.2f dB", worstComp);

    // caso peggiore: seno puro sulla F1 della u, nettezza 100, compensazione accesa, volume +12 dB
    double worstPeak = 0.0, minG = 1.0;
    for (double f : { 250.0, 330.0, 600.0, 750.0, 1700.0 })
        for (double amp : { 0.25, 0.5, 1.0 })
        {
            Engine e; e.prepare (SR, 2);
            setLines (e, "16", "u a i o e");
            Params p = base(); p.compensate = true; p.nettezza = 100.0; p.outGain = std::pow (10.0, 12.0 / 20.0);
            std::vector<float> in (48000);
            for (size_t i = 0; i < in.size(); ++i) in[i] = (float) (amp * std::sin (2.0 * PI * f * (double) i / SR));
            auto r = run (e, p, in, 512);
            for (int c = 0; c < 2; ++c) for (float v : r.out[c]) worstPeak = std::max (worstPeak, (double) std::abs (v));
            minG = std::min (minG, e.limiterMinGain());
        }
    std::printf ("  caso peggiore (seno sulla formante, nettezza 100, compensazione, volume +12 dB): picco %.4f, riduzione massima del limitatore %.1f dB\n",
                 worstPeak, 20.0 * std::log10 (minG));
    CHECK (worstPeak <= 1.0, "picco %.4f oltre 0 dBFS", worstPeak);

    // trasparenza: con picchi sotto -1 dBFS il limitatore non tocca niente
    {
        Engine e; e.prepare (SR, 2);
        setLines (e, "4", "a");
        Params p = base(); p.mix = 0.0;   // uscita = ingresso per il volume: confronto esatto
        const auto in = noise (48000, 5u, 0.8);   // picchi fino a 0,8 (circa -1,9 dBFS)
        double pk = 0.0; for (float v : in) pk = std::max (pk, (double) std::abs (v));
        auto r = run (e, p, in, 333);
        double diff = 0.0; for (size_t i = 0; i < in.size(); ++i) diff = std::max (diff, (double) std::abs (r.out[0][i] - in[i]));
        std::printf ("  sotto la soglia (picco %.3f): scarto dall'ingresso %.2e, guadagno minimo %.6f\n", pk, diff, e.limiterMinGain());
        CHECK (diff == 0.0 && e.limiterMinGain() == 1.0, "limitatore non trasparente sotto la soglia");
    }
}

int main()
{
    testParsers();
    testFormantPeaks();
    testVoice();
    testClarity();
    testGlides();
    testNoClicks();
    testRests();
    testStepTimes();
    testPhasing();
    testStability();
    testCompensation();
    testStart();
    testMono();
    testStress();
    testSafety();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
