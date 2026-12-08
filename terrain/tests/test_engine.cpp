// Test numerici del motore di Terreno (senza JUCE).
// Compilare:  g++ -std=c++17 -O2 -I../src test_engine.cpp ../src/Engine.cpp -o test_engine

#include "Engine.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace terreno;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  ERRORE: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static constexpr double pi = 3.141592653589793;

struct Stereo { std::vector<float> l, r; };

static Stereo makeSine (double sr, double f, double amp, int n, double fr = -1.0)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
    {
        s.l[(size_t) i] = (float) (amp * std::sin (2.0 * pi * f * i / sr));
        s.r[(size_t) i] = (float) (amp * std::sin (2.0 * pi * (fr > 0 ? fr : f) * i / sr));
    }
    return s;
}

// Chitarra semplice: corde pizzicate (Karplus-Strong) a crome, -12 dBFS circa.
static Stereo makeGuitar (double sr, int n)
{
    Stereo s { std::vector<float> ((size_t) n, 0.0f), std::vector<float> ((size_t) n, 0.0f) };
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    const double notes[] = { 82.41, 110.0, 146.83, 196.0, 110.0, 164.81, 220.0, 98.0 };
    const int hop = (int) (sr * 0.25);
    for (int k = 0; k * hop < n; ++k)
    {
        const int period = (int) (sr / notes[k % 8]);
        std::vector<float> line ((size_t) period);
        for (auto& x : line) x = u (rng);
        for (int j = 0; j < hop && k * hop + j < n; ++j)
        {
            const size_t a = (size_t) (j % period), c = (size_t) ((j + 1) % period);
            const float y = 0.5f * (line[a] + line[c]) * 0.996f;
            line[a] = y;
            s.l[(size_t) (k * hop + j)] += 0.25f * y;
            s.r[(size_t) (k * hop + j)] += 0.22f * y;
        }
    }
    return s;
}

static Stereo run (Engine& e, const Stereo& in, const Params& p, double sr, int block, double bpm = 120.0,
                   bool playing = true, int numCh = 2)
{
    Stereo out = in;
    Transport t;
    t.bpm = bpm;
    const int n = (int) in.l.size();
    for (int s = 0; s < n; s += block)
    {
        const int len = std::min (block, n - s);
        float* io[2] = { out.l.data() + s, out.r.data() + s };
        t.playing = playing;
        t.hasPpq = playing;
        t.ppq = s / sr * bpm / 60.0;
        e.process (io, numCh, len, p, t);
    }
    (void) sr;
    return out;
}

static double maxAbs (const std::vector<float>& v, int from = 0, int to = -1)
{
    if (to < 0) to = (int) v.size();
    double m = 0.0;
    for (int i = from; i < to; ++i) m = std::max (m, (double) std::abs (v[(size_t) i]));
    return m;
}

static bool allFinite (const Stereo& s)
{
    for (size_t i = 0; i < s.l.size(); ++i)
        if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i])) return false;
    return true;
}

static double db (double x) { return 20.0 * std::log10 (std::max (1e-300, x)); }

// Potenza fuori dalle armoniche di f (e dalla continua) sotto i 18 kHz, rispetto al totale, in dB.
static double aliasRatioDb (const std::vector<float>& x, int from, int len, double sr, double f)
{
    std::vector<double> w ((size_t) len);
    for (int i = 0; i < len; ++i)
    {
        const double ph = 2.0 * pi * i / len;   // Blackman-Harris a 4 termini: lobi laterali sotto -92 dB
        w[(size_t) i] = 0.35875 - 0.48829 * std::cos (ph) + 0.14128 * std::cos (2.0 * ph) - 0.01168 * std::cos (3.0 * ph);
    }
    double harm = 0.0, rest = 0.0;
    const int bins = len / 2;
    const int maxBin = std::min (bins, (int) (18000.0 * len / sr));   // solo la banda udibile, fino a 18 kHz
    for (int k = 1; k < maxBin; ++k)
    {
        // DFT diretta, bin per bin
        std::complex<double> acc (0.0, 0.0);
        const double om = 2.0 * pi * k / len;
        std::complex<double> rot (std::cos (om), -std::sin (om)), ph (1.0, 0.0);
        for (int i = 0; i < len; ++i) { acc += x[(size_t) (from + i)] * w[(size_t) i] * ph; ph *= rot; }
        const double pw = std::norm (acc);
        const double fk = k * sr / len;
        const double hn = std::round (fk / f);
        const bool isHarm = hn >= 1 && std::abs (fk - hn * f) <= 5.0 * sr / len;
        (isHarm ? harm : rest) += pw;
    }
    return 10.0 * std::log10 (std::max (1e-300, rest) / std::max (1e-300, harm + rest));
}

int main()
{
    std::printf ("Terreno: test del motore\n");

    // ------------------------------------------------------------ righe
    std::printf ("righe di testo\n");
    {
        TimeLine t;
        CHECK (parseTimes ("4 4 8", t) && t.size == 3 && t.steps[2].len16 == 8.0, "tempi 4 4 8");
        CHECK (parseTimes ("2t 1/2 4s", t) && t.size == 3 && std::abs (t.steps[0].len16 - 4.0 / 3.0) < 1e-12
               && t.steps[1].len16 == 0.5 && t.steps[2].rest, "times con terzina, frazione e pausa");
        CHECK (! parseTimes ("r ~ x", t), "riga dei times senza steps validi");
        auto d = describeTimes ("4 2r 3~ 2q");
        CHECK (d.size() == 4 && d[0].ok && ! d[1].ok && ! d[2].ok && ! d[3].ok, "traduzione dei tempi");
        CHECK (d[1].what.find ("direction") != std::string::npos, "spiegazione di r nei tempi: %s", d[1].what.c_str());
        CHECK (d[2].what.find ("terrains row") != std::string::npos, "spiegazione di ~ nei tempi: %s", d[2].what.c_str());

        TerrainLine l;
        CHECK (parseTerrains ("1 3 5~", l) && l.size == 3 && l.steps[2].terrain == 4 && l.steps[2].glide && ! l.steps[1].glide,
               "terreni 1 3 5~");
        CHECK (parseTerrains ("~6, 2", l) && l.size == 2 && l.steps[0].terrain == 5 && l.steps[0].glide, "~ davanti e virgola");
        const char* bad[] = { "0", "7", "2.5", "4s", "2t", "3r", "a", "3~~", "~", "1~3" };
        for (const char* b : bad)
        {
            auto info = describeTerrains (b);
            CHECK (info.size() == 1 && ! info[0].ok && ! info[0].what.empty(), "terreno non valido accettato: %s", b);
        }
        auto info = describeTerrains ("1 3 5~");
        CHECK (info.size() == 3 && info[2].what.find ("glides in from Ridges") != std::string::npos, "traduzione di 5~: %s",
               info[2].what.c_str());
        info = describeTerrains ("1~ 3");
        CHECK (info.size() == 2 && info[0].what.find ("from Ridges") != std::string::npos && info[0].what.find ("menu") != std::string::npos,
               "primo passo che scivola: %s", info[0].what.c_str());
        info = describeTerrains ("2~");
        CHECK (info.size() == 1 && info[0].what.find ("stays the same") != std::string::npos, "un solo terreno che scivola: %s", info[0].what.c_str());
        CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16) == "16", "somme come numero misto");
    }

    // ------------------------------------------------------------ terreni
    std::printf ("terreni\n");
    {
        bool bounded = true, finite = true;
        for (int t = 0; t < numTerrains; ++t)
            for (double k = 0.0; k <= 1.0001; k += 0.25)
                for (double a = -4.0; a <= 4.0; a += 0.037)
                    for (double b = -4.0; b <= 4.0; b += 0.041)
                    {
                        const double h = terrainHeight (t, a, b, k);
                        if (! std::isfinite (h)) finite = false;
                        if (h < -1.0 || h > 1.0) bounded = false;
                    }
        CHECK (finite && bounded, "altezze dei terreni finite e tra -1 e 1");
        CHECK (centreWindow (0.0) == 0.0 && centreWindow (1e-6) < 2e-5 && centreWindow (100.0) > 0.99, "finestra del centro");
    }

    // ------------------------------------------------------- sovracampionamento
    std::printf ("sovracampionamento\n");
    {
        const auto c0 = designHalfband (100.0, 0.03);
        CHECK (c0.size() >= 6 && c0.size() <= 20, "coefficienti del primo stadio: %d", (int) c0.size());
        for (double c : c0) CHECK (c > 0.0 && c < 1.0, "coefficiente fuori da (0, 1): %g", c);
        for (int st = 1; st <= 3; ++st)
        {
            const double d = Oversampler::phaseDelay (st, 1000.0 / 48000.0);
            CHECK (d > 0.0 && d < 8.0, "ritardo della catena %dx: %.3f campioni", 1 << st, d);
            std::printf ("  %dx: ritardo di fase a 1 kHz %.2f campioni a 48 kHz\n", 1 << st, d);
            // risposta in banda: sinusoidi su e giu', ampiezza misurata con la DFT
            for (double f : { 100.0, 1000.0, 10000.0, 18000.0, 20000.0 })
            {
                Oversampler o; o.setup (st);
                std::array<double, 8> buf {};
                const int n = 48000;
                std::complex<double> acc (0.0, 0.0);
                for (int i = 0; i < n; ++i)
                {
                    o.up (std::sin (2.0 * pi * f * i / 48000.0), buf.data());
                    const double y = o.down (buf.data());
                    if (i >= n / 2) acc += y * std::polar (1.0, -2.0 * pi * f * i / 48000.0);
                }
                const double g = db (2.0 * std::abs (acc) / (n / 2));
                CHECK (std::abs (g) < 0.01, "%dx: guadagno a %.0f Hz %.4f dB", 1 << st, f, g);
            }
        }
        // immagini dopo il primo stadio: una sinusoide a 15 kHz portata a 96 kHz non deve
        // lasciare niente sopra i 24 kHz (l'immagine sarebbe a 33 kHz)
        {
            Upsampler2x u; u.setCoefs (c0);
            const int n = 1 << 14;
            std::vector<float> y ((size_t) (2 * n));
            for (int i = 0; i < n; ++i)
            {
                double a, b;
                u.process (std::sin (2.0 * pi * 15000.0 * i / 48000.0), a, b);
                y[(size_t) (2 * i)] = (float) a; y[(size_t) (2 * i + 1)] = (float) b;
            }
            const int len = 4096;
            std::complex<double> img (0.0, 0.0), sig (0.0, 0.0);
            for (int i = 0; i < len; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (2.0 * pi * i / (len - 1));
                img += (double) y[(size_t) (8192 + i)] * w * std::polar (1.0, -2.0 * pi * 33000.0 / 96000.0 * i);
                sig += (double) y[(size_t) (8192 + i)] * w * std::polar (1.0, -2.0 * pi * 15000.0 / 96000.0 * i);
            }
            const double rej = db (std::abs (img) / std::abs (sig));
            CHECK (rej < -90.0, "immagine a 33 kHz: %.1f dB", rej);
            std::printf ("  immagine a 33 kHz dopo il primo stadio: %.1f dB\n", rej);
        }
    }

    const double sr = 48000.0;

    // ------------------------------------------------------------ silenzio
    std::printf ("silenzio\n");
    {
        bool silent = true;
        for (int t = 0; t < numTerrains; ++t)
            for (int st = 1; st <= 3; ++st)
                for (int mode = 0; mode < 3; ++mode)
                {
                    Engine e; e.prepare (sr, 2);
                    Params p;
                    p.terrain = t; p.depth = 1.0; p.walkDb = 24.0; p.qualityStages = st;
                    p.shiftX = 0.7; p.shiftY = -0.4; p.rotationDeg = 33.0;
                    p.ySource = mode == 1 ? YSource::envelope : YSource::delay;
                    p.stereo = mode == 2 ? StereoMode::coordinates : StereoMode::separate;
                    Stereo in { std::vector<float> (24000, 0.0f), std::vector<float> (24000, 0.0f) };
                    auto out = run (e, in, p, sr, 256);
                    if (maxAbs (out.l) != 0.0 || maxAbs (out.r) != 0.0) silent = false;
                }
        CHECK (silent, "in silenzio l'output deve essere esattamente zero");
    }

    // ------------------------------------------------------------ trasparenza
    std::printf ("Depth 0: trasparente\n");
    {
        const auto g = makeGuitar (sr, 96000);
        for (int st = 1; st <= 3; ++st)
            for (int pat = 0; pat < 2; ++pat)
            {
                Engine e; e.prepare (sr, 2);
                Params p;
                p.depth = 0.0; p.qualityStages = st; p.pattern = pat == 1;
                auto out = run (e, g, p, sr, 333);
                const int L = e.latencyFor (st);
                bool same = true;
                for (int i = 0; i < (int) g.l.size(); ++i)
                {
                    const float ref = i >= L ? g.l[(size_t) (i - L)] : 0.0f;
                    const float refR = i >= L ? g.r[(size_t) (i - L)] : 0.0f;
                    if (out.l[(size_t) i] != ref || out.r[(size_t) i] != refR) { same = false; break; }
                }
                CHECK (same, "%dx, pattern %s: con Profondità 0 l'uscita deve essere l'ingresso ritardato di %d campioni",
                       1 << st, pat ? "acceso" : "spento", L);
            }
    }

    // ------------------------------------------------------------ componente continua
    std::printf ("componente continua\n");
    {
        const auto g = makeGuitar (sr, 4 * 48000);
        for (int t = 0; t < numTerrains; ++t)
        {
            Engine e; e.prepare (sr, 2);
            Params p; p.terrain = t; p.depth = 1.0; p.walkDb = 6.0; p.shiftX = 0.5; p.shiftY = 0.3;
            auto out = run (e, g, p, sr, 512);
            double mean = 0.0, pw = 0.0;
            const int from = 2 * 48000;
            for (int i = from; i < (int) out.l.size(); ++i) { mean += out.l[(size_t) i]; pw += out.l[(size_t) i] * out.l[(size_t) i]; }
            const int cnt = (int) out.l.size() - from;
            mean /= cnt;
            const double rms = std::sqrt (pw / cnt);
            CHECK (std::abs (mean) < 0.01 * rms, "%s: continua %.2e su rms %.2e", terrainName (t), mean, rms);
        }
    }

    // ------------------------------------------------------------ aliasing
    // Un terreno e' una distorsione forte: con una sinusoide acuta e forte le armoniche vanno
    // molto oltre i 20 kHz e una parte si ripiega comunque. Si controlla che il
    // sovracampionamento la riduca e che con un segnale da chitarra (1 kHz, -12 dBFS) a 4x
    // resti sotto una soglia ragionevole.
    std::printf ("aliasing\n");
    {
        for (int test = 0; test < 2; ++test)
        {
            // frequenze che cadono esattamente su un bin della DFT (48000 / 4096 = 11,72 Hz)
            const double f = test == 0 ? 86 * 48000.0 / 4096 : 4500.0, amp = test == 0 ? 0.25 : 0.5;
            const auto s = makeSine (sr, f, amp, 48000);
            std::printf ("  sinusoide a %.0f Hz, %.0f dBFS: potenza fuori dalle armoniche sotto i 18 kHz\n", f, db (amp));
            for (int t = 0; t < numTerrains; ++t)
            {
                double r[4] = {};
                for (int st = 1; st <= 3; ++st)
                {
                    Engine e; e.prepare (sr, 2);
                    Params p; p.terrain = t; p.depth = 1.0; p.qualityStages = st; p.compensate = false;
                    auto out = run (e, s, p, sr, 512);
                    r[st] = aliasRatioDb (out.l, 24000, 4096, sr, f);
                }
                std::printf ("    %-16s 2x %6.1f dB  4x %6.1f dB  8x %6.1f dB\n", terrainName (t), r[1], r[2], r[3]);
                CHECK (r[3] < r[1] + 1.0, "%s a %.0f Hz: l'8x non deve avere piu' aliasing del 2x", terrainName (t), f);
                if (test == 0) CHECK (r[2] < -60.0, "%s a 1 kHz e 4x: aliasing %.1f dB, troppo", terrainName (t), r[2]);
            }
        }
    }

    // ------------------------------------------------------------ valori finiti e limitatore
    std::printf ("valori finiti e mai sopra 0 dBFS\n");
    {
        std::mt19937 rng (3);
        std::uniform_real_distribution<float> u (-2.0f, 2.0f);
        Stereo noise { std::vector<float> (48000), std::vector<float> (48000) };
        for (int i = 0; i < 48000; ++i) { noise.l[(size_t) i] = u (rng); noise.r[(size_t) i] = u (rng); }
        noise.l[100] = std::nanf (""); noise.r[200] = INFINITY;
        bool ok = true;
        double peak = 0.0;
        for (int t = 0; t < numTerrains; ++t)
            for (int mode = 0; mode < 3; ++mode)
            {
                Engine e; e.prepare (sr, 2);
                Params p; p.terrain = t; p.depth = 1.0; p.walkDb = 24.0; p.qualityStages = 3; p.volumeDb = 12.0;
                p.compensate = mode == 0; p.mix = 1.0;
                p.ySource = mode == 1 ? YSource::envelope : YSource::delay;
                p.stereo = mode == 2 ? StereoMode::coordinates : StereoMode::separate;
                p.spreadDeg = mode == 2 ? 45.0 : 0.0;
                auto out = run (e, noise, p, sr, 128);
                if (! allFinite (out)) ok = false;
                peak = std::max ({ peak, maxAbs (out.l), maxAbs (out.r) });
            }
        CHECK (ok, "valori non finiti in output");
        CHECK (peak <= 1.0, "picco %.4f sopra 0 dBFS", peak);
    }

    // ------------------------------------------------------- frequenze e blocchi
    std::printf ("44,1/48/96 kHz, blocchi da 1 a 1024\n");
    {
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            const auto g = makeGuitar (rate, (int) (rate * 1.5));
            Params p; p.pattern = true; p.depth = 1.0; p.walkDb = 6.0; p.fadeMs = 3.0;
            std::vector<Stereo> outs;
            for (int block : { 1, 7, 64, 1024 })
            {
                Engine e; e.prepare (rate, 2);
                TimeLine tl; parseTimes ("1 1 2s 1t 1t 1t", tl); e.setTimes (tl);
                TerrainLine tr; parseTerrains ("1 3 5~ 2 6~", tr); e.setTerrains (tr);
                outs.push_back (run (e, g, p, rate, block));
            }
            bool same = true;
            for (size_t k = 1; k < outs.size(); ++k)
                for (size_t i = 0; i < outs[0].l.size(); ++i)
                    if (outs[k].l[i] != outs[0].l[i] || outs[k].r[i] != outs[0].r[i]) { same = false; break; }
            CHECK (same, "%.1f kHz: l'uscita deve essere uguale con blocchi di 1, 7, 64 e 1024 campioni", rate / 1000.0);
            CHECK (allFinite (outs[0]) && maxAbs (outs[0].l) <= 1.0, "%.1f kHz: valori non validi", rate / 1000.0);
        }
    }

    // ------------------------------------------------------------ pattern
    std::printf ("pattern\n");
    {
        // "~" come in Nastro: "1 3 5~" = un quarto Onde, un quarto Creste, poi mezza battuta
        // che scivola da Creste a Rumore.
        Engine e; e.prepare (sr, 2);
        TimeLine tl; parseTimes ("4 4 8", tl); e.setTimes (tl);
        TerrainLine tr; parseTerrains ("1 3 5~", tr); e.setTerrains (tr);
        Params p; p.pattern = true; p.fadeMs = 0.0;
        const auto g = makeGuitar (sr, 200000);
        Transport t; t.playing = true; t.hasPpq = true; t.bpm = 120.0;
        auto step = [&] (int startSample, int len)
        {
            std::vector<float> l (g.l.begin() + startSample, g.l.begin() + startSample + len);
            std::vector<float> r (g.r.begin() + startSample, g.r.begin() + startSample + len);
            float* io[2] = { l.data(), r.data() };
            t.ppq = startSample / sr * 2.0;
            e.process (io, 2, len, p, t);
        };
        step (0, 12000);
        auto w = e.currentWeights();
        CHECK (w[0] == 1.0, "primo quarto: Onde (peso %.3f)", w[0]);
        step (12000, 24000);   // meta' del secondo passo (36000)
        w = e.currentWeights();
        CHECK (std::abs (w[2] - 1.0) < 1e-9 && w[4] == 0.0, "secondo quarto: Creste fermo (Creste %.3f, Rumore %.3f)", w[2], w[4]);
        step (36000, 12000);   // fino all'inizio del terzo passo (48000)
        const auto wBefore = e.currentWeights();
        step (48000, 1);
        const auto wStart = e.currentWeights();
        CHECK (std::abs (wStart[2] - 1.0) < 0.001 && wStart[4] < 0.001 && std::abs (wBefore[2] - wStart[2]) < 0.001,
               "la scivolata parte da Creste senza salti (%.4f -> %.4f)", wBefore[2], wStart[2]);
        step (48001, 23999);   // meta' del terzo passo (72000)
        w = e.currentWeights();
        CHECK (std::abs (w[2] - 0.5) < 0.01 && std::abs (w[4] - 0.5) < 0.01, "meta' del terzo passo: Creste %.3f, Rumore %.3f", w[2], w[4]);
        step (72000, 24000);   // fine del terzo passo (96000)
        w = e.currentWeights();
        CHECK (w[4] > 0.999, "alla fine del terzo passo si arriva a Rumore (%.4f)", w[4]);
        step (96000, 12000);   // secondo giro: di nuovo Onde
        w = e.currentWeights();
        CHECK (w[0] == 1.0, "secondo giro: di nuovo Onde (peso %.3f)", w[0]);
    }
    {
        // Alla partenza il terreno di prima e' quello del menu; nei giri dopo e' l'ultimo passo.
        Engine e; e.prepare (sr, 2);
        TimeLine tl; parseTimes ("4", tl); e.setTimes (tl);
        TerrainLine tr; parseTerrains ("3~ 5~", tr); e.setTerrains (tr);
        Params p; p.pattern = true; p.fadeMs = 0.0; p.terrain = 1;   // menu: Gradini
        const auto g = makeGuitar (sr, 120000);
        Transport t; t.playing = true; t.hasPpq = true; t.bpm = 120.0;
        auto step = [&] (int startSample, int len)
        {
            std::vector<float> l (g.l.begin() + startSample, g.l.begin() + startSample + len);
            std::vector<float> r (g.r.begin() + startSample, g.r.begin() + startSample + len);
            float* io[2] = { l.data(), r.data() };
            t.ppq = startSample / sr * 2.0;
            e.process (io, 2, len, p, t);
        };
        step (0, 12000);       // meta' del primo passo
        auto w = e.currentWeights();
        CHECK (std::abs (w[1] - 0.5) < 0.01 && std::abs (w[2] - 0.5) < 0.01, "partenza: da Gradini (menu) a Creste (%.3f, %.3f)", w[1], w[2]);
        step (12000, 24000);   // meta' del secondo passo
        w = e.currentWeights();
        CHECK (std::abs (w[2] - 0.5) < 0.01 && std::abs (w[4] - 0.5) < 0.01, "secondo passo: da Creste a Rumore (%.3f, %.3f)", w[2], w[4]);
        step (36000, 24000);   // meta' del terzo passo (secondo giro)
        w = e.currentWeights();
        CHECK (std::abs (w[4] - 0.5) < 0.01 && std::abs (w[2] - 0.5) < 0.01 && w[1] < 1e-9,
               "secondo giro: da Rumore a Creste, Gradini non c'e' piu' (%.3f, %.3f, %.3f)", w[4], w[2], w[1]);
    }
    {
        // Dopo una pausa "~" parte dal suono pulito: il terreno entra piano per tutto il passo.
        Engine e; e.prepare (sr, 2);
        TimeLine tl; parseTimes ("4s 4", tl); e.setTimes (tl);
        TerrainLine tr; parseTerrains ("2~", tr); e.setTerrains (tr);
        Params p; p.pattern = true; p.fadeMs = 0.0;
        const auto g = makeGuitar (sr, 120000);
        Transport t; t.playing = true; t.hasPpq = true; t.bpm = 120.0;
        auto step = [&] (int startSample, int len)
        {
            std::vector<float> l (g.l.begin() + startSample, g.l.begin() + startSample + len);
            std::vector<float> r (g.r.begin() + startSample, g.r.begin() + startSample + len);
            float* io[2] = { l.data(), r.data() };
            t.ppq = startSample / sr * 2.0;
            e.process (io, 2, len, p, t);
        };
        step (0, 12000);
        CHECK (e.viewGate() < 1e-6, "pausa: il terreno tace (%.4f)", e.viewGate());
        step (12000, 24000);   // meta' del passo dopo la pausa
        auto w = e.currentWeights();
        CHECK (std::abs (e.viewGate() - 0.5) < 0.01 && w[1] == 1.0, "dopo la pausa: Gradini entra dal pulito (%.3f)", e.viewGate());
        step (36000, 11999);   // quasi alla fine del passo
        CHECK (e.viewGate() > 0.999, "alla fine del passo il terreno c'e' tutto (%.4f)", e.viewGate());
    }
    {
        // passi agli inizi giusti: 4 4 8 a 120 bpm e 48 kHz = 24000, 24000, 48000 campioni
        Engine e; e.prepare (sr, 2);
        TimeLine tl; parseTimes ("4 4 8", tl); e.setTimes (tl);
        TerrainLine tr; parseTerrains ("1 2 3", tr); e.setTerrains (tr);
        Params p; p.pattern = true;
        std::vector<int> starts;
        Transport t; t.playing = true; t.hasPpq = true; t.bpm = 120.0;
        std::vector<float> l (480, 0.1f), r (480, 0.1f);
        for (int s = 0; s < 4 * 48000; s += 480)
        {
            t.ppq = s / sr * 2.0;
            float* io[2] = { l.data(), r.data() };
            e.process (io, 2, 480, p, t);
            for (int x : e.lastStepStarts()) starts.push_back (s + x);
        }
        const std::vector<int> want { 0, 24000, 48000, 96000, 120000, 144000 };
        CHECK (starts == want, "inizi dei passi sbagliati (%d trovati)", (int) starts.size());
    }

    // ------------------------------------------------------------ pausa e Avvio
    std::printf ("rest e Start\n");
    {
        const auto g = makeGuitar (sr, 96000);
        Engine e; e.prepare (sr, 2);
        TimeLine tl; parseTimes ("4s", tl); e.setTimes (tl);
        TerrainLine tr; parseTerrains ("3", tr); e.setTerrains (tr);
        Params p; p.pattern = true; p.depth = 1.0; p.terrain = 2;
        auto out = run (e, g, p, sr, 256);
        const int L = e.latencyFor (p.qualityStages);
        double err = 0.0;
        for (int i = 4800; i < (int) g.l.size(); ++i) err = std::max (err, (double) std::abs (out.l[(size_t) i] - g.l[(size_t) (i - L)]));
        CHECK (err == 0.0, "in pausa deve passare il suono pulito (differenza %.2e)", err);

        Engine e2; e2.prepare (sr, 2);
        Params q; q.run = false; q.depth = 1.0; q.terrain = 2; q.walkDb = 12.0;
        out = run (e2, g, q, sr, 256);
        err = 0.0;
        for (int i = 4800; i < (int) g.l.size(); ++i) err = std::max (err, (double) std::abs (out.l[(size_t) i] - g.l[(size_t) (i - L)]));
        CHECK (err == 0.0, "con Avvio spento deve passare il suono pulito (differenza %.2e)", err);
    }

    // ------------------------------------------------------------ clic nei cambi
    std::printf ("cambi di terreno\n");
    {
        const auto s = makeSine (sr, 220.0, 0.25, 96000);
        double jump[2] = {};
        for (int k = 0; k < 2; ++k)
        {
            Engine e; e.prepare (sr, 2);
            TimeLine tl; parseTimes ("1", tl); e.setTimes (tl);
            TerrainLine tr; parseTerrains ("1 3 2 5", tr); e.setTerrains (tr);
            Params p; p.pattern = true; p.depth = 1.0; p.walkDb = 6.0; p.fadeMs = k == 0 ? 0.0 : 3.0; p.compensate = false;
            auto out = run (e, s, p, sr, 256);
            // salto massimo del segnale ai cambi di passo (ogni 6000 campioni) rispetto al resto
            double atStep = 0.0, elsewhere = 0.0;
            for (int i = 12000; i < 90000; ++i)
            {
                const double d = std::abs (out.l[(size_t) i] - out.l[(size_t) i - 1]);
                const int phase = i % 6000;
                if (phase < 200 || phase > 5800) atStep = std::max (atStep, d);
                else elsewhere = std::max (elsewhere, d);
            }
            jump[k] = atStep / elsewhere;
        }
        std::printf ("  salto ai cambi rispetto al resto: dissolvenza 0 ms %.2f, 3 ms %.2f\n", jump[0], jump[1]);
        CHECK (jump[1] < 1.5, "con la dissolvenza di 3 ms i cambi non devono fare salti (%.2f)", jump[1]);
    }

    // ------------------------------------------------------------ compensazione
    std::printf ("compensazione del livello\n");
    {
        const auto s = makeSine (sr, 330.0, 0.25, 4 * 48000);
        for (double walk : { -6.0, 0.0, 12.0 })
        {
            Engine e; e.prepare (sr, 2);
            Params p; p.depth = 1.0; p.walkDb = walk; p.terrain = 2;
            Stereo out = s;
            Transport t; t.playing = true; t.hasPpq = true;
            double gMin = 1e9, gMax = 0.0;
            for (int i = 0; i < (int) s.l.size(); i += 480)
            {
                float* io[2] = { out.l.data() + i, out.r.data() + i };
                t.ppq = i / sr * 2.0;
                e.process (io, 2, 480, p, t);
                if (i > 2 * 48000) { gMin = std::min (gMin, e.compensationGain()); gMax = std::max (gMax, e.compensationGain()); }
            }
            double pIn = 0.0, pOut = 0.0;
            for (int i = 2 * 48000; i < (int) s.l.size(); ++i) { pIn += s.l[(size_t) i] * s.l[(size_t) i]; pOut += out.l[(size_t) i] * out.l[(size_t) i]; }
            const double diff = 10.0 * std::log10 (pOut / pIn);
            CHECK (std::abs (diff) < 0.5, "Cammino %+.0f dB: volume d'uscita %+.2f dB rispetto all'ingresso", walk, diff);
            CHECK (db (gMax / gMin) < 0.1, "Cammino %+.0f dB: il guadagno oscilla di %.2f dB su un suono costante", walk, db (gMax / gMin));
        }
        // su note pizzicate il guadagno non deve pompare: niente salti dentro una nota
        const auto g = makeGuitar (sr, 6 * 48000);
        Engine e; e.prepare (sr, 2);
        Params p; p.depth = 1.0; p.walkDb = 6.0; p.terrain = 2;
        Stereo out = g;
        Transport t; t.playing = true; t.hasPpq = true;
        double maxStep = 0.0, prev = -1.0;
        for (int i = 0; i < (int) g.l.size(); i += 240)
        {
            float* io[2] = { out.l.data() + i, out.r.data() + i };
            t.ppq = i / sr * 2.0;
            e.process (io, 2, 240, p, t);
            if (i > 48000 && prev > 0.0) maxStep = std::max (maxStep, std::abs (db (e.compensationGain() / prev)));
            prev = e.compensationGain();
        }
        std::printf ("  note pizzicate: variazione massima del guadagno in 5 ms %.3f dB\n", maxStep);
        CHECK (maxStep < 0.3, "il guadagno di compensazione cambia troppo in fretta (%.3f dB in 5 ms)", maxStep);
    }

    // ------------------------------------------------------------ stereo
    std::printf ("stereo\n");
    {
        const auto mono = makeGuitar (sr, 48000);
        Stereo same { mono.l, mono.l };
        Engine e; e.prepare (sr, 2);
        Params p; p.depth = 1.0; p.walkDb = 6.0;
        auto out = run (e, same, p, sr, 256);
        CHECK (out.l == out.r, "canali separati, ingresso uguale e Allarga 0: uscite uguali");
        Engine e2; e2.prepare (sr, 2);
        p.spreadDeg = 30.0;
        out = run (e2, same, p, sr, 256);
        CHECK (out.l != out.r, "con Allarga le due uscite devono essere diverse");
        Engine e3; e3.prepare (sr, 2);
        p.spreadDeg = 0.0; p.stereo = StereoMode::coordinates; p.walkDb = 0.0; p.compensate = false;
        const auto st = makeSine (sr, 220.0, 0.3, 48000, 330.0);
        out = run (e3, st, p, sr, 256);
        // con Allarga 0 la forma e' la stessa nei due canali: uscita - suono pulito uguale
        const int L = e3.latencyFor (p.qualityStages);
        bool sameForm = true;
        for (int i = 24000; i < 48000; ++i)
        {
            const double fl = out.l[(size_t) i] - st.l[(size_t) (i - L)], fr = out.r[(size_t) i] - st.r[(size_t) (i - L)];
            if (std::abs (fl - fr) > 1e-6) { sameForm = false; break; }
        }
        CHECK (allFinite (out), "modo Coordinates: valori non validi");
        CHECK (sameForm, "modo Coordinates con Widen 0: la shape deve essere la stessa nei due canali");
        Engine e4; e4.prepare (sr, 1);
        auto monoOut = run (e4, mono, p, sr, 256, 120.0, true, 1);
        CHECK (allFinite (monoOut), "modo Coordinates con un canale solo: valori non validi");
    }

    std::printf ("\n%d controlli, %d errori\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
