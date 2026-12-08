// Test numerici del motore di Nastro (senza JUCE).

#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace nastro;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLITO: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static constexpr double SR = 48000.0;

struct Run
{
    Engine e;
    Params p;
    Transport t;
    double ppq = 0.0;
    std::vector<int> starts;   // inizi dei passi, in campioni assoluti
    int64_t pos = 0;

    Run (const std::string& times, const std::string& speeds)
    {
        e.prepare (SR, 2);
        TimeLine tl; SpeedLine sl;
        parseTimes (times, tl); parseSpeeds (speeds, sl);
        e.setTimes (tl); e.setSpeeds (sl);
        t.playing = true; t.hasPpq = true; t.bpm = 120.0;
        p.fadeMs = 0.0;
    }

    // elabora in blocchi; in = funzione del campione assoluto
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
            for (int i = 0; i < n; ++i) out[(size_t) (done + i)] = l[(size_t) i];
            ppq += n * t.bpm / (60.0 * SR);
            pos += n;
        }
        return out;
    }
};

static double freqOf (const std::vector<float>& y, int a, int b)
{
    // frequenza dagli attraversamenti dello zero con interpolazione lineare
    double first = -1, last = -1; int count = 0;
    for (int i = a + 1; i < b; ++i)
        if (y[(size_t) i - 1] < 0 && y[(size_t) i] >= 0)
        {
            const double fr = y[(size_t) i - 1] / (y[(size_t) i - 1] - y[(size_t) i]);
            const double x = i - 1 + fr;
            if (first < 0) first = x; else ++count;
            last = x;
        }
    return count > 0 ? count * SR / (last - first) : 0.0;
}

static double rms (const std::vector<float>& y, int a, int b)
{
    double s = 0; for (int i = a; i < b; ++i) s += (double) y[(size_t) i] * y[(size_t) i];
    return std::sqrt (s / std::max (1, b - a));
}

static void testParsers()
{
    std::printf ("[righe]\n");
    TimeLine tl; SpeedLine sl;
    CHECK (parseTimes ("4 2 2t 1/2 4s", tl) && tl.size == 5, "tempi validi");
    CHECK (std::abs (tl.steps[2].len16 - 4.0 / 3.0) < 1e-12 && tl.steps[4].rest, "terzina e s");
    CHECK (std::abs (timesSum16 (tl) - (4 + 2 + 4.0 / 3 + 0.5 + 4)) < 1e-12, "somma");
    CHECK (parseSpeeds ("1 0,5 2 0 1r 0.5r 0~ 1~ ~2 1.5r~", sl) && sl.size == 10, "velocità valide (%d)", sl.size);
    CHECK (std::abs (sl.steps[1].value - 0.5) < 1e-12, "virgola decimale");
    CHECK (sl.steps[4].reverse && ! sl.steps[4].glide && sl.steps[6].glide && sl.steps[6].value == 0.0, "r e ~");
    CHECK (sl.steps[9].reverse && sl.steps[9].glide, "r e ~ insieme");
    auto d = describeSpeeds ("1 0.5 2 0~ 1r x 3s -1 1rr 1.5");
    for (auto& i : d) std::printf ("    %-6s %s %s\n", i.text.c_str(), i.ok ? "ok " : "ERR", i.what.c_str());
    CHECK (d.size() == 10 && d[5].ok == false && d[6].ok == false && d[7].ok == false && d[8].ok == false && d[9].ok, "errori speeds");
    auto dt = describeTimes ("4 2t 1r 0~ 6.5 x 4s");
    for (auto& i : dt) std::printf ("    %-6s %s %s\n", i.text.c_str(), i.ok ? "ok " : "ERR", i.what.c_str());
    CHECK (dt[2].ok == false && dt[3].ok == false && dt[5].ok == false && dt[4].ok && dt[6].ok, "errori tempi");
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (4.0 / 3.0) == "1⅓", "frazioni: %s %s", formatSixteenths (6.5).c_str(), formatSixteenths (4.0 / 3).c_str());
    CHECK (! parseSpeeds ("abc", sl) && sl.size == 10, "riga vuota tiene la precedente");
}

// Rampa in ingresso: l'uscita e' la posizione di lettura.
static void testReadPositions()
{
    std::printf ("[posizioni di lettura con una rampa]\n");
    // 1 sedicesimo = 6000 campioni a 120 bpm. Passi di un quarto = 24000.
    const int Lq = 24000;
    Run r ("4", "1 0.5 2 0 1r 0.5r 0~ 1~ 2~ 1");
    r.p.glide = 1.0;   // scivolata su tutto il passo
    auto ramp = [] (int64_t n) { return (double) n; };
    auto y = r.go (Lq * 10, ramp);
    CHECK (r.starts.size() == 10, "10 passi (%zu)", r.starts.size());
    for (size_t i = 0; i < r.starts.size(); ++i) CHECK (r.starts[i] == (int) i * Lq, "passo %zu a %d", i, r.starts[i]);

    auto at = [&] (int step, int t) { return (double) y[(size_t) (step * Lq + t)]; };
    double e1 = 0, e05 = 0, e2 = 0, er = 0, er05 = 0, eg = 0, eg1 = 0, eg2 = 0;
    for (int t = 0; t < Lq; t += 7)
    {
        const double S = 0;
        e1 = std::max (e1, std::abs (at (0, t) - (S + t)));
        const double S1 = Lq;
        if (t >= 4) e05 = std::max (e05, std::abs (at (1, t) - (S1 + 0.5 * t)));
        const double S2 = 2.0 * Lq;
        // 2: parte da S - (L + 16*2 + 2) e finisce al presente meno 34
        e2 = std::max (e2, std::abs (at (2, t) - (S2 - (Lq + 34) + 2.0 * t)));
        const double S4 = 4.0 * Lq;
        er = std::max (er, std::abs (at (4, t) - (S4 - t)));
        const double S5 = 5.0 * Lq;
        if (t >= 2) er05 = std::max (er05, std::abs (at (5, t) - (S5 - 0.5 * t)));
        // 0~ da -0.5 (fine del passo 0.5r) a 0: I(t) = -0.5 t + 0.25 t^2/L
        const double S6 = 6.0 * Lq;
        const double s6 = -0.5 + 0.5 * t / Lq;
        if (t >= 2 && std::abs (s6) > 0.1) eg = std::max (eg, std::abs (at (6, t) - (S6 - 0.5 * t + 0.25 * (double) t * t / Lq)));
        // 1~ da 0 a 1: I = t^2/(2L), resta indietro
        const double S7 = 7.0 * Lq;
        if (t > Lq / 4) eg1 = std::max (eg1, std::abs (at (7, t) - (S7 + (double) t * t / (2.0 * Lq))));
        // 2~ da 1 a 2: f(t) = t^2/(2L) massimo a L: lag0 = L/2 + 34
        const double S8 = 8.0 * Lq;
        eg2 = std::max (eg2, std::abs (at (8, t) - (S8 - (Lq / 2.0 + 34) + t + (double) t * t / (2.0 * Lq))));
    }
    double z = 0; for (int t = 0; t < Lq; ++t) z = std::max (z, std::abs (at (3, t)));
    std::printf ("    errore massimo in campioni: 1 %.2g, 0.5 %.2g, 2 %.2g, 1r %.2g, 0.5r %.2g, 0~ %.2g, 1~ %.2g, 2~ %.2g; fermo: max |y| %.3g\n",
                 e1, e05, e2, er, er05, eg, eg1, eg2, z);
    CHECK (e1 < 1e-3, "speeds 1 = present");
    CHECK (e05 < 0.05 && er < 1e-3 && er05 < 0.05, "0.5 e reverse");
    CHECK (e2 < 0.05 && eg2 < 0.05, "2 e 2~ (sinc)");
    CHECK (eg < 0.05 && eg1 < 0.05, "scivolate");
    CHECK (z == 0.0, "speeds 0 = silenzio");
    // fine del passo veloce: ultimo campione 34 + (2 - 1) = 35 campioni dietro il presente
    const double endLag = (2.0 * Lq + Lq - 1) - at (2, Lq - 1);
    const double endLag2 = (8.0 * Lq + Lq - 1) - at (8, Lq - 1);
    std::printf ("    fine del passo a 2: %.3f campioni dietro il presente; 2~: %.3f\n", endLag, endLag2);
    CHECK (std::abs (endLag - 35.0) < 0.1 && std::abs (endLag2 - 35.0) < 0.1, "finisce al presente");
    std::printf ("    lettura piu' avanzata rispetto al presente: %.0f campioni (deve essere <= 0)\n", r.e.maxFutureRead());
    CHECK (r.e.maxFutureRead() <= 0.0, "mai il futuro");
    // riallineamento: il passo 9 (velocita' 1) torna al presente
    CHECK (std::abs (at (9, 100) - (9.0 * Lq + 100)) < 1e-3, "riallineamento al presente");
}

static void testPitch()
{
    std::printf ("[altezza su una sinusoide a 440 Hz]\n");
    const int Lq = 96000;  // una battuta = 2 s
    Run r ("16", "1 0.5 2 1.5 0.75 1r 1.25r");
    r.p.fadeMs = 3.0;
    auto sine = [] (int64_t n) { return 0.5 * std::sin (2 * 3.141592653589793 * 440.0 * n / SR); };
    auto y = r.go (Lq * 7, sine);
    const double sp[] = { 1, 0.5, 2, 1.5, 0.75, 1, 1.25 };
    for (int i = 0; i < 7; ++i)
    {
        const double f = freqOf (y, i * Lq + 2000, (i + 1) * Lq - 2000);
        const double cents = 1200 * std::log2 (f / (440.0 * sp[i]));
        std::printf ("    velocità %-5s atteso %6.1f Hz, misurato %8.3f Hz (%+.3f cent)\n",
                     formatSpeed (sp[i]).c_str(), 440 * sp[i], f, cents);
        CHECK (std::abs (cents) < 1.0, "altezza velocità %g", sp[i]);
    }
}

static void testAntialias()
{
    std::printf ("[anti-aliasing a speeds 2]\n");
    const int Lq = 96000;
    for (double f0 : { 5000.0, 9000.0, 15000.0 })
    {
        double res[2];
        for (int aa = 0; aa < 2; ++aa)
        {
            Run r ("16", "2");
            r.p.antialias = aa == 1;
            auto sine = [f0] (int64_t n) { return 0.5 * std::sin (2 * 3.141592653589793 * f0 * n / SR); };
            auto y = r.go (Lq, sine);
            res[aa] = 20 * std::log10 (std::max (1e-9, rms (y, 60000, Lq - 2000)) / (0.5 / std::sqrt (2.0)));
        }
        const double out = 2 * f0, alias = out > 24000 ? 48000 - out : out;
        std::printf ("    %5.0f Hz -> %5.0f Hz%s: senza filtro %+6.1f dB, con filtro %+6.1f dB\n",
                     f0, alias, out > 24000 ? " (alias)" : "", res[0], res[1]);
        if (out > 24000) CHECK (res[1] < -60.0, "alias attenuato a %g Hz", f0);
        if (f0 == 5000.0) CHECK (std::abs (res[1]) < 0.5, "banda passante");
    }
}

static void testTempoRamp()
{
    std::printf ("[tempi esatti con il tempo che cambia]\n");
    Run r ("4 2 2t 3", "1 0.5");
    // rampa di tempo da 90 a 150 bpm: ppq integrato blocco per blocco
    const int block = 256, total = 48000 * 12;
    std::vector<double> ppqAt;   // ppq all'inizio di ogni blocco
    double maxErr = 0;
    std::vector<float> l (block), rr (block);
    double ppq = 0;
    std::vector<int> starts;
    for (int done = 0; done < total; done += block)
    {
        const double bpm = 90.0 + 60.0 * done / total;
        r.t.bpm = bpm; r.t.ppq = ppq;
        float* io[2] = { l.data(), rr.data() };
        std::fill (l.begin(), l.end(), 0.0f); std::fill (rr.begin(), rr.end(), 0.0f);
        r.e.process (io, 2, block, r.p, r.t);
        const double dq = bpm / (60.0 * SR);
        // confini attesi dentro il blocco
        for (int s : r.e.lastStepStarts())
        {
            const double q = ppq + s * dq;
            // confine di passo piu' vicino
            const double cyc = (4 + 2 + 4.0 / 3 + 3) / 4.0;
            const double b[] = { 0, 1.0, 1.5, 1.5 + 1.0 / 3 };
            double best = 1e9;
            const double c = std::floor (q / cyc + 1e-9);
            for (int k = -1; k <= 1; ++k) for (double bb : b) best = std::min (best, std::abs (q - ((c + k) * cyc + bb)));
            maxErr = std::max (maxErr, best / dq);   // in campioni
            starts.push_back (done + s);
        }
        ppq += block * dq;
    }
    std::printf ("    %zu passi, distanza massima dal confine teorico: %.3f campioni\n", starts.size(), maxErr);
    CHECK (maxErr < 1.0, "confini esatti al campione");
    CHECK (starts.size() >= 34, "abbastanza steps");
}

static void testAvvio()
{
    std::printf ("[Avvio]\n");
    // Avvio spento: suono pulito
    {
        Run r ("4", "0.5");
        r.p.run = false; r.p.fadeMs = 3.0;
        auto sine = [] (int64_t n) { return 0.5 * std::sin (n * 0.05); };
        auto y = r.go (24000, sine);
        double e = 0; for (int i = 0; i < 24000; ++i) e = std::max (e, std::abs (y[(size_t) i] - sine (i)));
        std::printf ("    Avvio spento: differenza massima dall'ingresso %.2g\n", e);
        CHECK (e < 1e-6, "Avvio spento = originale");
    }
    // quantizza 1/16, riferimento avvio: si accende a ppq 0.1, deve partire a 0.25
    {
        Run r ("4", "0.5 1");
        r.p.run = false; r.p.refStart = true; r.p.startQuant = StartQuant::sixteenth;
        auto ramp = [] (int64_t n) { return (double) n; };
        r.go (2400, ramp, 2400);   // ppq 0.1
        r.p.run = true;
        r.go (24000 * 3, ramp, 64);
        std::printf ("    acceso a 0,1 quarti, primo passo a %d campioni (atteso 6000), poi %d (atteso 30000)\n",
                     r.starts.empty() ? -1 : r.starts[0], r.starts.size() > 1 ? r.starts[1] : -1);
        CHECK (! r.starts.empty() && r.starts[0] == 6000 && r.starts.size() > 1 && r.starts[1] == 30000, "quantizza 1/16");
    }
    // riferimento brano: acceso a ppq 0.1, si inserisce nel passo gia' in corso del brano
    {
        Run r ("4", "0.5 1");
        r.p.run = false; r.p.startQuant = StartQuant::none;
        auto ramp = [] (int64_t n) { return (double) n; };
        r.go (2400, ramp, 2400);
        r.p.run = true;
        r.go (24000 * 2, ramp, 64);
        std::printf ("    riferimento brano, quantizza nessuna: primo passo pieno a %d (atteso 24000)\n",
                     r.starts.empty() ? -1 : r.starts[0]);
        CHECK (! r.starts.empty() && r.starts[0] == 24000, "riferimento brano");
    }
    // transport fermo: orologio interno
    {
        Run r ("4", "1 0.5");
        r.t.playing = false; r.t.hasPpq = false;
        auto ramp = [] (int64_t n) { return (double) n; };
        r.go (24000 * 3, ramp);
        CHECK (r.starts.size() == 3 && r.starts[1] == 24000, "orologio interno (%zu)", r.starts.size());
    }
}

static void testClicks()
{
    std::printf ("[riallineamento senza scatti]\n");
    for (double fade : { 0.0, 3.0, 10.0 })
    {
        Run r ("2", "1 0.5 1r 2 0.75");
        r.p.fadeMs = fade;
        auto sine = [] (int64_t n) { return 0.5 * std::sin (2 * 3.141592653589793 * 220.0 * n / SR); };
        auto y = r.go (12000 * 10, sine);
        double d = 0;
        for (size_t i = 1; i < y.size(); ++i) d = std::max (d, (double) std::abs (y[i] - y[i - 1]));
        const double sineMax = 0.5 * 2 * 3.141592653589793 * 440.0 / SR;   // derivata della sinusoide piu' veloce (velocita' 2)
        std::printf ("    dissolvenza %4.1f ms: salto massimo tra campioni %.4f (sinusoide a 440 Hz: %.4f)\n", fade, d, sineMax);
        if (fade >= 3.0) CHECK (d < 2.5 * sineMax, "nessuno scatto con dissolvenza %g ms", fade);
    }
}

static void testStress()
{
    std::printf ("[stress]\n");
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> u (0, 1);
    const char* timesL[] = { "4", "1 1 2", "1/8 1/8 3t", "64", "2s 1 3t 1/2", "0.125" };
    const char* speedsL[] = { "1", "4 0 4r", "0~ 1~ 4~ 0.01", "0.5r 2~ 1r~", "3.99 0.001", "0" };
    Engine e;
    e.prepare (44100, 2);
    Params p; Transport t;
    double ppq = 0; bool bad = false; double peak = 0;
    std::vector<float> l (4096), r (4096);
    for (int it = 0; it < 4000; ++it)
    {
        if (it % 40 == 0)
        {
            TimeLine tl; SpeedLine sl;
            parseTimes (timesL[rng() % 6], tl); parseSpeeds (speedsL[rng() % 6], sl);
            e.setTimes (tl); e.setSpeeds (sl);
            p.mix = u (rng) < 0.5 ? Mix::insert : Mix::mix;
            p.glide = u (rng); p.glideMinMs = u (rng) * 200; p.fadeMs = u (rng) < 0.3 ? 0.0 : u (rng) * 50;
            p.run = u (rng) < 0.85; p.refStart = u (rng) < 0.5; p.startQuant = (StartQuant) (rng() % 3);
            p.antialias = u (rng) < 0.8; p.tapeGain = u (rng) * 2;
            t.bpm = 30 + u (rng) * 270; t.playing = u (rng) < 0.8; t.hasPpq = u (rng) < 0.9;
            if (u (rng) < 0.3) ppq = u (rng) * 1000;   // salto
        }
        const int n = 1 + (int) (rng() % 4096);
        for (int i = 0; i < n; ++i) l[(size_t) i] = r[(size_t) i] = (float) (u (rng) * 2 - 1);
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
    std::printf ("    4000 blocchi casuali: %s, ingressi con NaN e infinito, picco in uscita %.2f, lettura piu' avanzata %.0f\n",
                 bad ? "NaN/inf trovati" : "nessun NaN", peak, e.maxFutureRead());
    CHECK (! bad, "niente NaN");
    CHECK (peak < 8.0, "uscita limitata");
    CHECK (e.maxFutureRead() <= 0.0, "mai il futuro sotto stress");
}

int main()
{
    testParsers();
    testReadPositions();
    testPitch();
    testAntialias();
    testTempoRamp();
    testAvvio();
    testClicks();
    testStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
