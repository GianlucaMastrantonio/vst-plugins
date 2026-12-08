// Test numerici del motore dei suoni (Impulsi / Risposta). Uscita 0 se tutto passa.

#include "../src/sounds/SoundEngine.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace impulsi;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLITO riga %d: ", __LINE__); \
    std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;

struct Out { std::vector<float> l, r; };

static Out render (Engine& e, int n)
{
    Out o; o.l.assign ((size_t) n, 0.0f); o.r.assign ((size_t) n, 0.0f);
    int done = 0;
    while (done < n)  // blocchi da 512 come in un host
    {
        const int b = std::min (512, n - done);
        e.render (o.l.data() + done, o.r.data() + done, b);
        done += b;
    }
    return o;
}

static Settings onlySound (int s, double durMs = -1, double pitch = -1, double chr = -1)
{
    Settings st;
    st.s[(size_t) s].levelDb = 0.0;
    if (durMs > 0) st.s[(size_t) s].durMs = durMs;
    if (pitch > 0) st.s[(size_t) s].pitch = pitch;
    if (chr >= 0) st.s[(size_t) s].chr = chr;
    return st;
}

static double zeroCrossFreq (const std::vector<float>& x, int from, int to)
{
    double p0 = -1.0, p1 = -1.0;
    int c = 0;
    for (int i = from + 1; i < to; ++i)
        if (x[(size_t) i - 1] <= 0.0f && x[(size_t) i] > 0.0f)
        {
            const double pos = i - 1 + (-x[(size_t) i - 1] / (x[(size_t) i] - x[(size_t) i - 1]));
            if (p0 < 0.0) p0 = pos;
            p1 = pos;
            ++c;
        }
    return c > 1 ? (c - 1) * SR / (p1 - p0) : 0.0;
}

static void testParse()
{
    std::printf ("lettura della sequenza\n");
    Sequence q;
    CHECK (parseSequence ("click ping click sub", q) && q.size == 4 && q.steps[0] == click && q.steps[1] == ping && q.steps[3] == sub, "base");
    CHECK (parseSequence ("cl pi . su", q) && q.size == 4 && q.steps[2] == pausa, "abbreviazioni e pausa");
    CHECK (parseSequence ("Rumore, DIGITALE raffica", q) && q.size == 3 && q.steps[0] == rumore && q.steps[2] == raffica, "maiuscole e virgole");
    CHECK (parseSequence ("noise digital buzz", q) && q.steps[0] == rumore && q.steps[1] == digitale && q.steps[2] == raffica, "nomi inglesi");
    CHECK (! parseSequence ("abc", q), "testo non valido");
    CHECK (! parseSequence (". . pausa", q), "solo pause");
    CHECK (parseSequence ("x click zz", q) && q.size == 1, "token ignorati");
}

static void testEachSound()
{
    std::printf ("ogni suono: durata, valori finiti, livello, nessun click alla fine\n");
    for (int s = 0; s < numSounds; ++s)
    {
        Engine e; e.prepare (SR);
        Sequence q; q.steps[0] = s; q.size = 1; e.setSequence (0, q);
        const double dur = 80.0;
        auto st = onlySound (s, dur);
        Trigger t; t.velocity = 1.0;
        e.trigger (st, t);
        auto o = render (e, 20000);
        const int len = (int) std::lround (dur * SR / 1000.0);
        double peak = 0.0; int lastNonZero = -1; bool finite = true;
        for (int i = 0; i < 20000; ++i)
        {
            const float v = o.l[(size_t) i];
            if (! std::isfinite (v)) finite = false;
            peak = std::max (peak, (double) std::abs (v));
            if (v != 0.0f) lastNonZero = i;
        }
        // al centro: L = R = 0.707 * segnale
        const double rel = peak / 0.7071;
        double tail = 0.0;
        for (int i = len - 3; i < len; ++i) tail = std::max (tail, (double) std::abs (o.l[(size_t) i]));
        std::printf ("  %-9s picco %.3f, ultimo campione non nullo %d (durata %d), coda %.2e\n",
                     soundName (s), rel, lastNonZero, len, tail);
        CHECK (finite, "%s: valori non finiti", soundName (s));
        // Il click si spegne da solo prima (la risonanza del filtro decade), gli altri arrivano a fine durata.
        CHECK (lastNonZero < len && (s == click || lastNonZero > len * 9 / 10), "%s: durata sbagliata (%d invece di %d)", soundName (s), lastNonZero, len);
        CHECK (rel > 0.2 && rel < 1.6, "%s: picco %.3f fuori da [0.2, 1.6]", soundName (s), rel);
        CHECK (tail < 0.01 * peak + 1e-4, "%s: la coda non arriva a zero (%.3e)", soundName (s), tail);
        CHECK (e.activeVoices() == 0, "%s: voce ancora attiva", soundName (s));
    }
}

static void testPitch()
{
    std::printf ("altezze\n");
    {
        Engine e; e.prepare (SR);
        Sequence q; q.steps[0] = ping; q.size = 1; e.setSequence (0, q);
        auto st = onlySound (ping, 500.0, 1000.0, 0.0);
        e.trigger (st, Trigger());
        auto o = render (e, 24000);
        const double f = zeroCrossFreq (o.l, 1000, 20000);
        CHECK (std::abs (f / 1000.0 - 1.0) < 0.002, "ping 1000 Hz: %.2f", f);
        CHECK (o.l[0] == 0.0f, "ping: il primo campione non e' zero (%g)", (double) o.l[0]);
    }
    {
        Engine e; e.prepare (SR);
        Sequence q; q.steps[0] = sub; q.size = 1; e.setSequence (0, q);
        auto st = onlySound (sub, 1000.0, 50.0, 12.0);
        e.trigger (st, Trigger());
        auto o = render (e, 48000);
        const double f = zeroCrossFreq (o.l, 12000, 40000);  // dopo la caduta
        CHECK (std::abs (f / 50.0 - 1.0) < 0.01, "sub 50 Hz dopo la caduta: %.2f", f);
        const double fStart = zeroCrossFreq (o.l, 0, 1200);
        CHECK (fStart > 70.0, "sub: la caduta non parte piu' in alto (%.1f Hz)", fStart);
    }
    {
        Engine e; e.prepare (SR);
        Sequence q; q.steps[0] = digitale; q.size = 1; e.setSequence (0, q);
        auto st = onlySound (digitale, 300.0, 1000.0, 0.0);
        e.trigger (st, Trigger());
        auto o = render (e, 16000);
        const double f = zeroCrossFreq (o.l, 100, 8000);
        CHECK (std::abs (f / 1000.0 - 1.0) < 0.01, "digitale 1000 Hz: %.2f", f);
    }
    {
        // Intonazione sulla nota: 440 Hz al posto dell'altezza del controllo.
        Engine e; e.prepare (SR);
        Sequence q; q.steps[0] = ping; q.size = 1; e.setSequence (0, q);
        auto st = onlySound (ping, 500.0, 1000.0, 0.0);
        Trigger t; t.freqHz = 440.0;
        e.trigger (st, t);
        auto o = render (e, 24000);
        CHECK (std::abs (zeroCrossFreq (o.l, 1000, 20000) / 440.0 - 1.0) < 0.002, "ping intonato");
        st.tune = false; e.reset(); e.setSequence (0, q);
        e.trigger (st, t);
        o = render (e, 24000);
        CHECK (std::abs (zeroCrossFreq (o.l, 1000, 20000) / 1000.0 - 1.0) < 0.002, "ping con intona spento");
    }
    {
        // Spostamento d'ottava (modo Tasti).
        Engine e; e.prepare (SR);
        auto st = onlySound (ping, 500.0, 500.0, 0.0);
        Trigger t; t.forced = ping; t.octave = 1.0;
        e.trigger (st, t);
        auto o = render (e, 24000);
        CHECK (std::abs (zeroCrossFreq (o.l, 1000, 20000) / 1000.0 - 1.0) < 0.002, "ottava sopra");
    }
    {
        // Raffica: intervallo fra i click = 1 / frequenza.
        Engine e; e.prepare (SR);
        auto st = onlySound (raffica, 500.0, 100.0, 1.0);
        Trigger t; t.forced = raffica;
        e.trigger (st, t);
        auto o = render (e, 24000);
        std::vector<int> peaks;
        for (int i = 1; i < 20000; ++i)
            if (o.l[(size_t) i] - o.l[(size_t) i - 1] > 0.05f) { peaks.push_back (i); i += 50; }
        const double period = peaks.size() > 2 ? (double) (peaks.back() - peaks.front()) / (peaks.size() - 1) : 0.0;
        CHECK (std::abs (period - 480.0) < 1.0, "raffica 100 Hz: periodo %.2f campioni", period);
    }
    {
        // Click: tono basso piu' scuro (meno passaggi per zero) del tono alto.
        auto crossings = [] (double tone)
        {
            Engine e; e.prepare (SR);
            auto st = onlySound (click, 50.0, tone, 0.8);
            Trigger t; t.forced = click;
            e.trigger (st, t);
            auto o = render (e, 2400);
            int c = 0;
            for (int i = 1; i < 2400; ++i) c += (o.l[(size_t) i - 1] <= 0.0f) != (o.l[(size_t) i] <= 0.0f);
            return c;
        };
        const int lo = crossings (300.0), hi = crossings (6000.0);
        CHECK (lo < hi, "click: tono basso %d passaggi, alto %d", lo, hi);
    }
}

static void testDeterminism()
{
    std::printf ("casualita' 0: la sequenza scorre esattamente\n");
    Engine e; e.prepare (SR);
    Sequence q; parseSequence ("click ping . sub rumore", q); e.setSequence (0, q);
    Settings st;
    const int expected[] = { click, ping, pausa, sub, rumore, click, ping, pausa, sub, rumore };
    for (int i = 0; i < 10; ++i)
    {
        const int got = e.trigger (st, Trigger());
        CHECK (got == expected[i], "evento %d: %s invece di %s", i, soundName (got), soundName (expected[i]));
    }

    std::printf ("stesso seme, stessa uscita (casualita' 0.7)\n");
    st.randomness = 0.7;
    auto run = [&] (Engine& en)
    {
        Out o; o.l.assign (96000, 0.0f); o.r.assign (96000, 0.0f);
        std::vector<int> chosen;
        for (int k = 0; k < 40; ++k)
        {
            chosen.push_back (en.trigger (st, Trigger()));
            en.render (o.l.data() + k * 2400, o.r.data() + k * 2400, 2400);
        }
        return std::make_pair (o, chosen);
    };
    Engine a; a.prepare (SR); a.setSequence (0, q);
    Engine b; b.prepare (SR); b.setSequence (0, q);
    auto ra = run (a), rb = run (b);
    CHECK (ra.second == rb.second && ra.first.l == rb.first.l && ra.first.r == rb.first.r, "due motori con lo stesso seme differiscono");
    a.restart();
    auto rc = run (a);
    CHECK (rc.second == ra.second, "dopo restart() le scelte non si ripetone");
    int differ = 0;
    for (int k = 0; k < 40; ++k) differ += ra.second[(size_t) k] != expected[k % 5];
    CHECK (differ > 5, "con casualita' 0.7 quasi nessuna scelta cambia (%d su 40)", differ);
}

static void testWeights()
{
    std::printf ("pesi rispettati (20000 eventi)\n");
    Engine e; e.prepare (SR);
    Sequence q; parseSequence ("ping", q); e.setSequence (0, q);
    Settings st;
    st.randomness = 1.0;
    st.weights = { 10, 0, 30, 0, 60, 0 };
    Engine f; f.prepare (SR); f.setSequence (0, q);
    int c2[numSounds] = {};
    for (int k = 0; k < 20000; ++k) { const int s = f.trigger (st, Trigger()); if (s >= 0) ++c2[s]; }
    const double exp[numSounds] = { 0.1, 0.0, 0.3, 0.0, 0.6, 0.0 };
    for (int s = 0; s < numSounds; ++s)
    {
        const double p = c2[s] / 20000.0;
        CHECK (std::abs (p - exp[s]) < 0.015, "%s: frequenza %.3f invece di %.2f", soundName (s), p, exp[s]);
    }
    std::printf ("  frequenze: click %.3f, sub %.3f, digitale %.3f, ping %.3f\n", c2[click] / 20000.0, c2[sub] / 20000.0, c2[digitale] / 20000.0, c2[ping] / 20000.0);

    std::printf ("casualita' 0.5 con un solo weight: meta' dei passi sostituiti\n");
    Engine g; g.prepare (SR);
    parseSequence ("click", q); g.setSequence (0, q);
    st.randomness = 0.5; st.weights = { 0, 0, 100, 0, 0, 0 };
    int subs = 0;
    for (int k = 0; k < 20000; ++k) subs += g.trigger (st, Trigger()) == sub;
    CHECK (std::abs (subs / 20000.0 - 0.5) < 0.015, "frazione sostituita %.3f", subs / 20000.0);

    std::printf ("pesi tutti a zero: resta la sequenza\n");
    st.randomness = 1.0; st.weights = { 0, 0, 0, 0, 0, 0 };
    bool allClick = true;
    for (int k = 0; k < 100; ++k) allClick = allClick && g.trigger (st, Trigger()) == click;
    CHECK (allClick, "con pesi nulli la sequenza viene cambiata");
}

static void testVariations()
{
    std::printf ("variazioni proporzionali alla casualita'\n");
    // Con casualita' 1 la durata di un ping varia; con 0 no.
    auto lengths = [] (double rnd)
    {
        std::vector<int> lens;
        Engine e; e.prepare (SR);
        Sequence q; q.steps[0] = ping; q.size = 1; e.setSequence (0, q);
        Settings st; st.randomness = rnd; st.weights = { 0, 100, 0, 0, 0, 0 };
        st.s[ping].durMs = 50.0;
        for (int k = 0; k < 20; ++k)
        {
            e.trigger (st, Trigger());
            auto o = render (e, 12000);
            int last = 0;
            for (int i = 0; i < 12000; ++i) if (o.l[(size_t) i] != 0.0f) last = i;
            lens.push_back (last);
        }
        return lens;
    };
    auto l0 = lengths (0.0), l1 = lengths (1.0);
    int distinct0 = 0, distinct1 = 0;
    for (size_t i = 1; i < l0.size(); ++i) { distinct0 += l0[i] != l0[0]; distinct1 += l1[i] != l1[0]; }
    CHECK (distinct0 == 0, "casualita' 0: durate diverse");
    CHECK (distinct1 > 10, "casualita' 1: durate quasi tutte uguali (%d)", distinct1);
}

static void testPolyphonyAndStealing()
{
    std::printf ("polifonia e furto delle voci senza click\n");
    Engine e; e.prepare (SR);
    Settings st;
    for (auto& s : st.s) { s.levelDb = -30.0; s.durMs = 1500.0; }
    st.s[ping].durMs = 2000.0;
    Out o; o.l.assign (96000, 0.0f); o.r.assign (96000, 0.0f);
    int maxActive = 0;
    for (int k = 0; k < 60; ++k)
    {
        Trigger t; t.forced = ping; t.freqHz = 0.0;
        st.s[ping].pitch = 200.0 + 37.0 * k;
        e.trigger (st, t);
        e.render (o.l.data() + k * 800, o.r.data() + k * 800, 800);
        maxActive = std::max (maxActive, e.activeVoices());
    }
    CHECK (maxActive <= Engine::maxVoices, "voci attive %d", maxActive);
    // salto massimo fra campioni consecutivi rispetto al segnale normale
    double maxStep = 0.0, maxAbs = 0.0; bool finite = true;
    for (size_t i = 1; i < 48000; ++i)
    {
        if (! std::isfinite (o.l[i])) finite = false;
        maxStep = std::max (maxStep, (double) std::abs (o.l[i] - o.l[i - 1]));
        maxAbs = std::max (maxAbs, (double) std::abs (o.l[i]));
    }
    // un ping a 2400 Hz e -30 dB ha salto massimo ~ 2*pi*2400/48000*0.0316*0.707 = 0.007 per voce
    std::printf ("  voci attive max %d, salto max %.4f, ampiezza max %.3f\n", maxActive, maxStep, maxAbs);
    CHECK (finite, "valori non finiti");
    CHECK (maxStep < 0.08, "salto max %.4f: possibile click al furto delle voci", maxStep);
}

int main()
{
    testParse();
    testEachSound();
    testPitch();
    testDeterminism();
    testWeights();
    testVariations();
    testPolyphonyAndStealing();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
