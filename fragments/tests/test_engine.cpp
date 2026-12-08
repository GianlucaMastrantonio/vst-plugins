// Test numerici del motore di Frammenti. Uscita 0 se tutti passano.
#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>

using namespace frammenti;

static int failures = 0;
#define CHECK(c, ...) do { if (! (c)) { ++failures; std::printf ("  FALLITO riga %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::shared_ptr<SampleData> makeSample (std::vector<float> x, double sr)
{
    auto s = std::make_shared<SampleData>();
    s->sampleRate = sr;
    s->ch.push_back (std::move (x));
    return s;
}

static double msOf (int64_t frame, double sr) { return (double) frame * 1000.0 / sr; }

struct Render { std::vector<float> L, R; };

static Render render (Engine& e, const std::vector<MidiNote>& notes, int total, int block,
                      std::function<double (int)> bpmAt = nullptr)
{
    Render r; r.L.assign ((size_t) total, 0.0f); r.R.assign ((size_t) total, 0.0f);
    for (int start = 0; start < total; start += block)
    {
        const int n = std::min (block, total - start);
        std::vector<MidiNote> bn;
        for (const auto& m : notes) if (m.offset >= start && m.offset < start + n) { auto q = m; q.offset -= start; bn.push_back (q); }
        float* io[2] = { r.L.data() + start, r.R.data() + start };
        Transport t; t.bpm = bpmAt ? bpmAt (start) : 120.0;
        e.process (io, 2, n, t, bn.data(), (int) bn.size());
    }
    return r;
}

static SliceDef rampSlice (double sr, int64_t s0, int64_t s1)
{
    SliceDef d; d.key = 60; d.startMs = msOf (s0, sr); d.endMs = msOf (s1, sr);
    d.attackMs = 0; d.releaseMs = 0; d.loopFadeMs = 0; d.gainDb = 0;
    return d;
}

static std::vector<float> ramp (int n) { std::vector<float> v ((size_t) n); for (int i = 0; i < n; ++i) v[(size_t) i] = (float) i; return v; }

static double maxStep (const std::vector<float>& v, size_t a = 1, size_t b = 0)
{
    if (b == 0) b = v.size();
    double m = 0; for (size_t i = std::max<size_t> (1, a); i < b; ++i) m = std::max (m, (double) std::abs (v[i] - v[i - 1])); return m;
}

// ------------------------------------------------------------------------------

static void testParse()
{
    std::printf ("righe di testo\n");
    double v; std::string why; int k;
    CHECK (parseDuration16 ("4", v, why) && v == 4.0, "4");
    CHECK (parseDuration16 ("1/2", v, why) && v == 0.5, "1/2");
    CHECK (parseDuration16 ("2t", v, why) && std::abs (v - 4.0 / 3.0) < 1e-12, "2t");
    CHECK (parseDuration16 ("3,5", v, why) && v == 3.5, "3,5");
    CHECK (! parseDuration16 ("2x", v, why) && why.find ("letter") != std::string::npos, "2x: %s", why.c_str());
    CHECK (! parseDuration16 ("2r", v, why) && why.find ("reverse") != std::string::npos, "2r: %s", why.c_str());
    CHECK (! parseDuration16 ("0", v, why), "0");
    CHECK (parseKey ("Do3", k, why) && k == 60, "Do3 = %d", k);
    CHECK (parseKey ("Fa#2", k, why) && k == 54, "Fa#2 = %d", k);
    CHECK (parseKey ("Sib1", k, why) && k == 46, "Sib1 = %d", k);
    CHECK (parseKey ("C3", k, why) && k == 60, "C3");
    CHECK (parseKey ("72", k, why) && k == 72, "72");
    CHECK (parseKey ("do-1", k, why) && k == 12, "do-1 = %d", k);
    CHECK (! parseKey ("H3", k, why), "H3");
    CHECK (keyName (60) == "C3" && keyName (61) == "C#3", "nomi");
    CHECK (formatSixteenths (6.5) == "6\xC2\xBD" && formatSixteenths (8) == "8" && formatSixteenths (16.0 / 3.0) == "5\xE2\x85\x93", "formato");
}

static void testSnap()
{
    std::printf ("aggancio al passaggio per lo zero\n");
    const double sr = 48000;
    std::vector<float> x (48000);
    for (int i = 0; i < 48000; ++i) x[(size_t) i] = (float) (0.8 * std::sin (2 * M_PI * 220.0 * i / sr + 0.3));
    auto s = makeSample (x, sr);
    int bad = 0;
    for (int64_t f : { 1000, 5003, 17777, 30001 })
    {
        const int64_t z = snapToZero (*s, f);
        const bool cross = (x[(size_t) z - 1] <= 0) != (x[(size_t) z] <= 0) || (x[(size_t) z] <= 0) != (x[(size_t) z + 1] <= 0);
        if (std::abs (x[(size_t) z]) > 0.02f || ! cross || std::llabs (z - f) > 240) ++bad;
    }
    CHECK (bad == 0, "%d agganci sbagliati", bad);
    std::printf ("  4 punti su un seno: %d fuori dal passaggio per lo zero\n", bad);
}

static void testReadForwardReverse()
{
    std::printf ("lettura esatta, avanti e indietro\n");
    const double sr = 48000;
    auto s = makeSample (ramp (20000), sr);
    for (bool rev : { false, true })
    {
        auto d = rampSlice (sr, 1000, 3000); d.reverse = rev;
        auto p = buildProgram (s, { d }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { { 10, 60, 1.0f } }, 3000, 128);
        long bad = 0;
        for (int n = 0; n < 3000; ++n)
        {
            double exp = 0.0;
            if (n >= 10 && n < 2010) exp = rev ? 2999 - (n - 10) : 1000 + (n - 10);
            if (r.L[(size_t) n] != (float) exp || r.R[(size_t) n] != (float) exp) if (bad++ < 3) std::printf ("    n=%d %g invece di %g\n", n, r.L[(size_t) n], exp);
        }
        CHECK (bad == 0, "%s: %ld campioni sbagliati", rev ? "backward" : "forward", bad);
        std::printf ("  %s: 2000 campioni letti uguali alla rampa (da %s), %ld diversi\n", rev ? "backward" : "forward", rev ? "2999 a 1000" : "1000 a 2999", bad);
    }
}

// sequenza attesa della ripetizione (velocita' 1, senza dissolvenze)
static std::vector<double> expectedLoop (int64_t s1, int64_t l0, int64_t l1, bool rev, LoopMode mode, int loopSamples, int64_t s0)
{
    std::vector<double> v;
    int64_t pos; int dir;
    if (! rev) { for (int64_t i = s0; i < l1; ++i) v.push_back ((double) i); pos = l1; dir = 1; }
    else { for (int64_t i = s1 - 1; i >= l0; --i) v.push_back ((double) i); pos = l0 - 1; dir = -1; }
    // ingresso
    if (! rev)
    {
        if (mode == LoopMode::forward) pos = l0; else { pos = 2 * (l1 - 1) - pos; dir = -1; }
    }
    else
    {
        if (mode == LoopMode::backward) pos = pos + (l1 - l0); else { pos = 2 * l0 - pos; dir = 1; }
    }
    for (int k = 0; k < loopSamples; ++k)
    {
        v.push_back ((double) pos);
        pos += dir;
        if (mode == LoopMode::forward && pos >= l1) pos -= (l1 - l0);
        else if (mode == LoopMode::backward && pos < l0) pos += (l1 - l0);
        else if (mode == LoopMode::pingpong)
        {
            if (pos > l1 - 1) { pos = 2 * (l1 - 1) - pos; dir = -1; }
            else if (pos < l0) { pos = 2 * l0 - pos; dir = 1; }
        }
    }
    return v;
}

static void testLoops()
{
    std::printf ("porzione ripetuta nei tre versi, durata esatta in sedicesimi\n");
    const double sr = 48000;
    auto s = makeSample (ramp (20000), sr);
    for (bool rev : { false, true })
        for (LoopMode mode : { LoopMode::forward, LoopMode::backward, LoopMode::pingpong })
        {
            auto d = rampSlice (sr, 1000, 3000); d.reverse = rev;
            d.loopStartMs = msOf (2000, sr); d.loopEndMs = msOf (2500, sr); d.loopMode = mode; d.loopDur16 = 1.0;
            auto p = buildProgram (s, { d }, 1);
            Engine e; e.prepare (sr); e.setProgram (p.get());
            auto r = render (e, { { 0, 60, 1.0f } }, 12000, 333);
            const auto exp = expectedLoop (3000, 2000, 2500, rev, mode, 6000, 1000);   // 1/16 a 120 BPM = 6000 campioni
            long bad = 0;
            for (size_t n = 0; n < 12000; ++n)
            {
                const double x = n < exp.size() ? exp[n] : 0.0;
                if (r.L[n] != (float) x) if (bad++ < 3) std::printf ("    %s modo %d n=%zu: %g invece di %g\n", rev ? "backward" : "forward", (int) mode, n, r.L[n], x);
            }
            CHECK (bad == 0, "%s, modo %d: %ld campioni sbagliati", rev ? "slice indietro" : "slice avanti", (int) mode, bad);
            std::printf ("  slice %s, porzione %s: %zu campioni attesi, %ld diversi (1/16 a 120 BPM = 6000 campioni)\n", rev ? "backward" : "forward",
                         mode == LoopMode::forward ? "forward" : mode == LoopMode::backward ? "backward" : "ping-pong", exp.size(), bad);
        }

    std::printf ("length della ripetizione con rampa di tempo (120 -> 60 BPM)\n");
    {
        auto d = rampSlice (sr, 1000, 3000);
        d.loopStartMs = msOf (2000, sr); d.loopEndMs = msOf (2500, sr); d.loopMode = LoopMode::forward; d.loopDur16 = 8.0;
        auto p = buildProgram (s, { d }, 1);
        const int block = 256, total = 200000;
        auto bpmAt = [&] (int start) { return 120.0 - 60.0 * std::min (1.0, start / 150000.0); };
        for (int bl : { 256, 1, 333 })
        {
            Engine e; e.prepare (sr); e.setProgram (p.get());
            auto r = render (e, { { 0, 60, 1.0f } }, total, bl, [&] (int st) { return bpmAt (st / block * block); });
            // atteso: la ripetizione parte al campione 1500 e dura 2 quarti integrando il tempo campione per campione
            // il tempo e' costante dentro ogni blocco dell'host: quello del suo primo campione
            double q = 2.0; int n = 1500;
            while (true) { const double bpm = bpmAt ((n / bl * bl) / block * block); q -= bpm / (60.0 * sr); if (q <= 1e-9) break; ++n; }
            int last = -1; for (int i = 0; i < total; ++i) if (r.L[(size_t) i] != 0.0f) last = i;
            CHECK (last == n, "blocchi %d: ultimo campione %d invece di %d", bl, last, n);
            std::printf ("  blocchi di %d: ultimo campione %d, atteso %d\n", bl, last, n);
        }
    }
}

static void testClicks()
{
    std::printf ("loop crossfade e release senza click (seno 220 Hz)\n");
    const double sr = 48000;
    std::vector<float> x (96000);
    for (int i = 0; i < 96000; ++i) x[(size_t) i] = (float) (0.5 * std::sin (2 * M_PI * 220.0 * i / sr));
    auto s = makeSample (x, sr);
    const double natural = maxStep (x);
    double withFade = 0, without = 0;
    for (double fade : { 10.0, 0.0 })
        for (LoopMode mode : { LoopMode::forward, LoopMode::backward })
        {
            SliceDef d; d.startMs = 0; d.endMs = 900; d.attackMs = 2; d.releaseMs = 30;
            // porzione con bordi in fasi diverse: salti di pendenza e di livello senza dissolvenza
            d.loopStartMs = msOf (snapToZero (*s, 12000), sr) + 1.7; d.loopEndMs = msOf (snapToZero (*s, 21000), sr) + 0.9;
            d.loopMode = mode; d.loopDur16 = 8; d.loopFadeMs = fade;
            auto p = buildProgram (s, { d }, 1);
            Engine e; e.prepare (sr); e.setProgram (p.get());
            auto r = render (e, { { 0, 60, 1.0f } }, 60000, 512);
            const double m = maxStep (r.L);
            (fade > 0 ? withFade : without) = std::max (fade > 0 ? withFade : without, m);
        }
    std::printf ("  salto massimo: %.4f con dissolvenza, %.4f senza (seno %.4f)\n", withFade, without, natural);
    CHECK (withFade < 2.5 * natural, "con dissolvenza %.4f", withFade);
    CHECK (without > withFade, "senza dissolvenza non peggiore");

    // avanti-indietro: il livello resta continuo, il salto e' nella pendenza (differenza seconda)
    auto curv = [] (const std::vector<float>& v, size_t a, size_t b)
    { double m = 0; for (size_t i = a + 1; i + 1 < b; ++i) m = std::max (m, std::abs ((double) v[i + 1] - 2.0 * v[i] + v[i - 1])); return m; };
    const double naturalC = curv (x, 1, x.size());
    double cFade = 0, cNo = 0;
    for (double fade : { 10.0, 0.0 })
    {
        SliceDef d; d.startMs = 0; d.endMs = 900; d.attackMs = 2; d.releaseMs = 30;
        d.loopStartMs = msOf (snapToZero (*s, 12000), sr) + 1.7; d.loopEndMs = msOf (snapToZero (*s, 21000), sr) + 0.9;
        d.loopMode = LoopMode::pingpong; d.loopDur16 = 8; d.loopFadeMs = fade;
        auto p = buildProgram (s, { d }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { { 0, 60, 1.0f } }, 60000, 512);
        (fade > 0 ? cFade : cNo) = curv (r.L, 200, 58000);   // fuori dall'attacco e dal rilascio
    }
    std::printf ("  avanti-indietro, differenza seconda massima: %.5f con dissolvenza, %.5f senza (seno %.5f)\n", cFade, cNo, naturalC);
    CHECK (cFade < 2.0 * naturalC, "avanti-indietro con dissolvenza %.5f", cFade);
    CHECK (cNo > 2.0 * cFade, "ping-pong senza dissolvenza non peggiore");
}

static void testRetrigger()
{
    std::printf ("ripartenza: sovrapponi e taglia\n");
    const double sr = 48000;
    auto s = makeSample (ramp (20000), sr);
    for (Retrigger rt : { Retrigger::overlap, Retrigger::cut })
    {
        auto d = rampSlice (sr, 1000, 3000); d.retrigger = rt;
        auto p = buildProgram (s, { d }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { { 0, 60, 1.0f }, { 500, 60, 1.0f } }, 3000, 64);
        long bad = 0;
        for (int n = 760; n < 2000; ++n)
        {
            const double exp = rt == Retrigger::overlap ? (1000.0 + n) + (1000.0 + n - 500) : (1000.0 + n - 500);
            if (std::abs (r.L[(size_t) n] - exp) > 1e-3) ++bad;
        }
        CHECK (bad == 0, "%s: %ld campioni sbagliati", rt == Retrigger::overlap ? "overlap" : "cut", bad);
        std::printf ("  %s: seconda nota dopo 500 campioni, %s; %ld campioni diversi dall'atteso\n", rt == Retrigger::overlap ? "overlap" : "cut",
                     rt == Retrigger::overlap ? "le due letture si sommano" : "la prima si spegne in 5 ms", bad);
    }
}

static double freqByCrossings (const std::vector<float>& v, size_t a, size_t b, double sr)
{
    int c = 0; double first = -1, last = -1;
    for (size_t i = a + 1; i < b; ++i)
        if (v[i - 1] <= 0 && v[i] > 0)
        {
            const double t = (double) (i - 1) + v[i - 1] / (v[i - 1] - v[i]);
            if (first < 0) first = t;
            last = t; ++c;
        }
    return c > 1 ? sr * (c - 1) / (last - first) : 0.0;
}

// formanti: LPC di ordine 18 e picchi dell'inviluppo
static std::vector<double> formants (const std::vector<float>& v, size_t a, size_t n, double sr)
{
    std::vector<double> x (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double pre = v[a + i] - 0.95 * (a + i > 0 ? v[a + i - 1] : 0.0);
        x[i] = pre * (0.54 - 0.46 * std::cos (2 * M_PI * (double) i / (double) (n - 1)));
    }
    const int P = 18;
    std::vector<double> R (P + 1, 0.0);
    for (int k = 0; k <= P; ++k) for (size_t i = (size_t) k; i < n; ++i) R[(size_t) k] += x[i] * x[i - (size_t) k];
    std::vector<double> A (P + 1, 0.0), tmp (P + 1); A[0] = 1; double err = R[0];
    for (int i = 1; i <= P; ++i)
    {
        double acc = R[(size_t) i]; for (int j = 1; j < i; ++j) acc += A[(size_t) j] * R[(size_t) (i - j)];
        const double k = -acc / err;
        tmp = A; for (int j = 1; j < i; ++j) A[(size_t) j] = tmp[(size_t) j] + k * tmp[(size_t) (i - j)];
        A[(size_t) i] = k; err *= 1 - k * k;
    }
    std::vector<double> env;
    for (double f = 0; f <= 4000; f += 5)
    {
        double re = 0, im = 0;
        for (int k = 0; k <= P; ++k) { re += A[(size_t) k] * std::cos (2 * M_PI * f * k / sr); im -= A[(size_t) k] * std::sin (2 * M_PI * f * k / sr); }
        env.push_back (-10 * std::log10 (re * re + im * im));
    }
    std::vector<double> pk;
    for (size_t i = 1; i + 1 < env.size(); ++i) if (env[i] > env[i - 1] && env[i] >= env[i + 1] && i * 5 > 300) pk.push_back (i * 5.0);
    return pk;
}

static std::vector<float> vowel (double sr, double seconds, std::function<double (double)> f0, double amp = 0.3)
{
    const size_t n = (size_t) (sr * seconds);
    std::vector<float> src (n, 0.0f);
    double phase = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        phase += f0 ((double) i / sr) / sr;
        if (phase >= 1.0) { phase -= 1.0; src[i] = 1.0f; }
    }
    std::vector<double> y (src.begin(), src.end());
    for (double F : { 700.0, 1220.0, 2600.0 })
    {
        const double bw = F < 1000 ? 80 : (F < 2000 ? 90 : 120);
        const double r = std::exp (-M_PI * bw / sr), c = 2 * r * std::cos (2 * M_PI * F / sr);
        double y1 = 0, y2 = 0;
        for (size_t i = 0; i < n; ++i) { const double o = y[i] + c * y1 - r * r * y2; y2 = y1; y1 = o; y[i] = o; }
    }
    double m = 0; for (double v : y) m = std::max (m, std::abs (v));
    std::vector<float> out (n);
    for (size_t i = 0; i < n; ++i) out[i] = (float) (amp * y[i] / m);
    return out;
}

// ampiezza di una frequenza (DFT con finestra di Hann)
static double ampAt (const std::vector<float>& x, size_t a, size_t n, double f, double sr)
{
    double re = 0, im = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * M_PI * (double) i / (double) (n - 1));
        re += w * x[a + i] * std::cos (2 * M_PI * f * (double) i / sr); im -= w * x[a + i] * std::sin (2 * M_PI * f * (double) i / sr);
    }
    return std::sqrt (re * re + im * im);
}

// inviluppo in dB letto sulle armoniche fino a 4 kHz, normalizzato al massimo
static std::vector<double> harmonicEnvelope (const std::vector<float>& x, size_t a, size_t n, double f0, double sr)
{
    std::vector<double> e;
    for (int h = 1; h * f0 < 4000; ++h) e.push_back (20 * std::log10 (ampAt (x, a, n, h * f0, sr) + 1e-12));
    const double m = *std::max_element (e.begin(), e.end());
    for (auto& v : e) v -= m;
    return e;
}

static double envelopeAt (const std::vector<double>& e, double f0, double f)
{
    const double k = f / f0 - 1;
    if (k <= 0) return e[0];
    const size_t i = (size_t) k;
    if (i + 1 >= e.size()) return e.back();
    const double t = k - (double) i;
    return e[i] * (1 - t) + e[i + 1] * t;
}

static void testTranspose()
{
    std::printf ("transposition come nastro (senza mantieni la voce)\n");
    {
        const double sr = 48000;
        std::vector<float> x (48000);
        for (int i = 0; i < 48000; ++i) x[(size_t) i] = (float) (0.5 * std::sin (2 * M_PI * 440.0 * i / sr));
        auto s = makeSample (x, sr);
        SliceDef d; d.startMs = 0; d.endMs = 1000; d.semis = 12; d.attackMs = 0; d.releaseMs = 0;
        auto p = buildProgram (s, { d }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { { 0, 60, 1.0f } }, 48000, 512);
        int last = 0; for (int i = 0; i < 48000; ++i) if (r.L[(size_t) i] != 0) last = i;
        const double f = freqByCrossings (r.L, 100, 23000, sr);
        std::printf ("  +12 semitoni: %.2f Hz, durata %d campioni (atteso 880 Hz e 24000)\n", f, last + 1);
        CHECK (std::abs (f - 880.0) < 0.5, "frequenza %.2f", f);
        CHECK (std::abs (last + 1 - 24000) <= 2, "durata %d", last + 1);
    }
    std::printf ("trasposizione mantenendo la voce (PSOLA, formanti ferme)\n");
    {
        const double sr = 44100;
        auto s = makeSample (vowel (sr, 1.2, [] (double) { return 150.0; }), sr);
        const auto f0Orig = formants (s->ch[0], 22050, 2205, sr);
        for (bool keep : { true, false })
        {
            SliceDef d; d.startMs = 100; d.endMs = 1100; d.semis = 5; d.keepVoice = keep; d.attackMs = 5; d.releaseMs = 5;
            auto p = buildProgram (s, { d }, 1);
            Engine e; e.prepare (sr); e.setProgram (p.get());
            auto r = render (e, { { 0, 60, 1.0f } }, 50000, 512);
            int last = 0; for (int i = 0; i < 50000; ++i) if (r.L[(size_t) i] != 0) last = i;
            const size_t mid = keep ? 22050 : 16000;
            const double f = estimatePitch (r.L, sr, (int64_t) mid, 2048);
            const auto fo = formants (r.L, mid - 1100, 2205, sr);
            const double expF0 = 150.0 * std::pow (2.0, 5.0 / 12.0);
            std::printf ("  %s: altezza %.1f Hz (attesa %.1f), durata %.3f s, formanti %.0f %.0f Hz (originale %.0f %.0f)\n",
                         keep ? "mantieni la voce" : "come nastro", f, expF0, (last + 1) / sr,
                         fo.size() > 0 ? fo[0] : 0.0, fo.size() > 1 ? fo[1] : 0.0, f0Orig[0], f0Orig.size() > 1 ? f0Orig[1] : 0.0);
            CHECK (std::abs (f / expF0 - 1.0) < 0.015, "altezza %.1f", f);
            CHECK (fo.size() >= 2 && f0Orig.size() >= 2, "formanti non trovate");
            if (fo.size() >= 2 && f0Orig.size() >= 2)
            {
                const double r1 = fo[0] / f0Orig[0], r2 = fo[1] / f0Orig[1];
                if (keep) CHECK (std::abs (r1 - 1) < 0.08 && std::abs (r2 - 1) < 0.08, "formanti spostate: %.3f %.3f", r1, r2);
                else CHECK (r1 > 1.2 && r2 > 1.2, "come nastro le formanti dovrebbero salire: %.3f %.3f", r1, r2);
            }
            if (keep) CHECK (std::abs ((last + 1) / sr - 1.0) < 0.01, "durata %.3f", (last + 1) / sr);
        }
        // inviluppo spettrale (le formanti) letto armonica per armonica, da -12 a +12 semitoni
        const size_t n = 8192;
        const auto e0 = harmonicEnvelope (s->ch[0], 22050, n, 150.0, sr);
        for (double st : { -12.0, -5.0, 3.0, 7.0, 12.0 })
        {
            const double ratio = std::pow (2.0, st / 12.0), f0 = 150.0 * ratio;
            double err[2] = { 0, 0 };
            for (int keep = 0; keep < 2; ++keep)
            {
                SliceDef d; d.startMs = 100; d.endMs = 1100; d.semis = st; d.keepVoice = keep == 1; d.attackMs = 5; d.releaseMs = 5;
                auto p = buildProgram (s, { d }, 1);
                Engine e; e.prepare (sr); e.setProgram (p.get());
                auto r = render (e, { { 0, 60, 1.0f } }, 50000, 512);
                const size_t a = keep ? 13000 : (size_t) (6000 / ratio);
                const auto ek = harmonicEnvelope (r.L, a, n, f0, sr);
                int c = 0;
                for (size_t h = 0; h < ek.size(); ++h)
                {
                    const double f = (double) (h + 1) * f0;
                    if (f < 300 || f > 3500) continue;
                    err[keep] += std::abs (ek[h] - envelopeAt (e0, 150.0, f)); ++c;
                }
                err[keep] /= std::max (1, c);
            }
            std::printf ("  %+3.0f semitoni: inviluppo spostato in media di %.1f dB mantenendo la voce, %.1f dB come nastro\n", st, err[1], err[0]);
            CHECK (err[1] < 5.0 && err[0] > 2.0 * err[1], "inviluppo a %+.0f semitoni: %.1f e %.1f dB", st, err[1], err[0]);
        }
    }
}

static void testProposal()
{
    std::printf ("proposta automatica su una voce sintetica\n");
    const double sr = 44100;
    std::vector<float> x;
    std::vector<double> starts;
    std::mt19937 rng (3);
    std::normal_distribution<double> nd (0.0, 1.0);
    auto add = [&] (const std::vector<float>& v) { x.insert (x.end(), v.begin(), v.end()); };
    auto silence = [&] (double sec) { x.insert (x.end(), (size_t) (sec * sr), 0.0f); };
    silence (0.2);
    for (double f : { 196.0, 220.0, 262.0, 247.0 })
    {
        starts.push_back (x.size() / sr);
        std::vector<float> c ((size_t) (0.03 * sr));
        for (auto& v : c) v = (float) (0.05 * nd (rng));   // consonante
        add (c);
        add (vowel (sr, 0.3, [f] (double) { return f; }));
        silence (0.08);
    }
    // legato: cambio d'altezza senza pause
    starts.push_back (x.size() / sr);
    const double legato0 = x.size() / sr;
    add (vowel (sr, 0.8, [] (double t) { return t < 0.4 ? 220.0 : 330.0; }));
    starts.push_back (legato0 + 0.4);
    silence (0.2);
    auto s = makeSample (x, sr);
    const auto pr = proposeSlices (*s, 0.5);
    std::printf ("  trovati %zu slice (attesi %zu):", pr.size(), starts.size());
    for (auto& p : pr) std::printf (" %.3f", p.start / sr);
    std::printf ("\n");
    CHECK (pr.size() == starts.size(), "numero di slice %zu", pr.size());
    int ok = 0;
    for (double t : starts)
        for (auto& p : pr) if (std::abs (p.start / sr - t) < 0.03) { ++ok; break; }
    CHECK (ok == (int) starts.size(), "inizi giusti %d su %zu", ok, starts.size());
    int bad = 0;
    for (auto& p : pr)
        if (std::abs (s->ch[0][(size_t) p.start]) > 0.02f || std::abs (s->ch[0][(size_t) std::min<int64_t> (p.end, s->length() - 1)]) > 0.02f) ++bad;
    CHECK (bad == 0, "%d bordi non sullo zero", bad);

    std::printf ("proposta: nuovo attack dopo un calo senza silenzio, nessun taglio fra consonante sonora e vocale\n");
    {
        // vocale, calo di 20 dB per 60 ms (senza silenzio), stessa vocale: due slice
        auto v1 = vowel (sr, 0.4, [] (double) { return 220.0; });
        std::vector<float> y ((size_t) (0.2 * sr), 0.0f);
        const double reattack = (y.size() + v1.size() + 0.06 * sr) / sr;
        for (size_t i = 0; i < v1.size(); ++i)
        {
            const double t = (double) i / sr, g = t > 0.34 ? std::max (0.1, 1.0 - (t - 0.34) / 0.03) : 1.0;
            y.push_back ((float) (v1[i] * g));
        }
        auto dip = vowel (sr, 0.06, [] (double) { return 220.0; }, 0.03);
        y.insert (y.end(), dip.begin(), dip.end());
        auto v2 = vowel (sr, 0.4, [] (double) { return 220.0; });
        y.insert (y.end(), v2.begin(), v2.end());
        // consonante sonora piano (12 dB sotto) che apre la vocale: uno slice solo
        y.insert (y.end(), (size_t) (0.2 * sr), 0.0f);
        const double nasal = y.size() / sr;
        auto m = vowel (sr, 0.07, [] (double) { return 220.0; }, 0.075);
        y.insert (y.end(), m.begin(), m.end());
        auto v3 = vowel (sr, 0.4, [] (double) { return 220.0; });
        y.insert (y.end(), v3.begin(), v3.end());
        y.insert (y.end(), (size_t) (0.2 * sr), 0.0f);
        auto s2 = makeSample (y, sr);
        const auto p2 = proposeSlices (*s2, 0.5);
        std::printf ("  inizi:");
        for (auto& p : p2) std::printf (" %.3f", p.start / sr);
        std::printf (" s (attesi 0,200 %.3f %.3f)\n", reattack, nasal);
        CHECK (p2.size() == 3, "slice %zu invece di 3", p2.size());
        if (p2.size() == 3)
        {
            CHECK (std::abs (p2[1].start / sr - reattack) < 0.03, "nuovo attacco a %.3f", p2[1].start / sr);
            CHECK (std::abs (p2[2].start / sr - nasal) < 0.03, "consonante a %.3f", p2[2].start / sr);
        }
    }
}

static void testPolyphony()
{
    std::printf ("64 slice polifonici\n");
    const double sr = 48000;
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> ud (-0.5, 0.5);
    std::vector<float> x (96000); for (auto& v : x) v = (float) ud (rng);
    auto s = makeSample (x, sr);
    std::vector<SliceDef> defs;
    for (int i = 0; i < 64; ++i)
    {
        SliceDef d; d.key = 30 + i; d.startMs = i * 25.0; d.endMs = i * 25.0 + 400; d.semis = (i % 7) - 3;
        d.reverse = i % 3 == 0; d.loopStartMs = d.startMs + 100; d.loopEndMs = d.startMs + 300;
        d.loopMode = (LoopMode) (i % 4); d.loopDur16 = 1 + i % 5; d.retrigger = i % 2 ? Retrigger::cut : Retrigger::overlap;
        d.keepVoice = i % 8 == 0;
        defs.push_back (d);
    }
    auto p = buildProgram (s, defs, 1);
    CHECK (p->slices.size() == 64, "slice %zu", p->slices.size());
    Engine e; e.prepare (sr); e.setProgram (p.get());
    std::vector<MidiNote> notes;
    for (int i = 0; i < 64; ++i) notes.push_back ({ 0, 30 + i, 1.0f });
    std::uniform_int_distribution<int> key (30, 93);
    for (int t = 100; t < 96000; t += 97) notes.push_back ({ t, key (rng), 0.8f });
    auto r = render (e, notes, 96000, 256);
    long nf = 0; double mx = 0;
    for (float v : r.L) { if (! std::isfinite (v)) ++nf; mx = std::max (mx, (double) std::abs (v)); }
    CHECK (nf == 0, "%ld non finiti", nf);
    CHECK (e.activeVoices() <= voicePool, "voci %d", e.activeVoices());
    std::printf ("  picco %.2f, voci attive alla fine %d\n", mx, e.activeVoices());
}

static void testGenerations()
{
    std::printf ("programmi: generazione in uso\n");
    const double sr = 48000;
    auto s = makeSample (ramp (20000), sr);
    auto p1 = buildProgram (s, { rampSlice (sr, 1000, 3000) }, 1);
    auto p2 = buildProgram (s, { rampSlice (sr, 4000, 4500) }, 2);
    Engine e; e.prepare (sr); e.setProgram (p1.get());
    render (e, { { 0, 60, 1.0f } }, 256, 256);
    e.setProgram (p2.get());
    render (e, {}, 256, 256);
    CHECK (e.oldestGenInUse() == 1, "con la voce vecchia ancora attiva: %llu", (unsigned long long) e.oldestGenInUse());
    render (e, {}, 4000, 256);
    CHECK (e.oldestGenInUse() == 2, "dopo: %llu", (unsigned long long) e.oldestGenInUse());
}

static void testStress()
{
    std::printf ("stress\n");
    std::mt19937 rng (11);
    std::uniform_real_distribution<double> u (0, 1);
    long nf = 0; double mx = 0;
    for (int trial = 0; trial < 40; ++trial)
    {
        const double sr = u (rng) < 0.5 ? 44100 : 96000;
        std::vector<float> x ((size_t) (sr * 2)); for (auto& v : x) v = (float) (u (rng) - 0.5);
        auto s = makeSample (x, sr);
        if (u (rng) < 0.5) s->ch.push_back (x);
        std::vector<SliceDef> defs;
        const int ns = 1 + (int) (u (rng) * 20);
        for (int i = 0; i < ns; ++i)
        {
            SliceDef d; d.key = 50 + (int) (u (rng) * 20); d.startMs = u (rng) * 1500; d.endMs = d.startMs + 5 + u (rng) * 800;
            d.loopStartMs = d.startMs + u (rng) * 300; d.loopEndMs = d.loopStartMs + u (rng) * 300;
            d.loopMode = (LoopMode) (int) (u (rng) * 4); d.loopDur16 = 0.0625 + u (rng) * 8; d.loopFadeMs = u (rng) * 60;
            d.semis = (u (rng) - 0.5) * 48; d.keepVoice = u (rng) < 0.2; d.reverse = u (rng) < 0.5;
            d.attackMs = u (rng) * 50; d.releaseMs = u (rng) * 200; d.gainDb = (u (rng) - 0.7) * 30;
            d.retrigger = u (rng) < 0.5 ? Retrigger::cut : Retrigger::overlap;
            defs.push_back (d);
        }
        auto p = buildProgram (s, defs, 1);
        Engine e; e.prepare (u (rng) < 0.5 ? 48000 : 44100); e.setProgram (p.get());
        std::vector<MidiNote> notes;
        for (int t = 0; t < 60000; t += 1 + (int) (u (rng) * 3000)) notes.push_back ({ t, 50 + (int) (u (rng) * 20), (float) u (rng) });
        auto r = render (e, notes, 60000, 1 + (int) (u (rng) * 1024), [&] (int) { return 40 + u (rng) * 160; });
        for (float v : r.L) { if (! std::isfinite (v)) ++nf; mx = std::max (mx, (double) std::abs (v)); }
    }
    CHECK (nf == 0, "%ld non finiti", nf);
    std::printf ("  picco %.2f\n", mx);
}

// ------------------------------------------------------ fine "con la nota" e pedale

// Suono costante: mentre la voce suona l'uscita vale 0,5 per l'inviluppo.
static SliceDef dcSlice (double sr, bool loop, EndMode m, double releaseMs)
{
    SliceDef d; d.key = 60; d.startMs = msOf (1000, sr); d.endMs = msOf (9000, sr);
    d.attackMs = 0; d.releaseMs = releaseMs; d.loopFadeMs = 0; d.gainDb = 0; d.endMode = m;
    if (loop) { d.loopStartMs = msOf (3000, sr); d.loopEndMs = msOf (5000, sr); d.loopMode = LoopMode::forward; d.loopDur16 = 1.0; }
    return d;
}
static MidiNote on (int t, int k = 60)  { return { t, k, 1.0f, MidiNote::noteOn }; }
static MidiNote off (int t, int k = 60) { return { t, k, 0.0f, MidiNote::noteOff }; }
static MidiNote ped (int t, bool d)     { return { t, 0, d ? 1.0f : 0.0f, MidiNote::pedal }; }
static MidiNote allOff (int t)          { return { t, 0, 0.0f, MidiNote::allNotesOff }; }

// primo campione da 'from' in poi con |x| < 1e-6 (fine del suono), -1 se non c'e'
static long silentFrom (const std::vector<float>& v, size_t from)
{
    for (size_t i = from; i < v.size(); ++i)
    {
        bool rest = true;
        for (size_t j = i; j < v.size(); ++j) if (std::abs (v[j]) > 1e-6f) { rest = false; break; }
        if (rest) return (long) i;
    }
    return -1;
}

static void testFollowNote()
{
    std::printf ("end with the note: key, pedale, ripartenza\n");
    const double sr = 48000;
    auto s = makeSample (std::vector<float> (20000, 0.5f), sr);
    const double rel = 10.0; const int relN = 480;

    // 1. con la porzione: suona finche' il tasto e' premuto, molto oltre la durata (1/16 = 6000 campioni a 120)
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::followNote, rel) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { on (0), off (60000) }, 80000, 64);
        long holes = 0; for (int n = 10; n < 60000; ++n) if (std::abs (r.L[(size_t) n] - 0.5f) > 1e-4f) ++holes;
        const long end = silentFrom (r.L, 60000);
        CHECK (holes == 0, "tasto premuto: %ld campioni diversi da 0,5", holes);
        CHECK (end >= 60000 + relN - 2 && end <= 60000 + relN + 2, "fine dopo il rilascio a %ld (atteso %d)", end, 60000 + relN);
        CHECK (r.L[60000 + relN / 2] > 0.2f && r.L[60000 + relN / 2] < 0.3f, "meta' del rilascio %.3f", r.L[60000 + relN / 2]);
        std::printf ("  porzione ripetuta per 60000 campioni (la durata di 1/16 non conta), poi rilascio di %d campioni: fine a %ld\n", relN, end);
    }
    // 2. a colpo con lo stesso slice: si ferma dopo la durata e ignora la fine della nota
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::oneShot, rel) }, 1);
        Engine e1; e1.prepare (sr); e1.setProgram (p.get());
        Engine e2; e2.prepare (sr); e2.setProgram (p.get());
        auto a = render (e1, { on (0) }, 30000, 64);
        auto b = render (e2, { on (0), ped (10, true), off (100), allOff (200), ped (300, false) }, 30000, 64);
        long diff = 0; for (size_t i = 0; i < a.L.size(); ++i) if (a.L[i] != b.L[i]) ++diff;
        CHECK (diff == 0, "a colpo: fine della nota e pedale cambiano %ld campioni", diff);
        std::printf ("  a colpo: fine della nota, pedale e 'tutte spente' non cambiano niente (%ld campioni diversi)\n", diff);
    }
    // 3. senza porzione, tasto tenuto oltre la fine: finisce da solo come a colpo
    {
        auto pf = buildProgram (s, { dcSlice (sr, false, EndMode::followNote, rel) }, 1);
        auto po = buildProgram (s, { dcSlice (sr, false, EndMode::oneShot, rel) }, 1);
        Engine e1; e1.prepare (sr); e1.setProgram (pf.get());
        Engine e2; e2.prepare (sr); e2.setProgram (po.get());
        auto a = render (e1, { on (0), off (20000) }, 25000, 64);
        auto b = render (e2, { on (0) }, 25000, 64);
        long diff = 0; for (size_t i = 0; i < a.L.size(); ++i) if (a.L[i] != b.L[i]) ++diff;
        CHECK (diff == 0, "slice finito prima del tasto: %ld campioni diversi da a colpo", diff);
        std::printf ("  slice che finisce prima del tasto: identico ad a colpo (%ld campioni diversi)\n", diff);
    }
    // 4. tasto lasciato prima della fine dello slice: rilascio subito
    {
        auto p = buildProgram (s, { dcSlice (sr, false, EndMode::followNote, rel) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { on (0), off (2000) }, 8000, 64);
        const long end = silentFrom (r.L, 2000);
        CHECK (std::abs (r.L[1999] - 0.5f) < 1e-4f, "prima della fine della nota %.4f", r.L[1999]);
        CHECK (end >= 2000 + relN - 2 && end <= 2000 + relN + 2, "fine a %ld (atteso %d)", end, 2000 + relN);
        std::printf ("  tasto lasciato a 2000: fine a %ld\n", end);
    }
    // 5. rilascio 0: dissolvenza minima di 5 ms per evitare il clic
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::followNote, 0.0) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { on (0), off (10000) }, 14000, 64);
        const long end = silentFrom (r.L, 10000);
        CHECK (end >= 10238 && end <= 10242, "rilascio 0: fine a %ld (atteso 10240)", end);
        CHECK (maxStep (r.L, 9990, 10300) < 0.01, "rilascio 0: salto %.4f", maxStep (r.L, 9990, 10300));
        std::printf ("  rilascio 0: si spegne in 5 ms (fine a %ld), salto massimo %.4f\n", end, maxStep (r.L, 9990, 10300));
    }
    // 6. pedale: tiene dopo la fine della nota, al rilascio del pedale parte il rilascio
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::followNote, rel) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { ped (0, true), on (100), off (5000), ped (40000, false) }, 50000, 64);
        long holes = 0; for (int n = 110; n < 40000; ++n) if (std::abs (r.L[(size_t) n] - 0.5f) > 1e-4f) ++holes;
        const long end = silentFrom (r.L, 40000);
        CHECK (holes == 0, "pedale: %ld buchi", holes);
        CHECK (end >= 40000 + relN - 2 && end <= 40000 + relN + 2, "pedale: fine a %ld", end);
        std::printf ("  pedale abbassato, tasto lasciato a 5000, pedale alzato a 40000: fine a %ld\n", end);
    }
    // 7. pedale alzato mentre il tasto e' ancora premuto: la voce resta finche' si lascia il tasto
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::followNote, rel) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { ped (0, true), on (100), ped (5000, false), off (20000) }, 30000, 64);
        const long end = silentFrom (r.L, 5000);
        CHECK (end >= 20000 + relN - 2 && end <= 20000 + relN + 2, "pedale alzato prima: fine a %ld", end);
        std::printf ("  pedale alzato prima del tasto: decide il tasto, fine a %ld\n", end);
    }
    // 8. stessa nota ripremuta mentre e' tenuta dal pedale
    for (Retrigger rt : { Retrigger::cut, Retrigger::overlap })
    {
        auto d = dcSlice (sr, true, EndMode::followNote, rel); d.retrigger = rt;
        auto p = buildProgram (s, { d }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { ped (0, true), on (100), off (3000), on (10000), off (15000), ped (30000, false) }, 40000, 64);
        const float mid = r.L[20000];
        const long end = silentFrom (r.L, 30000);
        const float expMid = rt == Retrigger::cut ? 0.5f : 1.0f;
        CHECK (std::abs (mid - expMid) < 1e-4f, "%s: livello con due voci %.4f (atteso %.1f)", rt == Retrigger::cut ? "cut" : "overlap", mid, expMid);
        CHECK (end >= 30000 + relN - 2 && end <= 30000 + relN + 2, "ripresa col pedale: fine a %ld", end);
        std::printf ("  %s: nota ripremuta col pedale, livello %.2f, pedale alzato: fine a %ld\n", rt == Retrigger::cut ? "cut" : "overlap", mid, end);
    }
    // 9. tutte le note spente: rilascia le voci tenute e alza il pedale
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::followNote, rel) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        auto r = render (e, { ped (0, true), on (100), off (1000), on (2000, 60), allOff (20000), on (25000), off (30000) }, 40000, 64);
        const long gap = silentFrom (std::vector<float> (r.L.begin(), r.L.begin() + 25000), 20000);
        const long end = silentFrom (r.L, 30000);
        CHECK (gap >= 20000 + relN - 2 && gap <= 20000 + relN + 2, "tutte spente: fine a %ld", gap);
        CHECK (end >= 30000 + relN - 2 && end <= 30000 + relN + 2, "dopo tutte spente il pedale e' alzato: fine a %ld", end);
        std::printf ("  'tutte spente' a 20000: fine a %ld; la nota dopo segue di nuovo il tasto (fine a %ld)\n", gap, end);
    }
    // 10. trasporto fermato: le voci tenute si rilasciano
    {
        auto p = buildProgram (s, { dcSlice (sr, true, EndMode::followNote, rel) }, 1);
        Engine e; e.prepare (sr); e.setProgram (p.get());
        std::vector<float> L (30000), R (30000);
        for (int start = 0; start < 30000; start += 64)
        {
            std::vector<MidiNote> bn; if (start == 0) bn.push_back (on (0));
            float* io[2] = { L.data() + start, R.data() + start };
            Transport t; t.playing = start < 12800; t.bpm = 120;
            e.process (io, 2, std::min (64, 30000 - start), t, bn.data(), (int) bn.size());
        }
        const long end = silentFrom (L, 12800);
        CHECK (end >= 12800 + relN - 2 && end <= 12800 + relN + 2, "trasporto fermo: fine a %ld", end);
        std::printf ("  trasporto fermato a 12800: fine a %ld\n", end);
    }
}

int main()
{
    testParse();
    testSnap();
    testReadForwardReverse();
    testLoops();
    testClicks();
    testRetrigger();
    testTranspose();
    testProposal();
    testPolyphony();
    testGenerations();
    testStress();
    testFollowNote();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
