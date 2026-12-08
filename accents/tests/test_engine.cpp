// Test numerici del motore di Accenti (senza JUCE).

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace accenti;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLITO: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static constexpr double SR = 48000.0;
static constexpr double PI = 3.141592653589793;
static constexpr int Q = 24000;   // un quarto a 120 bpm

struct Run
{
    Engine e;
    Params p;
    Transport t;
    double ppq = 0.0;
    std::vector<int> starts;
    std::vector<Onset> onsets;   // sample in campioni assoluti
    int64_t pos = 0;

    Run (const std::string& times, const std::string& acc)
    {
        e.prepare (SR, 2);
        TimeLine tl; AccentLine al;
        parseTimes (times, tl); parseAccents (acc, al);
        e.setTimes (tl); e.setAccents (al);
        t.playing = true; t.hasPpq = true; t.bpm = 120.0;
        p.startQuant = StartQuant::none;
    }

    template <typename F>
    std::vector<float> go (int total, F&& in, int block = 512)
    {
        std::vector<float> out ((size_t) total);
        std::vector<float> l ((size_t) block), r ((size_t) block);
        for (int done = 0; done < total; done += block)
        {
            const int n = std::min (block, total - done);
            for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) in (pos + i);
            float* io[2] = { l.data(), r.data() };
            t.ppq = ppq;
            e.process (io, 2, n, p, t);
            for (int s : e.lastStepStarts()) starts.push_back ((int) (pos + s));
            for (auto o : e.lastOnsets()) { o.sample += (int) pos; onsets.push_back (o); }
            for (int i = 0; i < n; ++i) out[(size_t) (done + i)] = l[(size_t) i];
            ppq += n * t.bpm / (60.0 * SR);
            pos += n;
        }
        return out;
    }
};

// colpo sintetico: corpo a 180 Hz che decade in 60 ms piu' uno schiocco a 2,3 kHz che decade in 3 ms
static double hitShape (int64_t t)
{
    if (t < 0) return 0.0;
    const double s = t / SR;
    return 0.5 * std::sin (2 * PI * 180 * s) * std::exp (-s / 0.060) + 0.3 * std::sin (2 * PI * 2300 * s) * std::exp (-s / 0.003);
}

// colpi a ogni quarto, il primo al campione 'first'
static auto hitsEvery (int period, int first = 0)
{
    return [=] (int64_t n) { if (n < first) return 0.0; return hitShape ((n - first) % period); };
}

static double rms (const std::vector<float>& y, int a, int b)
{
    double s = 0; for (int i = a; i < b; ++i) s += (double) y[(size_t) i] * y[(size_t) i];
    return std::sqrt (s / std::max (1, b - a));
}
template <typename F>
static double rmsF (F&& f, int a, int b)
{
    double s = 0; for (int i = a; i < b; ++i) { const double v = f (i); s += v * v; }
    return std::sqrt (s / std::max (1, b - a));
}
static double db (double r) { return 20.0 * std::log10 (std::max (1e-12, r)); }
static int ms (double v) { return (int) std::lround (v * 0.001 * SR); }

static void testParsers()
{
    std::printf ("[righe]\n");
    TimeLine tl; AccentLine al;
    CHECK (parseTimes ("4 2 2t 1/2 4s", tl) && tl.size == 5, "tempi validi");
    CHECK (std::abs (tl.steps[2].len16 - 4.0 / 3.0) < 1e-12 && tl.steps[4].rest, "terzina e s");
    CHECK (parseAccents ("> . - >>", al) && al.size == 5, "accenti validi (%d)", al.size);
    CHECK (al.steps[0] == Accent::strong && al.steps[1] == Accent::weak && al.steps[2] == Accent::normal && al.steps[4] == Accent::strong, "simboli");
    auto d = describeAccents ("> . 4 x s <");
    for (auto& i : d) std::printf ("    %-4s %s %s\n", i.text.c_str(), i.ok ? "ok " : "ERR", i.what.c_str());
    CHECK (d.size() == 6 && d[0].ok && d[1].ok && ! d[2].ok && ! d[3].ok && ! d[4].ok && ! d[5].ok, "errori accenti");
    auto dt = describeTimes ("4 2t > 1r 6.5 x 4s");
    for (auto& i : dt) std::printf ("    %-4s %s %s\n", i.text.c_str(), i.ok ? "ok " : "ERR", i.what.c_str());
    CHECK (dt.size() == 7 && dt[0].ok && dt[1].ok && ! dt[2].ok && ! dt[3].ok && dt[4].ok && ! dt[5].ok && dt[6].ok, "errori tempi");
    CHECK (formatSixteenths (6.5) == "6½", "frazioni %s", formatSixteenths (6.5).c_str());
    CHECK (! parseAccents ("4", al) && al.size == 5, "riga sbagliata tiene la precedente");
}

// Assegnazione degli accenti ai colpi, compresi i colpi un po' in anticipo e i passi azzerati.
static void testAssign()
{
    std::printf ("[accenti assegnati ai colpi]\n");
    {
        Run r ("4", "> . -");
        r.go (Q * 6, hitsEvery (Q));
        std::string got;
        for (auto& o : r.onsets) got += std::to_string (o.accent);
        std::printf ("    6 colpi a tempo: accenti %s (atteso 012012)\n", got.c_str());
        CHECK (got == "012012", "sequenza");
        int worst = 0;
        for (size_t i = 0; i < r.onsets.size(); ++i) worst = std::max (worst, std::abs (r.onsets[i].sample - (int) i * Q));
        std::printf ("    ritardo massimo del riconoscimento: %d campioni (%.3f ms)\n", worst, worst * 1000.0 / SR);
        CHECK (r.onsets.size() == 6 && worst <= 5, "riconoscimento entro 0,1 ms");
    }
    {
        // colpi 10 ms prima del passo: appartengono al passo che sta per iniziare
        Run r ("4", "> .");
        r.go (Q * 5, hitsEvery (Q, Q - ms (10)));
        std::string got;
        for (auto& o : r.onsets) got += std::to_string (o.accent);
        std::printf ("    colpi 10 ms in anticipo: accenti %s (atteso 10101)\n", got.c_str());
        CHECK (got == "10101", "anticipo");
    }
    {
        // 4 4s: la riga degli accenti avanza solo sui passi suonati
        Run r ("4 4s 4", "> . -");
        r.go (Q * 6, hitsEvery (Q));
        std::string got;
        for (auto& o : r.onsets) got += std::to_string (o.accent);
        std::printf ("    tempi 4 4s 4, accenti > . -: %s (atteso 021220, il passo s vale 2)\n", got.c_str());
        CHECK (got == "021220", "sfasamento con s");
    }
}

// Riconoscimento su segnali piu' realistici: sedicesimi tutti uguali sopra le code della cassa,
// basso a sedicesimi, pennate di chitarra con le code sovrapposte (con il rumore del dito e del plettro). Niente colpi falsi su note tenute e rumore.
static double realSignal (int sig, int64_t n, std::mt19937& rng)
{
    std::uniform_real_distribution<double> u (-1, 1);
    const double tt = n / SR, six = 0.125; const int k = (int) (tt / six) % 16; const double tl = std::fmod (tt, six);
    double v = 0;
    if (sig == 0)
    {
        if (k == 0 || k == 6 || k == 10) v += 0.8 * std::exp (-tl * 9.0) * std::sin (2 * PI * 55 * tl);
        if (k == 4 || k == 12) v += 0.45 * std::exp (-tl * 18.0) * u (rng);
        v += 0.22 * std::exp (-tl * 45.0) * u (rng);
    }
    else if (sig == 1)
    {
        const double f = 55.0 * (k % 4 == 2 ? 2 : 1);
        for (int h = 1; h <= 8; ++h) v += std::exp (-tl * (4.0 + 3.0 * h)) / h * std::sin (2 * PI * h * f * tl);
        v *= 0.6 * std::min (1.0, tl / 0.0015) * std::min (1.0, (six - tl) / 0.003);
        v += 0.08 * u (rng) * std::exp (-tl / 0.0012);   // dito sulla corda
    }
    else if (sig == 2)
    {
        const double fs[4] = { 110, 164.81, 220, 277.18 };
        for (int back = 0; back < 4; ++back)
        {
            const double tb = tl + back * six;
            for (int nn = 0; nn < 4; ++nn)
            {
                const double t0 = tb - nn * 0.004;
                if (t0 < 0) continue;
                for (int h = 1; h <= 14; ++h) v += 0.25 * std::exp (-t0 * (6 + 2.5 * h)) / h * std::sin (2 * PI * h * fs[nn] * t0) * std::min (1.0, t0 / 0.001);
                if (back == 0 && nn == 0) v += 0.2 * u (rng) * std::exp (-t0 / 0.0015);   // plettro
            }
        }
    }
    else if (sig == 3) v = 0.5 * std::sin (2 * PI * 220 * tt + 3 * std::sin (2 * PI * 5.5 * tt)) * (0.8 + 0.2 * std::sin (2 * PI * 3 * tt));
    else if (sig == 4) v = 0.3 * u (rng);
    else v = 0.7 * std::sin (2 * PI * 41.2 * tt) + 0.2 * std::sin (2 * PI * 82.4 * tt);
    return v;
}

static void testDetection()
{
    std::printf ("[riconoscimento su segnali realistici, soglia 3, 4,5 e 6 dB]\n");
    const char* names[] = { "batteria a sedicesimi con cassa e rullante", "basso a sedicesimi", "chitarra a sedicesimi",
                            "nota tenuta con vibrato", "rumore costante", "basso tenuto a 41 Hz" };
    for (double thr : { 3.0, 4.5, 6.0 })
    for (int sig = 0; sig < 6; ++sig)
    {
        Run r ("1", ">");
        r.p.thresholdDb = thr;
        std::mt19937 rng (1);
        r.go ((int) SR * 4, [&] (int64_t n) { return realSignal (sig, n, rng); }, 256);
        int late = 0;
        for (auto& o : r.onsets) late = std::max (late, std::abs (o.sample - (int) std::lround (o.sample / 6000.0) * 6000));
        std::printf ("    %.1f dB  %-44s %2zu colpi (attesi %s), scarto massimo dal sedicesimo %.2f ms\n", thr, names[sig], r.onsets.size(),
                     sig < 3 ? "32" : "al massimo 1", late * 1000.0 / SR);
        if (sig < 3) CHECK (r.onsets.size() == 32 && late < ms (1), "tutti i sedicesimi");
        else CHECK (r.onsets.size() <= 1, "nessun colpo falso");
    }
}

// Guadagni dell'attacco e della coda misurati sull'uscita rispetto all'ingresso ritardato.
static void testShapes()
{
    std::printf ("[attacco e coda]\n");
    struct Case { double a, tl; };
    for (auto c : { Case { 6, 0 }, Case { -6, -3 }, Case { 3, 6 }, Case { -12, 0 } })
    {
        Run r ("4", ">");
        r.p.precision = true;
        r.p.shapes[0] = { c.a, c.tl, 0 };
        auto in = hitsEvery (Q);
        auto y = r.go (Q * 4, in);
        const int L = r.e.currentLatency();
        double worstA = 0, worstT = 0;
        for (int h = 1; h < 4; ++h)
        {
            const int s = h * Q;
            auto x = [&] (int i) { return in (i - L); };
            const double ga = db (rms (y, s + L, s + L + ms (10)) / rmsF (x, s + L, s + L + ms (10)));
            const double gt = db (rms (y, s + L + ms (30), s + L + ms (200)) / rmsF (x, s + L + ms (30), s + L + ms (200)));
            worstA = std::max (worstA, std::abs (ga - c.a));
            worstT = std::max (worstT, std::abs (gt - c.tl));
        }
        std::printf ("    attacco %+5.1f dB coda %+5.1f dB: errore massimo attacco %.3f dB, coda %.3f dB\n", c.a, c.tl, worstA, worstT);
        CHECK (worstA < 0.5 && worstT < 0.5, "guadagni entro 0,5 dB");
    }
    // senza precisione: misura dal primo campione del colpo, per confronto
    for (bool prec : { false, true })
    {
        Run r ("4", ">");
        r.p.precision = prec;
        r.p.shapes[0] = { 6, 0, 0 };
        auto in = hitsEvery (Q);
        auto y = r.go (Q * 4, in);
        const int L = r.e.currentLatency();
        auto x = [&] (int i) { return in (i - L); };
        double g1 = 0, g3 = 0;
        for (int h = 1; h < 4; ++h)
        {
            const int s = h * Q + L;
            g1 += db (rms (y, s, s + ms (1)) / rmsF (x, s, s + ms (1))) / 3;
            g3 += db (rms (y, s, s + ms (3)) / rmsF (x, s, s + ms (3))) / 3;
        }
        std::printf ("    precisione %s: primo millisecondo %+.2f dB, primi 3 ms %+.2f dB (atteso +6)\n", prec ? "accesa" : "spenta", g1, g3);
        if (prec) CHECK (std::abs (g1 - 6) < 0.5 && std::abs (g3 - 6) < 0.5, "con precisione l'attacco e' preso dal primo campione");
        else CHECK (g1 < 5.8, "senza precisione il primo millisecondo e' preso solo in parte (atteso)");
    }
}

static void testLength()
{
    std::printf ("[lunghezza]\n");
    for (double len : { 20.0, 50.0, 120.0 })
    {
        Run r ("4", ">");
        r.p.precision = true;
        r.p.shapes[0] = { 0, 0, len };
        auto in = hitsEvery (Q);
        auto y = r.go (Q * 4, in);
        const int L = r.e.currentLatency();
        // ultimo campione sopra -60 dB del colpo dopo la chiusura
        double worstClose = 0, before = 0;
        for (int h = 1; h < 4; ++h)
        {
            const int s = h * Q + L;
            int last = s;
            for (int i = s; i < s + Q - ms (5); ++i) if (std::abs (y[(size_t) i]) > 0.0005) last = i;
            worstClose = std::max (worstClose, (last - s) * 1000.0 / SR);
            auto x = [&] (int i) { return in (i - L); };
            before = std::max (before, std::abs (db (rms (y, s + ms (len - 6), s + ms (len - 1)) / rmsF (x, s + ms (len - 6), s + ms (len - 1)))));
        }
        std::printf ("    lunghezza %5.0f ms: suono finito a %.2f ms dal colpo (atteso entro %.0f + 5 di chiusura), prima della chiusura scarto %.3f dB\n",
                     len, worstClose, len, before);
        CHECK (worstClose <= len + 5.1 && worstClose >= len, "chiusura al momento giusto");
        CHECK (before < 0.01, "prima della chiusura invariato");
    }
}

static void testRest()
{
    std::printf ("[step muted s]\n");
    for (bool prec : { false, true })
    {
        // sinusoide continua: passo s a zero con dissolvenze senza scatti
        Run r ("4 4s", "-");
        r.p.precision = prec;
        auto sine = [] (int64_t n) { return 0.5 * std::sin (2 * PI * 220 * n / SR); };
        auto y = r.go (Q * 4, sine);
        const int L = r.e.currentLatency();
        double inRest = 0, jump = 0, played = 0;
        for (int c = 0; c < 2; ++c)
        {
            for (int i = Q * (2 * c + 1) + ms (3.1); i < Q * (2 * c + 2) - ms (3.1); ++i) inRest = std::max (inRest, (double) std::abs (y[(size_t) (i + L)]));
            for (int i = Q * 2 * c + (c == 0 ? 0 : 0); i < Q * (2 * c + 1); ++i) played = std::max (played, std::abs (y[(size_t) (i + L)] - sine (i)));
        }
        for (size_t i = 1; i < y.size(); ++i) jump = std::max (jump, (double) std::abs (y[i] - y[i - 1]));
        const double sineMax = 0.5 * 2 * PI * 220 / SR;
        // colpo all'inizio del passo dopo il passo s: deve restare intero
        Run h ("4 4s", "-");
        h.p.precision = prec;
        auto in = hitsEvery (Q);
        auto yh = h.go (Q * 4, in);
        double hitErr = 0;
        for (int i = 2 * Q; i < 2 * Q + ms (20); ++i) hitErr = std::max (hitErr, std::abs (yh[(size_t) (i + L)] - in (i)));
        std::printf ("    precisione %s: passo s a %.2g tra le dissolvenze, salto massimo %.4f (sinusoide %.4f), passo suonato scarto %.2g, "
                     "colpo dopo il passo s scarto %.2g\n", prec ? "accesa" : "spenta", inRest, jump, sineMax, played, hitErr);
        CHECK (inRest == 0.0, "step muted a zero");
        CHECK (jump < 1.5 * sineMax, "dissolvenza senza scatti");
        CHECK (played < 1e-6, "step suonato invariato, dal suo primo campione");
        CHECK (hitErr < 1e-6, "colpo dopo il step s intero");
    }
}

static void testNeutral()
{
    std::printf ("[- e valori a zero non cambiano il sound]\n");
    for (bool prec : { false, true })
    {
        Run r ("4 2 2", "- > .");
        r.p.precision = prec;
        r.p.shapes[0] = { 0, 0, 0 };
        r.p.shapes[1] = { 0, 0, 0 };
        auto in = hitsEvery (Q / 2);
        auto y = r.go (Q * 8, in);
        const int L = r.e.currentLatency();
        double e = 0, peak = 0;
        for (int i = L; i < Q * 8; ++i) { e = std::max (e, std::abs (y[(size_t) i] - in (i - L))); peak = std::max (peak, std::abs (in (i))); }
        const double edb = db ((peak + e) / peak);
        std::printf ("    precisione %s: %zu colpi, scarto massimo %.2g (%.5f dB del picco)\n", prec ? "accesa" : "spenta", r.onsets.size(), e, edb);
        CHECK (edb < 0.01 && r.onsets.size() >= 15, "invariato entro 0,01 dB");
    }
}

static void testLatency()
{
    std::printf ("[latenza dichiarata e reale]\n");
    for (bool prec : { false, true })
    {
        Run r ("4", "-");
        r.p.precision = prec;
        auto imp = [] (int64_t n) { return n == 5000 ? 1.0 : 0.0; };
        auto y = r.go (12000, imp);
        int at = -1; for (int i = 0; i < 12000; ++i) if (std::abs (y[(size_t) i]) > 0.5) { at = i; break; }
        std::printf ("    precisione %s: dichiarata %d campioni, misurata %d\n", prec ? "accesa" : "spenta", r.e.latencyFor (prec), at - 5000);
        CHECK (at - 5000 == r.e.latencyFor (prec) && r.e.currentLatency() == r.e.latencyFor (prec), "latenza esatta");
    }
    CHECK (Engine().latencyFor (true) == 96, "2 ms a 48 kHz");
    // cambio della precisione mentre suona: nessuno scatto
    Run r ("4", "-");
    auto sine = [] (int64_t n) { return 0.5 * std::sin (2 * PI * 220 * n / SR); };
    auto y1 = r.go (Q, sine);
    r.p.precision = true;
    auto y2 = r.go (Q, sine);
    double jump = 0;
    for (size_t i = 1; i < y2.size(); ++i) jump = std::max (jump, (double) std::abs (y2[i] - y2[i - 1]));
    jump = std::max (jump, (double) std::abs (y2[0] - y1.back()));
    std::printf ("    precisione accesa durante il suono: salto massimo %.4f (sinusoide %.4f)\n", jump, 0.5 * 2 * PI * 220 / SR);
    CHECK (jump < 1.5 * 0.5 * 2 * PI * 220 / SR, "cambio di latenza senza scatti");
}

static void testTempoRamp()
{
    std::printf ("[tempi esatti con il tempo che cambia]\n");
    Run r ("4 2 2t 3", "> .");
    const int block = 256, total = 48000 * 12;
    double maxErr = 0, ppq = 0;
    std::vector<float> l (block), rr (block);
    size_t count = 0;
    for (int done = 0; done < total; done += block)
    {
        const double bpm = 90.0 + 60.0 * done / total;
        r.t.bpm = bpm; r.t.ppq = ppq;
        std::fill (l.begin(), l.end(), 0.0f); std::fill (rr.begin(), rr.end(), 0.0f);
        float* io[2] = { l.data(), rr.data() };
        r.e.process (io, 2, block, r.p, r.t);
        const double dq = bpm / (60.0 * SR);
        for (int s : r.e.lastStepStarts())
        {
            const double q = ppq + s * dq;
            const double cyc = (4 + 2 + 4.0 / 3 + 3) / 4.0;
            const double b[] = { 0, 1.0, 1.5, 1.5 + 1.0 / 3 };
            double best = 1e9;
            const double c = std::floor (q / cyc + 1e-9);
            for (int k = -1; k <= 1; ++k) for (double bb : b) best = std::min (best, std::abs (q - ((c + k) * cyc + bb)));
            maxErr = std::max (maxErr, best / dq);
            ++count;
        }
        ppq += block * dq;
    }
    std::printf ("    %zu passi da 90 a 150 bpm, distanza massima dal confine teorico: %.3f campioni\n", count, maxErr);
    CHECK (maxErr < 1.0 && count >= 34, "confini esatti al campione");
}

static void testAvvio()
{
    std::printf ("[Avvio]\n");
    {
        Run r ("4", "> .");
        r.p.run = false;
        r.p.precision = true;
        auto in = hitsEvery (Q);
        auto y = r.go (Q * 3, in);
        double e = 0; for (int i = 0; i < Q * 3; ++i) e = std::max (e, std::abs (y[(size_t) i] - in (i - 96)));
        std::printf ("    Avvio spento: scarto dall'ingresso %.2g, colpi riconosciuti %zu\n", e, r.onsets.size());
        CHECK (e < 1e-6 && r.onsets.empty(), "Avvio spento = originale");
    }
    {
        // spento a meta' di un colpo amplificato: l'inviluppo torna a 1 in 5 ms senza scatti
        Run r ("4", ">");
        r.p.shapes[0] = { 12, 12, 0 };
        auto sine = [] (int64_t n) { return 0.1 * std::sin (2 * PI * 220 * n / SR) + (n == 100 ? 0.0 : 0.0); };
        auto click = [&] (int64_t n) { return n < Q ? hitShape (n) * 0.2 + sine (n) : sine (n); };
        auto y1 = r.go (Q, click);
        r.p.run = false;
        auto y2 = r.go (Q, click);
        double jump = 0; for (size_t i = 1; i < y2.size(); ++i) jump = std::max (jump, (double) std::abs (y2[i] - y2[i - 1]));
        double after = 0; for (int i = ms (6); i < Q; ++i) after = std::max (after, std::abs (y2[(size_t) i] - sine (Q + i)));
        std::printf ("    Avvio spento durante +12 dB: salto massimo %.4f, dopo 6 ms scarto %.2g\n", jump, after);
        CHECK (after < 1e-6 && jump < 4 * 0.1 * 2 * PI * 220 / SR, "ritorno pulito");
    }
    {
        Run r ("4", "> .");
        r.p.run = false; r.p.refStart = true; r.p.startQuant = StartQuant::sixteenth;
        auto z = [] (int64_t) { return 0.0; };
        r.go (2400, z, 2400);
        r.p.run = true;
        r.go (Q * 3, z, 64);
        std::printf ("    quantizza 1/16, riferimento avvio: acceso a 0,1 quarti, primo passo a %d (atteso 6000), poi %d (atteso 30000)\n",
                     r.starts.empty() ? -1 : r.starts[0], r.starts.size() > 1 ? r.starts[1] : -1);
        CHECK (r.starts.size() > 1 && r.starts[0] == 6000 && r.starts[1] == 30000, "quantizza 1/16");
    }
    {
        Run r ("4", "> .");
        r.p.run = false; r.p.startQuant = StartQuant::bar;
        auto z = [] (int64_t) { return 0.0; };
        r.go (2400, z, 2400);
        r.p.run = true;
        r.go (Q * 6, z, 64);
        std::printf ("    quantizza 1 battuta, riferimento brano: primo passo a %d (atteso 96000)\n", r.starts.empty() ? -1 : r.starts[0]);
        CHECK (! r.starts.empty() && r.starts[0] == 96000, "quantizza battuta");
    }
    {
        Run r ("4", "> .");
        r.t.playing = false; r.t.hasPpq = false;
        r.go (Q * 3, [] (int64_t) { return 0.0; });
        CHECK (r.starts.size() == 3 && r.starts[1] == Q, "orologio interno (%zu)", r.starts.size());
    }
}

static void testStress()
{
    std::printf ("[stress]\n");
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> u (0, 1);
    const char* timesL[] = { "4", "1 1 2", "1/8 1/8 3t", "64", "2s 1 3t 1/2", "0.125", "4s" };
    const char* accL[] = { ">", "> . -", ".", "-", ">>..-", "...>" };
    Engine e;
    e.prepare (44100, 2);
    Params p; Transport t;
    double ppq = 0, peak = 0; bool bad = false;
    std::vector<float> l (4096), r (4096);
    for (int it = 0; it < 4000; ++it)
    {
        if (it % 40 == 0)
        {
            TimeLine tl; AccentLine al;
            parseTimes (timesL[rng() % 7], tl); parseAccents (accL[rng() % 6], al);
            e.setTimes (tl); e.setAccents (al);
            for (auto& s : p.shapes) s = { u (rng) * 48 - 24, u (rng) * 48 - 24, u (rng) < 0.5 ? 0.0 : u (rng) * 500 };
            p.attackMs = 1 + u (rng) * 199; p.thresholdDb = 1 + u (rng) * 39;
            p.precision = u (rng) < 0.5; p.mix = u (rng); p.outGain = u (rng) * 4;
            p.run = u (rng) < 0.85; p.refStart = u (rng) < 0.5; p.startQuant = (StartQuant) (rng() % 3);
            t.bpm = 30 + u (rng) * 270; t.playing = u (rng) < 0.8; t.hasPpq = u (rng) < 0.9;
            if (u (rng) < 0.3) ppq = u (rng) * 1000;
        }
        const int n = 1 + (int) (rng() % 4096);
        const bool burst = u (rng) < 0.5;
        for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) ((u (rng) * 2 - 1) * (burst && i % 700 < 30 ? 1.0 : 0.05));
        if (it % 97 == 0) l[0] = std::nanf ("");
        if (it % 89 == 0) r[0] = INFINITY;
        t.ppq = ppq;
        float* io[2] = { l.data(), r.data() };
        e.process (io, 2, n, p, t);
        for (int i = 0; i < n; ++i)
        {
            if (! std::isfinite (l[(size_t) i]) || ! std::isfinite (r[(size_t) i])) bad = true;
            else peak = std::max (peak, (double) std::abs (l[(size_t) i]));
        }
        if (t.playing) ppq += n * t.bpm / (60.0 * 44100);
    }
    std::printf ("    4000 blocchi casuali con NaN e infinito: %s, picco in uscita %.2f\n", bad ? "NaN/inf trovati" : "nessun NaN", peak);
    CHECK (! bad, "niente NaN");
    CHECK (peak <= 4.0 * 16.0 + 1e-3, "uscita limitata (volume 4 per +24 dB)");
    // cambio di frequenza di campionamento
    for (double sr : { 22050.0, 44100.0, 96000.0, 192000.0 })
    {
        e.prepare (sr, 1);
        CHECK (e.latencyFor (true) == (int) std::lround (0.002 * sr), "latenza a %g", sr);
    }
}

int main()
{
    testParsers();
    testAssign();
    testDetection();
    testShapes();
    testLength();
    testRest();
    testNeutral();
    testLatency();
    testTempoRamp();
    testAvvio();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
