// Test numerici del motore di Eco. Uscita: 0 se tutti i test passano.

#include "../src/Engine.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

using namespace eco;

static int failures = 0;
#define CHECK(cond, ...)                                                   \
    do { if (! (cond)) { ++failures; std::printf ("  FALLITO %s:%d: ", __FILE__, __LINE__); \
         std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static double SR = 48000.0;
constexpr double PI = 3.141592653589793;

static double db (double g) { return 20.0 * std::log10 (std::max (1e-300, g)); }

struct Host
{
    double bpm = 120.0;
    double ppq0 = 0.0;
    std::function<double (long)> bpmAt;   // BPM per blocco
    std::function<bool (long)> playingAt;
};

// Elabora un segnale mono duplicato su due canali; restituisce il canale 0.
// beforeBlock puo' cambiare i parametri; afterSample (solo con blocchi da 1) guarda il motore.
static std::vector<float> run (Engine& e, Params& p, const std::vector<float>& in, int block,
                               const Host& h = {}, std::function<void (long, Params&)> beforeBlock = nullptr)
{
    std::vector<float> a = in, b = in;
    double ppq = h.ppq0;
    for (long start = 0; start < (long) in.size(); start += block)
    {
        const int n = (int) std::min<long> (block, (long) in.size() - start);
        if (beforeBlock) beforeBlock (start, p);
        Transport t;
        t.bpm = h.bpmAt ? h.bpmAt (start) : h.bpm;
        t.playing = h.playingAt ? h.playingAt (start) : true;
        t.hasPpq = true;
        t.ppq = ppq;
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

static double rms (const std::vector<float>& v, long a, long b)
{
    double s = 0.0;
    for (long i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
    return std::sqrt (s / std::max (1L, b - a));
}

static double peakAbs (const std::vector<float>& v, long a, long b)
{
    double m = 0.0;
    for (long i = a; i < b; ++i) m = std::max (m, (double) std::abs (v[(size_t) i]));
    return m;
}

// Ampiezza della componente a hz nel tratto [a, a+len) (len = numero intero di periodi).
static double toneAmp (const std::vector<float>& v, long a, long len, double hz)
{
    double re = 0.0, im = 0.0;
    for (long i = 0; i < len; ++i)
    {
        const double ph = 2.0 * PI * hz * (double) i / SR;
        re += v[(size_t) (a + i)] * std::cos (ph);
        im += v[(size_t) (a + i)] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / (double) len;
}

static void fft (std::vector<std::complex<double>>& x)
{
    const size_t n = x.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (x[i], x[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * PI / (double) len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = x[i + k], t = w * x[i + k + len / 2];
                x[i + k] = u + t;
                x[i + k + len / 2] = u - t;
                w *= wl;
            }
        }
    }
}

// Baricentro spettrale (Hz) del tratto [a, a+4096).
static double centroid (const std::vector<float>& v, long a)
{
    const size_t n = 4096;
    std::vector<std::complex<double>> x (n);
    for (size_t i = 0; i < n; ++i) x[i] = v[(size_t) a + i];
    fft (x);
    double num = 0.0, den = 0.0;
    for (size_t k = 1; k < n / 2; ++k)
    {
        const double m = std::norm (x[k]);
        num += m * (double) k * SR / (double) n;
        den += m;
    }
    return num / std::max (1e-300, den);
}

// Parametri puliti: tempo in ms, testina 1, niente retroazione, niente colore, solo eco.
static Params clean()
{
    Params p;
    p.mode = TimeMode::ms;
    p.timeMs = 100.0;
    p.heads[0] = true; p.heads[1] = false; p.heads[2] = false;
    p.feedback = 0.0;
    p.wow = 0.0;
    p.randomness = 0.0;
    p.saturation = 0.0;
    p.toneHz = toneOpenHz;
    p.mix = 1.0;
    p.outGain = 1.0;
    p.run = true;
    p.startQuant = StartQuant::none;
    p.refStart = false;
    return p;
}

static Engine* makeEngine (double sr = SR)
{
    auto* e = new Engine();
    e->prepare (sr, 2);
    return e;
}

static std::vector<float> impulse (long n, long at, float amp)
{
    std::vector<float> v ((size_t) n, 0.0f);
    v[(size_t) at] = amp;
    return v;
}

// ------------------------------------------------------------------ 1. ritardi esatti

static void testDelays()
{
    std::printf ("ritardi delle testine\n");
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.heads[1] = p.heads[2] = true;
        const auto y = run (e, p, impulse (20000, 0, 0.5f), 512);
        const long at[3] = { 4800, 9600, 14400 };
        for (int k = 0; k < 3; ++k)
            CHECK (std::abs (y[(size_t) at[k]] - 0.5f) < 1e-6, "testina %d a 100 ms: %g al campione %ld", k + 1, y[(size_t) at[k]], at[k]);
        double other = 0.0;
        for (long i = 0; i < 20000; ++i)
            if (i != at[0] && i != at[1] && i != at[2]) other = std::max (other, (double) std::abs (y[(size_t) i]));
        CHECK (other < 1e-7, "altri campioni non nulli: %g", other);
        std::printf ("  ms 100: picchi a 4800, 9600, 14400 campioni (100, 200, 300 ms), resto %.1e\n", other);
        delete &e;
    }
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.mode = TimeMode::sixteenths;
        p.time16 = 3.0;
        p.heads[1] = p.heads[2] = true;
        Host h; h.bpm = 120.0;
        const auto y = run (e, p, impulse (60000, 0, 0.5f), 333, h);
        const long at[3] = { 18000, 36000, 54000 };
        for (int k = 0; k < 3; ++k)
            CHECK (std::abs (y[(size_t) at[k]] - 0.5f) < 1e-6, "3/16 a 120 BPM, testina %d: %g", k + 1, y[(size_t) at[k]]);
        std::printf ("  3/16 a 120 BPM: picchi a 18000, 36000, 54000 (3/16, 6/16, 9/16) = %.6f %.6f %.6f\n",
                     y[18000], y[36000], y[54000]);
        delete &e;
    }
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.mode = TimeMode::sixteenths;
        p.time16 = 4.0 / 3.0;   // 2t
        p.heads[1] = p.heads[2] = true;
        Host h; h.bpm = 100.0;   // 1/16 = 7200 campioni
        const auto y = run (e, p, impulse (40000, 0, 0.5f), 256, h);
        const long at[3] = { 9600, 19200, 28800 };
        for (int k = 0; k < 3; ++k)
            CHECK (std::abs (y[(size_t) at[k]] - 0.5f) < 1e-6, "2t a 100 BPM, testina %d: %g", k + 1, y[(size_t) at[k]]);
        std::printf ("  1⅓/16 (2t) a 100 BPM: picchi a 9600, 19200, 28800 = %.6f %.6f %.6f\n", y[9600], y[19200], y[28800]);
        delete &e;
    }
    {
        const double old = SR; SR = 44100.0;
        Engine& e = *makeEngine (SR);
        Params p = clean();
        p.timeMs = 50.0;
        p.heads[2] = true;
        const auto y = run (e, p, impulse (10000, 0, 0.5f), 100);
        CHECK (std::abs (y[2205] - 0.5f) < 1e-6 && std::abs (y[6615] - 0.5f) < 1e-6, "44,1 kHz 50 ms: %g %g", y[2205], y[6615]);
        std::printf ("  44,1 kHz, 50 ms, testine 1+3: picchi a 2205 e 6615 = %.6f %.6f\n", y[2205], y[6615]);
        delete &e;
        SR = old;
    }
}

// ------------------------------------------------------------------ 2. rampa di tempo

static double maxSecondDiff (const std::vector<float>& y, long a, long b)
{
    double m = 0.0;
    for (long i = a + 1; i < b - 1; ++i)
        m = std::max (m, std::abs ((double) y[(size_t) i + 1] - 2.0 * y[(size_t) i] + y[(size_t) i - 1]));
    return m;
}

static double maxThirdDiff (const std::vector<float>& y, long a, long b)
{
    double m = 0.0;
    for (long i = a + 2; i < b - 1; ++i)
        m = std::max (m, std::abs ((double) y[(size_t) i + 1] - 3.0 * y[(size_t) i] + 3.0 * y[(size_t) i - 1] - y[(size_t) i - 2]));
    return m;
}

static void testTempoRamp()
{
    std::printf ("rampa di tempo\n");
    Engine* last = nullptr;
    double steady = 0.0;
    for (int dir = 0; dir < 2; ++dir)
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.mode = TimeMode::sixteenths;
        p.time16 = 4.0;
        Host h;
        const double b0 = dir == 0 ? 120.0 : 96.0, b1 = dir == 0 ? 96.0 : 120.0;
        const long total = (long) (12.0 * SR);
        // fermo per 3 s, rampa in 4 s (il tempo dell'host cambia a ogni blocco da 256), poi fermo
        h.bpmAt = [=] (long s)
        {
            const double t = (double) s / SR;
            if (t < 3.0) return b0;
            if (t < 7.0) return b0 + (b1 - b0) * (t - 3.0) / 4.0;
            return b1;
        };
        const auto y = run (e, p, sine (total, 220.0, 0.5), 256, h);
        const double s3 = maxThirdDiff (y, (long) (1.5 * SR), (long) (3.0 * SR));
        const double r3 = maxThirdDiff (y, (long) (3.0 * SR), (long) (8.0 * SR));
        const double s2 = maxSecondDiff (y, (long) (1.5 * SR), (long) (3.0 * SR));
        const double r2 = maxSecondDiff (y, (long) (3.0 * SR), (long) (8.0 * SR));
        // Il nastro scorre: il tempo T = 60/BPM cambia al massimo di 60/BPM^2 * 6 BPM/s = 0,039 s/s,
        // cioe' l'altezza si sposta al massimo del 3,9%. Senza scalini le derivate crescono al massimo
        // di (1 + 0,039)^2 e ^3; uno scalino di ritardo a ogni blocco le moltiplicherebbe per decine.
        const double slope = 60.0 / (96.0 * 96.0) * 6.0;
        const double lim2 = std::pow (1.0 + slope, 2.0) * 1.01, lim3 = std::pow (1.0 + slope, 3.0) * 1.01;
        std::printf ("  %.0f -> %.0f BPM: derivata seconda in rampa / da fermo %.4f (limite %.4f), derivata terza %.4f (limite %.4f)\n",
                     b0, b1, r2 / s2, lim2, r3 / s3, lim3);
        CHECK (r3 / s3 < lim3, "scalini durante la rampa: derivata terza %.4f", r3 / s3);
        CHECK (r2 / s2 < lim2, "scalini durante la rampa: derivata seconda %.4f", r2 / s2);
        const double expect = b1 == 96.0 ? 0.625 * SR : 0.5 * SR;
        std::printf ("  dopo la rampa: tempo %.6f campioni, atteso %.0f\n", e.currentTimeSamples(), expect);
        CHECK (std::abs (e.currentTimeSamples() - expect) < 1e-6, "tempo finale %g", e.currentTimeSamples());
        steady = s2;
        delete last;
        last = &e;
    }
    delete last;

    // Salto oltre il 25% (3/16 -> 8/16): dissolvenza incrociata, nessun valore anomalo.
    Engine& e2 = *makeEngine();
    Params p2 = clean();
    p2.mode = TimeMode::sixteenths;
    p2.time16 = 3.0;
    Host h2;
    const auto y2 = run (e2, p2, sine ((long) (4.0 * SR), 220.0, 0.5), 256, h2,
                         [] (long s, Params& pp) { if (s >= (long) (2.0 * SR)) pp.time16 = 8.0; });
    const double jump = maxSecondDiff (y2, (long) (2.0 * SR) - 10, (long) (2.2 * SR));
    std::printf ("  salto 3/16 -> 8/16: derivata seconda massima %.3e (fermo %.3e), tempo dopo %.1f campioni\n",
                 jump, steady, e2.currentTimeSamples());
    CHECK (jump < 2.0 * steady, "salto con click: %g", jump);
    CHECK (std::abs (e2.currentTimeSamples() - 48000.0) < 1e-9, "tempo dopo il salto %g", e2.currentTimeSamples());
    delete &e2;
}

// ------------------------------------------------------------------ 3. retroazione

static double hpMag (double hz)
{
    const double R = hpCoefficient (SR), w = 2.0 * PI * hz / SR;
    const std::complex<double> z = std::polar (1.0, -w);
    return std::abs (R * (1.0 - z) / (1.0 - R * z));
}

static void testFeedback()
{
    std::printf ("retroazione sotto il 100%%\n");
    Engine& e = *makeEngine();
    Params p = clean();
    p.timeMs = 200.0;
    p.feedback = 0.5;
    std::vector<float> x ((size_t) (2.0 * SR), 0.0f);
    for (long i = 0; i < 1920; ++i) x[(size_t) i] = (float) (0.5 * std::sin (2.0 * PI * 1000.0 * i / SR));
    const auto y = run (e, p, x, 512);
    const double expectRatio = 0.5 * hpMag (1000.0);
    double prev = 0.0;
    for (int k = 1; k <= 7; ++k)
    {
        const double r = rms (y, k * 9600L + 240, k * 9600L + 1680);
        if (k == 1)
        {
            CHECK (std::abs (db (r) - db (0.5 / std::sqrt (2.0))) < 0.01, "prima eco %g", r);
            std::printf ("  eco 1: %.3f dB (attesa %.3f dB)\n", db (r), db (0.5 / std::sqrt (2.0)));
        }
        else
        {
            const double got = db (r / prev), want = db (expectRatio);
            if (k <= 4) std::printf ("  eco %d / eco %d: %.4f dB (atteso %.4f dB)\n", k, k - 1, got, want);
            CHECK (std::abs (got - want) < 0.02, "eco %d: %.4f dB invece di %.4f", k, got, want);
        }
        prev = r;
    }

    // Combinazioni di testine: livelli delle ripetizioni ai multipli del Tempo (tabella del manuale).
    {
        const int combos[4][3] = { { 1, 0, 1 }, { 1, 1, 0 }, { 0, 1, 1 }, { 1, 1, 1 } };
        const char* names[4] = { "1+3", "1+2", "2+3", "1+2+3" };
        for (int c = 0; c < 4; ++c)
        {
            Engine& ec = *makeEngine();
            Params pc = clean();
            pc.feedback = 0.5;
            for (int k = 0; k < 3; ++k) pc.heads[k] = combos[c][k] != 0;
            const auto yc = run (ec, pc, impulse (6 * 4800 + 10, 0, 0.5f), 512);
            // atteso senza filtri: y(t) = somma delle testine di r(t - kT), r = x + 0,5 * media
            std::vector<int> hs;
            for (int k = 0; k < 3; ++k) if (combos[c][k]) hs.push_back (k + 1);
            double r[7] = { 1, 0, 0, 0, 0, 0, 0 };
            double worst = 0.0;
            std::printf ("  testine %s al 50%%, ripetizioni a 1..6 Tempi:", names[c]);
            for (int t = 1; t <= 6; ++t)
            {
                double sum = 0.0;
                for (int h : hs) if (t - h >= 0) sum += r[t - h];
                r[t] = 0.5 * sum / (double) hs.size();
                const double got = yc[(size_t) t * 4800] / 0.5;
                if (sum > 0.0)
                {
                    worst = std::max (worst, std::abs (db (std::abs (got)) - db (sum)));
                    std::printf (" %.1f", db (std::abs (got)));
                }
                else
                {
                    worst = std::max (worst, std::abs (got) > 1e-3 ? 99.0 : 0.0);
                    std::printf (" .");
                }
            }
            std::printf (" dB (scarto massimo dal calcolo %.3f dB)\n", worst);
            CHECK (worst < 0.25, "combinazione %s: scarto %.3f dB", names[c], worst);
            delete &ec;
        }
    }

    // Tre testine al 99%: il ritorno e' diviso per tre, quindi si spegne.
    Engine& e2 = *makeEngine();
    Params p2 = clean();
    p2.heads[1] = p2.heads[2] = true;
    p2.timeMs = 200.0;
    p2.feedback = 0.99;
    p2.toneHz = 6000.0;
    std::vector<float> x2 ((size_t) (60.0 * SR), 0.0f);
    for (long i = 0; i < 4800; ++i) x2[(size_t) i] = (float) (0.5 * std::sin (2.0 * PI * 500.0 * i / SR));
    const auto y2 = run (e2, p2, x2, 512);
    double last = 1e9;
    bool down = true;
    std::printf ("  tre testine al 99%%, livello ogni 10 s:");
    for (int w = 0; w < 6; ++w)
    {
        const double r = rms (y2, (long) (w * 10.0 * SR) + 20000, (long) ((w + 1) * 10.0 * SR));
        std::printf (" %.1f", db (r));
        if (r >= last) down = false;
        last = r;
    }
    std::printf (" dB\n");
    CHECK (down, "con tre testine al 99%% il livello non scende sempre");
    delete &e; delete &e2;
}

static void testSelfOscillation()
{
    std::printf ("retroazione sopra il 100%%\n");
    struct Case { const char* name; double sat, tone; bool all; };
    const Case cases[] = { { "120%, saturazione 25%, tono 4 kHz, testina 1", 0.25, 4000.0, false },
                           { "120%, senza saturazione, tono aperto, testina 1", 0.0, toneOpenHz, false },
                           { "120%, saturazione 100%, tono 1 kHz, tre testine", 1.0, 1000.0, true } };
    for (const auto& c : cases)
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.timeMs = 100.0;
        p.feedback = 1.2;
        p.saturation = c.sat;
        p.toneHz = c.tone;
        if (c.all) p.heads[1] = p.heads[2] = true;
        p.mix = 0.5;
        const long total = (long) (60.0 * SR);
        std::vector<float> x ((size_t) total, 0.0f);
        for (long i = 0; i < 2400; ++i) x[(size_t) i] = (float) (0.3 * std::sin (2.0 * PI * 300.0 * i / SR));
        const auto y = run (e, p, x, 512, {}, [] (long s, Params& pp) { if (s >= (long) (40.0 * SR)) pp.feedback = 0.6; });
        const double r1 = rms (y, (long) (20.0 * SR), (long) (30.0 * SR));
        const double r2 = rms (y, (long) (30.0 * SR), (long) (40.0 * SR));
        const double pk = peakAbs (y, 0, total);
        const double tail = rms (y, (long) (59.0 * SR), total);
        std::printf ("  %s: 20-30 s %.2f dB, 30-40 s %.2f dB, picco nastro %.4f, picco uscita %.4f, dopo il calo a 60%% %.1f dB\n",
                     c.name, db (r1), db (r2), e.tapePeak(), pk, db (tail));
        CHECK (e.tapePeak() <= 1.0 + 1e-9, "nastro oltre 0 dBFS: %g", e.tapePeak());
        CHECK (pk <= 1.0, "uscita oltre 0 dBFS: %g", pk);
        CHECK (db (r2) > -24.0, "l'autooscillazione non si sostiene: %g dB", db (r2));
        CHECK (std::abs (db (r2) - db (r1)) < 1.0, "livello non stabile: %g -> %g dB", db (r1), db (r2));
        CHECK (db (tail) < -100.0, "non si calma: %g dB", db (tail));
        delete &e;
    }
}

// ------------------------------------------------------------------ 4. wow e flutter

static std::vector<double> instFreqDev (const std::vector<float>& y, long a, long b, double f0)
{
    std::vector<double> crossings;
    for (long i = a; i < b - 1; ++i)
        if (y[(size_t) i] <= 0.0f && y[(size_t) i + 1] > 0.0f)
            crossings.push_back ((double) i + (double) y[(size_t) i] / ((double) y[(size_t) i] - (double) y[(size_t) i + 1]));
    std::vector<double> dev;
    for (size_t k = 1; k < crossings.size(); ++k)
        dev.push_back (SR / (crossings[k] - crossings[k - 1]) / f0 - 1.0);
    return dev;
}

static void testWow()
{
    std::printf ("wow e flutter\n");
    double peakDet = 0.0;
    std::vector<float> det;
    for (double depth : { 1.0, 0.5, 0.2 })
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.timeMs = 300.0;
        p.wow = depth;
        const auto y = run (e, p, sine ((long) (12.0 * SR), 1000.0, 0.5), 512);
        const auto dev = instFreqDev (y, (long) (1.0 * SR), (long) (11.0 * SR), 1000.0);
        double pk = 0.0;
        for (double d : dev) pk = std::max (pk, std::abs (d));
        const double want = depth * (wowMax + flutterMax);
        std::printf ("  profondità %.0f%%: deviazione di altezza massima %.4f%% (attesa %.4f%%, %.2f cent)\n",
                     depth * 100.0, pk * 100.0, want * 100.0, 1200.0 * std::log2 (1.0 + want));
        CHECK (std::abs (pk - want) < 0.03 * want, "profondità %g: %g invece di %g", depth, pk, want);
        if (depth == 1.0) { peakDet = pk; det = y; }
        delete &e;
    }
    // Solo flutter visibile a breve termine: con profondita' 100% il ritardo si muove al massimo
    // di aw + af campioni.
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.timeMs = 300.0;
        p.wow = 1.0;
        double mx = 0.0;
        run (e, p, std::vector<float> ((size_t) (6.0 * SR), 0.0f), 64, {}, [&] (long, Params&) { mx = std::max (mx, std::abs (e.modulationSamples())); });
        const double want = (wowMax / (2.0 * PI * wowHz) + flutterMax / (2.0 * PI * flutterHz)) * SR;
        std::printf ("  escursione del ritardo al 100%%: %.2f campioni = %.3f ms (massimo teorico %.3f ms)\n", mx, mx / SR * 1000.0, want / SR * 1000.0);
        CHECK (mx <= want + 1e-9 && mx > 0.98 * want, "escursione %g, teorica %g", mx, want);
        delete &e;
    }
    // Casualita' 100%: deviazione entro lo stesso limite, risultato ripetibile.
    {
        std::vector<float> y1, y2;
        for (int rep = 0; rep < 2; ++rep)
        {
            Engine& e = *makeEngine();
            Params p = clean();
            p.timeMs = 300.0;
            p.wow = 1.0;
            p.randomness = 1.0;
            (rep == 0 ? y1 : y2) = run (e, p, sine ((long) (12.0 * SR), 1000.0, 0.5), 512);
            delete &e;
        }
        const auto dev = instFreqDev (y1, (long) (1.0 * SR), (long) (11.0 * SR), 1000.0);
        double pk = 0.0, s2 = 0.0;
        for (double d : dev) { pk = std::max (pk, std::abs (d)); s2 += d * d; }
        const double want = wowMax + flutterMax;
        bool same = y1 == y2;
        double diff = 0.0;
        for (size_t i = 0; i < y1.size(); ++i) diff = std::max (diff, (double) std::abs (y1[i] - det[i]));
        std::printf ("  casualità 100%%: deviazione massima %.4f%% (limite %.4f%%), media quadratica %.4f%%, due prove identiche: %s, diversa dalla sinusoide: %.3f\n",
                     pk * 100.0, want * 100.0, std::sqrt (s2 / (double) dev.size()) * 100.0, same ? "sì" : "no", diff);
        CHECK (pk <= want * 1.02, "casualità oltre il limite: %g", pk);
        CHECK (pk > 0.1 * want, "casualità senza effetto: %g", pk);
        CHECK (same, "casualità non ripetibile");
        CHECK (diff > 0.01, "casualità uguale alla sinusoide");
    }
    (void) peakDet;
}

// ------------------------------------------------------------------ 5. saturazione

static double fourierSat (double A, double drive, int k)
{
    const int N = 1 << 16;
    double s = 0.0;
    for (int i = 0; i < N; ++i)
    {
        const double th = 2.0 * PI * (i + 0.5) / N;
        s += saturate (A * std::sin (th), drive) * std::sin (k * th);
    }
    return std::abs (2.0 * s / N);
}

static void testSaturation()
{
    std::printf ("saturazione\n");
    for (double sat : { 0.0, 0.25, 0.5, 1.0 })
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.saturation = sat;
        const auto y = run (e, p, sine ((long) (0.4 * SR), 1000.0, 0.5), 480);
        const long a = 4800 + 2400, len = 9600;   // 200 periodi
        const double h1 = toneAmp (y, a, len, 1000.0), h2 = toneAmp (y, a, len, 2000.0);
        const double h3 = toneAmp (y, a, len, 3000.0), h5 = toneAmp (y, a, len, 5000.0);
        const double drive = sat * satMaxDrive;
        const double w1 = fourierSat (0.5, drive, 1), w3 = fourierSat (0.5, drive, 3), w5 = fourierSat (0.5, drive, 5);
        std::printf ("  %3.0f%%: armonica 3 %.2f dB (attesa %.2f), armonica 5 %.2f dB (attesa %.2f), armonica 2 %.1f dB\n",
                     sat * 100.0, db (h3 / h1), db (w3 / w1), db (h5 / h1), db (w5 / w1), db (h2 / h1));
        CHECK (std::abs (db (h1) - db (w1)) < 0.01, "fondamentale %g invece di %g", h1, w1);
        if (sat > 0.0)
        {
            CHECK (std::abs (db (h3 / h1) - db (w3 / w1)) < 0.05, "armonica 3: %.3f dB invece di %.3f", db (h3 / h1), db (w3 / w1));
            CHECK (std::abs (db (h5 / h1) - db (w5 / w1)) < 0.2, "armonica 5: %.3f dB invece di %.3f", db (h5 / h1), db (w5 / w1));
        }
        else
            CHECK (h3 / h1 < 1e-6, "senza saturazione c'è l'armonica 3: %g", h3 / h1);
        CHECK (h2 / h1 < 1e-5, "armonica pari: %g", h2 / h1);
        delete &e;
    }
    // Le ripetizioni si sporcano: l'armonica 3 relativa cresce di eco in eco.
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.timeMs = 200.0;
        p.feedback = 0.9;
        p.saturation = 0.5;
        std::vector<float> x ((size_t) (1.2 * SR), 0.0f);
        for (long i = 0; i < 4800; ++i) x[(size_t) i] = (float) (0.4 * std::sin (2.0 * PI * 1000.0 * i / SR));
        const auto y = run (e, p, x, 512);
        double prev = 0.0;
        bool up = true;
        std::printf ("  ripetizioni con saturazione 50%% e retroazione 90%%, armonica 3:");
        for (int k = 1; k <= 4; ++k)
        {
            const long a = k * 9600L + 960;
            const double r = toneAmp (y, a, 2880, 3000.0) / toneAmp (y, a, 2880, 1000.0);
            std::printf (" %.1f", db (r));
            if (k > 1 && r <= prev) up = false;
            prev = r;
        }
        std::printf (" dB\n");
        CHECK (up, "le ripetizioni non si sporcano");
        delete &e;
    }
}

// ------------------------------------------------------------------ 6. tono

static void testTone()
{
    std::printf ("tono\n");
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.feedback = 0.9;
        p.toneHz = 3000.0;
        const auto y = run (e, p, impulse ((long) (1.0 * SR), 0, 0.5f), 512);
        double prev = 1e9;
        bool down = true;
        std::printf ("  tono 3 kHz, retroazione 90%%, baricentro di ogni eco:");
        for (int k = 1; k <= 8; ++k)
        {
            const double c = centroid (y, k * 4800L - 8);
            std::printf (" %.0f", c);
            if (c >= prev) down = false;
            prev = c;
        }
        std::printf (" Hz\n");
        CHECK (down, "il tono non scurisce di eco in eco");
        delete &e;
    }
    {
        double prev = 1e9;
        bool down = true;
        std::printf ("  prima eco al variare del tono:");
        for (double tone : { toneOpenHz, 12000.0, 6000.0, 3000.0, 1500.0, 1000.0 })
        {
            Engine& e = *makeEngine();
            Params p = clean();
            p.toneHz = tone;
            const auto y = run (e, p, impulse (12000, 0, 0.5f), 512);
            const double c = centroid (y, 4800 - 8);
            std::printf (" %.0f", c);
            if (c >= prev) down = false;
            prev = c;
            delete &e;
        }
        std::printf (" Hz\n");
        CHECK (down, "il baricentro non scende col tono");
    }
}

// ------------------------------------------------------------------ 7. riga delle testine

static void testHeadsLine()
{
    std::printf ("riga delle heads\n");
    Engine& e = *makeEngine();
    TimeLine tl; HeadsLine hl;
    CHECK (parseTimes ("4 4 4 4", tl) && tl.size == 4, "tempi");
    CHECK (parseHeads ("1 1+3 s 2", hl) && hl.size == 4, "heads");
    e.setTimes (tl);
    e.setHeads (hl);
    Params p = clean();
    p.mode = TimeMode::sixteenths;
    p.time16 = 1.0;   // testine a 6000, 12000, 18000 campioni
    std::vector<float> x ((size_t) (24000 * 9), 0.25f);
    const auto y = run (e, p, x, 100);
    // livello atteso in ogni passo (da quando sono arrivate tutte le testine)
    const double level[4] = { 0.25, 0.5, 0.0, 0.25 };
    bool ok = true;
    for (int b = 1; b < 9; ++b)
    {
        const long s = 24000L * b;
        const double before = level[(b - 1) % 4], after = level[b % 4];
        const bool exact = std::abs (y[(size_t) s - 1] - before) < 1e-6 && std::abs (y[(size_t) s + 239] - after) < 1e-6
                           && std::abs (y[(size_t) s] - (before + (after - before) / 240.0)) < 1e-6;
        if (! exact)
        {
            ok = false;
            std::printf ("  passo %d: %.6f | %.6f ... %.6f (attesi %.6f | %.6f ... %.6f)\n", b, y[(size_t) s - 1], y[(size_t) s], y[(size_t) s + 239],
                         before, before + (after - before) / 240.0, after);
        }
    }
    CHECK (ok, "cambi di head non al campione esatto");
    std::printf ("  \"4 4 4 4\" con \"1 1+3 s 2\" a 120 BPM: i cambi partono al campione 24000 x n e finiscono 240 campioni dopo (5 ms)%s\n", ok ? "" : " NO");
    delete &e;

    // Righe di lunghezza diversa: tre passi e due voci si sfasano.
    Engine& e2 = *makeEngine();
    parseTimes ("3 3 2s 1/2 2t", tl);
    parseHeads ("1 2+3", hl);
    e2.setTimes (tl);
    e2.setHeads (hl);
    Params p2 = clean();
    std::vector<int> masks;
    // passi: 3, 3, 2s, 1/2, 4/3 sedicesimi; a 120 BPM 1/16 = 6000 campioni
    const double starts16[] = { 0, 3, 6, 8, 8.5, 9.8333333333, 12.8333333333, 15.8333333333, 17.8333333333, 18.3333333333 };
    const int want[] = { 1, 6, 0, 1, 6, 1, 6, 0, 1, 6 };
    std::vector<int> got (10, -1);
    std::vector<float> silent ((size_t) (6000 * 21), 0.0f);
    run (e2, p2, silent, 1, {}, [&] (long s, Params&)
    {
        for (int i = 0; i < 10; ++i)
            if (s == (long) std::ceil (starts16[i] * 6000.0 - 1e-6) + 1) got[(size_t) i] = e2.activeMask();
    });
    bool same = true;
    for (int i = 0; i < 10; ++i) same = same && got[(size_t) i] == want[i];
    std::printf ("  \"3 3 2s 1/2 2t\" con \"1 2+3\": heads per step");
    for (int i = 0; i < 10; ++i) std::printf (" %s", headsShort (got[(size_t) i]).c_str());
    std::printf (" (attese 1 2+3 s 1 2+3 1 2+3 s 1 2+3)\n");
    CHECK (same, "sequenza delle testine sbagliata");
    HeadsLine h2; parseHeads ("1 2+3", h2);
    TimeLine t2; parseTimes ("3 3 2s 1/2 2t", t2);
    const double cyc = combinedCycle16 (t2, h2);
    TimeLine t3; parseTimes ("3 3 2", t3);
    const double cyc3 = combinedCycle16 (t3, h2);
    std::printf ("  ciclo comune: \"3 3 2s 1/2 2t\" (4 passi suonati) con 2 voci %s/16, \"3 3 2\" (3 passi) con 2 voci %s/16\n",
                 formatSixteenths (cyc).c_str(), formatSixteenths (cyc3).c_str());
    CHECK (std::abs (cyc - (9.0 + 5.0 / 6.0)) < 1e-9 && std::abs (cyc3 - 16.0) < 1e-9, "ciclo comune %g %g", cyc, cyc3);
    delete &e2;

    // Riga dei tempi senza riga delle testine: a ogni passo valgono gli interruttori.
    Engine& e3 = *makeEngine();
    parseTimes ("4 4s", tl);
    e3.setTimes (tl);
    e3.setHeads (HeadsLine());
    Params p3 = clean();
    p3.heads[1] = true;
    int m1 = -1, m2 = -1;
    run (e3, p3, std::vector<float> (48000, 0.0f), 1, {}, [&] (long s, Params&) { if (s == 12000) m1 = e3.activeMask(); if (s == 36000) m2 = e3.activeMask(); });
    std::printf ("  \"4 4s\" senza riga delle testine, interruttori 1+2: %s poi %s\n", headsShort (m1).c_str(), headsShort (m2).c_str());
    CHECK (m1 == 3 && m2 == 0, "interruttori con la riga dei tempi: %d %d", m1, m2);
    delete &e3;
}

// ------------------------------------------------------------------ 8. slapback

static void testSlapback()
{
    std::printf ("slapback\n");
    for (double ms : { 80.0, 120.0, 150.0 })
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.timeMs = ms;
        p.toneHz = 5000.0;
        p.saturation = 0.2;
        const long d = (long) std::lround (ms * SR / 1000.0);
        const auto y = run (e, p, impulse (d * 6, 0, 0.5f), 256);
        const double first = rms (y, d - 4, d + 200);
        const double later = peakAbs (y, 2 * d - 50, 6 * d);
        std::printf ("  %.0f ms: un'eco al campione %ld (%.1f dB), dopo il doppio del tempo picco %.1e\n", ms, d, db (first * std::sqrt (204.0)), later);
        CHECK (later < 1e-9, "seconda eco con retroazione 0: %g", later);
        CHECK (peakAbs (y, 0, d) < 1e-9, "suono prima dell'eco");
        delete &e;
    }
}

// ------------------------------------------------------------------ 9. Avvio

static void testRun()
{
    std::printf ("Avvio\n");
    {
        // Spento dall'inizio: l'ingresso non entra, l'originale passa intero anche con mix 100%.
        Engine& e = *makeEngine();
        Params p = clean();
        p.run = false;
        p.feedback = 0.5;
        const auto x = sine (24000, 440.0, 0.5);
        const auto y = run (e, p, x, 256);
        double d = 0.0;
        for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::abs (y[i] - x[i]));
        std::printf ("  spento: uscita = originale, differenza massima %.1e\n", d);
        CHECK (d < 1e-7, "con Avvio spento l'uscita non e' l'originale: %g", d);
        delete &e;
    }
    {
        // Acceso a meta': parte al sedicesimo dopo.
        Engine& e = *makeEngine();
        Params p = clean();
        p.run = false;
        p.startQuant = StartQuant::sixteenth;
        std::vector<float> x (24000, 0.0f);
        x[5990] = 0.5f;
        x[6300] = 0.5f;
        long startedAt = -1;
        const auto y = run (e, p, x, 1, {}, [&] (long s, Params& pp)
        {
            if (s == 1000) pp.run = true;
            if (startedAt < 0 && e.isRunning()) startedAt = s - 1;
        });
        std::printf ("  acceso al campione 1000 con quantizzazione 1/16: parte al campione %ld (atteso 6000); impulso a 5990: eco %.2e, a 6300: eco %.4f\n",
                     startedAt, y[5990 + 4800], y[6300 + 4800]);
        CHECK (startedAt == 6000, "partenza a %ld", startedAt);
        CHECK (std::abs (y[5990 + 4800]) < 1e-6, "suono entrato prima dell'avvio");
        CHECK (std::abs (y[6300 + 4800] - 0.5f) < 1e-6, "suono non entrato dopo l'avvio");
        delete &e;
    }
    {
        // Riferimento Avvio: la riga parte dall'accensione; Brano: dalla griglia del brano.
        for (bool ref : { false, true })
        {
            Engine& e = *makeEngine();
            TimeLine tl; HeadsLine hl;
            parseTimes ("4 4", tl);
            parseHeads ("1 3", hl);
            e.setTimes (tl); e.setHeads (hl);
            Params p = clean();
            p.run = false;
            p.refStart = ref;
            p.startQuant = StartQuant::none;
            long sw = -1;
            int prevMask = -1;
            run (e, p, std::vector<float> (60000, 0.0f), 1, {}, [&] (long s, Params& pp)
            {
                if (s == 8880) pp.run = true;   // 0,37 quarti
                if (s > 8890 && sw < 0 && prevMask == 1 && e.activeMask() == 4) sw = s - 1;
                prevMask = e.activeMask();
            });
            const long want = ref ? 8880 + 24000 : 24000;
            std::printf ("  riferimento %s, acceso a 0,37 quarti: la testina 3 prende il posto della 1 al campione %ld (atteso %ld)\n",
                         ref ? "Start" : "Song", sw, want);
            CHECK (sw == want, "cambio a %ld invece di %ld", sw, want);
            delete &e;
        }
    }
    {
        // Spento durante l'autooscillazione: si chiude l'ingresso e la retroazione scende al 90%.
        Engine& e = *makeEngine();
        Params p = clean();
        p.feedback = 1.2;
        p.saturation = 0.3;
        p.toneHz = 4000.0;
        p.mix = 0.5;
        const long total = (long) (50.0 * SR);
        std::vector<float> x ((size_t) total, 0.0f);
        for (long i = 0; i < 2400; ++i) x[(size_t) i] = (float) (0.3 * std::sin (2.0 * PI * 300.0 * i / SR));
        for (long i = (long) (25.0 * SR); i < (long) (26.0 * SR); ++i) x[(size_t) i] = (float) (0.3 * std::sin (2.0 * PI * 500.0 * i / SR));
        const auto y = run (e, p, x, 512, {}, [] (long s, Params& pp) { if (s >= (long) (10.0 * SR)) pp.run = false; });
        const double before = rms (y, (long) (8.0 * SR), (long) (10.0 * SR));
        const double tail = rms (y, (long) (24.0 * SR), (long) (25.0 * SR));
        // dopo 25 s entra un suono nuovo: deve uscire solo l'originale, intero
        double d = 0.0;
        for (long i = (long) (25.0 * SR); i < (long) (26.0 * SR); ++i) d = std::max (d, (double) std::abs (y[(size_t) i] - x[(size_t) i]));
        std::printf ("  spento in autooscillazione: prima %.1f dB, 14 s dopo %.1f dB; suono nuovo a 25 s: differenza dall'originale %.1e\n",
                     db (before), db (tail), d);
        CHECK (db (tail) < -90.0, "le ripetizioni non si spengono: %g dB", db (tail));
        CHECK (d < 1e-5, "il suono nuovo entra nelle ripetizioni: %g", d);
        delete &e;
    }
}

// ------------------------------------------------------------------ 10. limitatore

static void testLimiter()
{
    std::printf ("limitatore di sicurezza\n");
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.mix = 0.0;
        const auto x = sine (48000, 440.0, 0.8);   // sotto -1 dBFS
        const auto y = run (e, p, x, 256);
        double d = 0.0;
        for (size_t i = 0; i < x.size(); ++i) d = std::max (d, (double) std::abs (y[i] - x[i]));
        std::printf ("  sotto -1 dBFS: differenza massima %.1e, guadagno minimo %.6f\n", d, e.limiterMinGain());
        CHECK (d < 1e-7 && e.limiterMinGain() == 1.0, "non trasparente: %g", d);
        delete &e;
    }
    {
        Engine& e = *makeEngine();
        Params p = clean();
        p.mix = 0.5;
        p.feedback = 1.2;
        p.heads[1] = p.heads[2] = true;
        p.outGain = 8.0;
        const auto y = run (e, p, sine ((long) (5.0 * SR), 200.0, 3.0), 300);
        const double pk = peakAbs (y, 0, (long) y.size());
        std::printf ("  ingresso a +9,5 dBFS, volume +18 dB, tre testine al 120%%: picco d'uscita %.6f (%.3f dBFS)\n", pk, db (pk));
        CHECK (pk <= 1.0, "oltre 0 dBFS: %g", pk);
        CHECK (pk <= 0.8913 + 1e-4, "oltre -1 dBFS: %g", pk);
        delete &e;
    }
}

// ------------------------------------------------------------------ 11. valori non finiti e stress

static void testNaN()
{
    std::printf ("valori non finiti\n");
    Engine& e = *makeEngine();
    Params p = clean();
    p.feedback = 1.1;
    p.saturation = 0.5;
    auto x = sine (48000, 300.0, 0.5);
    x[100] = std::nanf ("");
    x[2000] = INFINITY;
    x[3000] = -INFINITY;
    auto y = run (e, p, x, 128);
    Params q = p;
    q.timeMs = std::nan ("");
    q.feedback = std::nan ("");
    q.toneHz = std::nan ("");
    q.outGain = std::nan ("");
    q.mix = std::nan ("");
    q.wow = std::nan ("");
    const auto y2 = run (e, q, x, 128);
    bool finite = true;
    for (float v : y) finite = finite && std::isfinite (v) && std::abs (v) <= 1.0f;
    for (float v : y2) finite = finite && std::isfinite (v) && std::abs (v) <= 1.0f;
    std::printf ("  ingresso con NaN e infiniti, parametri NaN: uscita finita %s\n", finite ? "sì" : "no");
    CHECK (finite, "valori non finiti in output");
    delete &e;
}

static void testStress()
{
    std::printf ("stress\n");
    for (double sr : { 44100.0, 96000.0, 192000.0 })
    {
        const double old = SR; SR = sr;
        Engine& e = *makeEngine (sr);
        uint64_t s = 12345;
        auto rnd = [&] { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (double) (s % 1000000) / 1000000.0; };
        TimeLine tl; HeadsLine hl;
        parseTimes ("3 3 2 1/2s 2t", tl);
        parseHeads ("1 1+2+3 s 2+3 3", hl);
        e.setTimes (tl); e.setHeads (hl);
        const long total = (long) (30.0 * sr);
        std::vector<float> a ((size_t) total), b ((size_t) total);
        for (long i = 0; i < total; ++i) { a[(size_t) i] = (float) (0.7 * std::sin (i * 0.013) * (rnd() < 0.5 ? 1 : -1) * rnd()); b[(size_t) i] = a[(size_t) i] * 0.5f; }
        double ppq = 0.0, bpm = 120.0, pk = 0.0;
        bool finite = true;
        Params p;
        for (long start = 0; start < total;)
        {
            const int n = (int) std::min<long> (1 + (long) (rnd() * 2047.0), total - start);
            if (rnd() < 0.2)
            {
                p.mode = rnd() < 0.5 ? TimeMode::ms : TimeMode::sixteenths;
                p.timeMs = minTimeMs + rnd() * (maxTimeMs - minTimeMs);
                p.time16 = syncValue16 ((int) (rnd() * numSyncValues));
                for (int k = 0; k < 3; ++k) p.heads[k] = rnd() < 0.5;
                p.feedback = rnd() * maxFeedback;
                p.wow = rnd(); p.randomness = rnd(); p.saturation = rnd();
                p.toneHz = toneMinHz + rnd() * (toneOpenHz - toneMinHz);
                p.mix = rnd(); p.outGain = 0.06 + rnd() * 4.0;
                p.run = rnd() < 0.8;
                p.startQuant = (StartQuant) (int) (rnd() * 3);
                p.refStart = rnd() < 0.5;
                if (rnd() < 0.1) bpm = 40.0 + rnd() * 200.0;
                if (rnd() < 0.05) e.setTimes (rnd() < 0.5 ? TimeLine() : tl);
            }
            Transport t;
            t.playing = rnd() < 0.95;
            t.hasPpq = true;
            if (rnd() < 0.01) ppq = rnd() * 100.0;   // salti
            t.ppq = ppq; t.bpm = bpm;
            float* io[2] = { a.data() + start, b.data() + start };
            e.process (io, rnd() < 0.1 ? 1 : 2, n, p, t);
            for (int i = 0; i < n; ++i)
            {
                finite = finite && std::isfinite (a[(size_t) (start + i)]) && std::isfinite (b[(size_t) (start + i)]);
                pk = std::max (pk, (double) std::max (std::abs (a[(size_t) (start + i)]), std::abs (b[(size_t) (start + i)])));
            }
            ppq += n * bpm / (60.0 * sr);
            start += n;
        }
        std::printf ("  %.1f kHz, 30 s, blocchi da 1 a 2048, parametri e tempo casuali: finito %s, picco %.4f, nastro %.4f\n",
                     sr / 1000.0, finite ? "sì" : "no", pk, e.tapePeak());
        CHECK (finite && pk <= 1.0 && e.tapePeak() <= 1.0 + 1e-9, "stress a %g", sr);
        delete &e;
        SR = old;
    }
}

// ------------------------------------------------------------------ 12. righe di testo

static void testText()
{
    std::printf ("righe di testo\n");
    auto show = [] (const std::vector<TokenInfo>& v)
    {
        std::string s;
        for (const auto& t : v) s += std::string (t.ok ? "" : "[!] ") + t.what + "  |  ";
        return s;
    };
    const auto t = describeTimes ("3 3 2s 1/2 2t x 0 4ss 1r 1+3 200");
    std::printf ("  %s\n", show (t).c_str());
    CHECK (t.size() == 11 && t[0].ok && t[2].ok && ! t[5].ok && ! t[6].ok && ! t[7].ok && ! t[8].ok && ! t[9].ok && t[10].ok, "tempi");
    CHECK (t[2].what == "no head for 2/16" && t[4].what == "step 1⅓/16" && t[3].what == "step ½/16", "tempi: %s", t[4].what.c_str());
    CHECK (t[10].what == "step 64/16 (limited)", "limite: %s", t[10].what.c_str());
    const auto h = describeHeads ("1 1+3 2 s 4 1+1 13 1+ +2 s+1 x 1,2+3");
    std::printf ("  %s\n", show (h).c_str());
    CHECK (h.size() == 13 && h[0].ok && h[1].ok && h[2].ok && h[3].ok && ! h[4].ok && ! h[5].ok && ! h[6].ok && ! h[7].ok && ! h[8].ok && ! h[9].ok && ! h[10].ok && h[11].ok && h[12].ok, "heads");
    CHECK (h[1].what == "heads 1 and 3" && h[12].what == "heads 2 and 3" && h[3].what == "no head", "nomi: %s", h[1].what.c_str());
    HeadsLine hl;
    CHECK (parseHeads ("1 1+3 2 s", hl) && hl.size == 4 && hl.masks[0] == 1 && hl.masks[1] == 5 && hl.masks[2] == 2 && hl.masks[3] == 0, "maschere");
    CHECK (headsName (7) == "heads 1, 2 and 3", "%s", headsName (7).c_str());
    TimeLine tl;
    CHECK (parseTimes ("", tl) && tl.size == 0, "riga vuota valida");
    CHECK (! parseTimes ("x y", tl), "riga senza niente di valido");
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓" && formatSixteenths (2.0 / 3.0) == "⅔" && formatSixteenths (6.0 + 1.0 / 12.0) == "6 1/12",
           "formato: %s %s %s %s", formatSixteenths (6.5).c_str(), formatSixteenths (16.0 / 3.0).c_str(), formatSixteenths (2.0 / 3.0).c_str(), formatSixteenths (6.0 + 1.0 / 12.0).c_str());
    std::string labels;
    for (int i = 0; i < numSyncValues; ++i) labels += syncLabel (i) + (i + 1 < numSyncValues ? ", " : "");
    std::printf ("  selettore: %s\n", labels.c_str());
    CHECK (syncLabel (3) == "1⅓/16 (2t)" && syncLabel (defaultSyncIndex()) == "3/16", "%s", syncLabel (3).c_str());
}

int main()
{
    testDelays();
    testTempoRamp();
    testFeedback();
    testSelfOscillation();
    testWow();
    testSaturation();
    testTone();
    testHeadsLine();
    testSlapback();
    testRun();
    testLimiter();
    testNaN();
    testStress();
    testText();
    if (failures == 0) std::printf ("TUTTI I TEST PASSATI\n");
    else std::printf ("%d CONTROLLI FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
