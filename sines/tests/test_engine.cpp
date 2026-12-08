// Test numerici del motore di Seni. Uscita 0 se tutti passano.
#include "../src/Engine.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <vector>

using namespace seni;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLITO riga %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.14159265358979323846;

struct Out { std::vector<float> L, R; };

struct Ev { long sample; MidiEvent::Type type; int note; float vel; };

// Simula l'host: blocchi, eventi MIDI, trasporto che avanza (bpmAt permette rampe).
static Out render (Engine& e, const Params& p, long total, std::vector<Ev> evs, int block = 512,
                   std::function<double (long)> bpmAt = nullptr, bool playing = true, int channels = 2)
{
    Out o; o.L.assign ((size_t) total, 0.0f); o.R.assign ((size_t) total, 0.0f);
    double ppq = 0.0;
    size_t ei = 0;
    std::vector<MidiEvent> buf;
    for (long s = 0; s < total; s += block)
    {
        const int n = (int) std::min<long> (block, total - s);
        buf.clear();
        while (ei < evs.size() && evs[ei].sample < s + n)
        {
            MidiEvent m; m.sample = (int) (evs[ei].sample - s); m.type = evs[ei].type; m.note = evs[ei].note; m.velocity = evs[ei].vel;
            buf.push_back (m); ++ei;
        }
        Transport t; t.playing = playing; t.hasPpq = playing; t.ppq = ppq; t.bpm = bpmAt ? bpmAt (s) : 120.0;
        float* io[2] = { o.L.data() + s, o.R.data() + s };
        e.process (io, channels, n, p, t, buf.data(), (int) buf.size());
        ppq += n * t.bpm / (60.0 * SR);
    }
    return o;
}

static Params pure()
{
    Params p;
    p.decayMs = 1.0; p.sustain = 1.0; p.releaseMs = 50.0; p.level = 1.0; p.velSens = 0.0;
    return p;
}

// Frequenza con gli zeri in salita (interpolati) fra a e b.
static double zeroFreq (const std::vector<float>& x, long a, long b)
{
    double first = -1, last = -1; int count = 0;
    for (long i = a + 1; i < b; ++i)
        if (x[(size_t) i - 1] < 0.0f && x[(size_t) i] >= 0.0f)
        {
            const double t = i - 1 + x[(size_t) i - 1] / (x[(size_t) i - 1] - x[(size_t) i]);
            if (first < 0) first = t; else ++count;
            last = t;
        }
    return count > 0 ? count / ((last - first) / SR) : 0.0;
}

// Ampiezza di una componente a frequenza f (finestra di Hann, corretta).
static double amp (const std::vector<float>& x, long a, long b, double f)
{
    double re = 0, im = 0, ws = 0;
    const long n = b - a;
    for (long i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2 * PI * i / (n - 1));
        const double ph = 2 * PI * f * i / SR;
        re += w * x[(size_t) (a + i)] * std::cos (ph);
        im -= w * x[(size_t) (a + i)] * std::sin (ph);
        ws += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / ws;
}
static double dB (double v) { return 20 * std::log10 (std::max (v, 1e-12)); }
static double freqOf (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

static void setLines (Engine& e, const char* partials, PartialMode mode, const char* times = "4", const char* accents = ">")
{
    PartialList pl; parsePartials (partials, mode, pl); e.setPartials (pl);
    TimeLine tl; parseTimes (times, tl); e.setTimes (tl);
    AccentLine al; parseAccents (accents, al); e.setAccents (al);
}

static void testParsers()
{
    std::printf ("righe di testo\n");
    PartialList pl;
    CHECK (parsePartials ("1 2:-6 3:-12 5", PartialMode::harmonics, pl) && pl.size == 4 && pl.items[1].ratio == 2.0 && pl.items[2].gainDb == -12.0, "armoniche");
    CHECK (parsePartials ("0 12:-6 19", PartialMode::intervals, pl) && pl.size == 3 && std::abs (pl.items[2].ratio - std::pow (2.0, 19.0 / 12.0)) < 1e-12, "intervalli");
    CHECK (parsePartials ("3/2 2.76:+3", PartialMode::harmonics, pl) && pl.size == 2 && pl.items[0].ratio == 1.5 && pl.items[1].gainDb == 3.0, "frazioni e +dB");
    CHECK (! parsePartials ("abc 0 -1", PartialMode::harmonics, pl), "armoniche non valide");
    auto d = describePartials ("1 2:-6 19 2x :3 4:", PartialMode::harmonics);
    CHECK (d.size() == 6 && d[0].ok && d[1].ok && d[2].ok && ! d[3].ok && ! d[4].ok && ! d[5].ok, "traduzione armoniche");
    CHECK (d[1].what == "harmonic 2 at -6 dB", "testo: %s", d[1].what.c_str());
    auto di = describePartials ("0 7 19 -12", PartialMode::intervals);
    CHECK (di[2].what == "+19 semitones (octave and fifth)", "testo: %s", di[2].what.c_str());
    CHECK (di[3].what == "-12 semitones (octave below)", "testo: %s", di[3].what.c_str());

    TimeLine tl;
    CHECK (parseTimes ("4 2 2t 1/2 4s", tl) && tl.size == 5 && std::abs (tl.steps[2].len16 - 4.0 / 3.0) < 1e-12 && tl.steps[4].rest, "tempi");
    auto dt = describeTimes ("3 2t 4s 2r 2~ x");
    CHECK (dt.size() == 6 && dt[0].ok && dt[1].ok && dt[2].ok && ! dt[3].ok && ! dt[4].ok && ! dt[5].ok, "traduzione tempi");
    CHECK (dt[1].what == "step 1⅓/16" && dt[2].what == "silent 4/16", "testo: %s | %s", dt[1].what.c_str(), dt[2].what.c_str());
    CHECK (formatSixteenths (6.5) == "6½" && formatSixteenths (16.0 / 3.0) == "5⅓", "formato misto");

    AccentLine al;
    CHECK (parseAccents ("> . - >..", al) && al.size == 6 && al.steps[0] == Accent::strong && al.steps[1] == Accent::weak && al.steps[2] == Accent::normal, "accenti");
    auto da = describeAccents ("> x 3");
    CHECK (da.size() == 3 && da[0].ok && ! da[1].ok && ! da[2].ok, "traduzione accenti");
}

static void testFrequencies()
{
    std::printf ("frequenze dei sines\n");
    Engine e; e.prepare (SR);
    Params p = pure();
    // un seno alla volta: frequenza esatta
    for (double h : { 1.0, 2.0, 3.0, 5.0, 2.76 })
    {
        char line[32]; std::snprintf (line, sizeof line, "%g", h);
        setLines (e, line, PartialMode::harmonics); e.reset();
        auto o = render (e, p, 96000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
        const double f = zeroFreq (o.L, 4800, 96000), expect = freqOf (57) * h;
        CHECK (std::abs (f - expect) < 0.005, "armonica %g: %.4f invece di %.4f", h, f, expect);
    }
    for (double st : { 0.0, 7.0, 12.0, 19.0, -12.0 })
    {
        char line[32]; std::snprintf (line, sizeof line, "%g", st);
        setLines (e, line, PartialMode::intervals); e.reset();
        auto o = render (e, p, 96000, { { 0, MidiEvent::noteOn, 60, 1.0f } });
        const double f = zeroFreq (o.L, 4800, 96000), expect = freqOf (60) * std::pow (2.0, st / 12.0);
        CHECK (std::abs (f - expect) < 0.005, "intervallo %g: %.4f invece di %.4f", st, f, expect);
    }
    // insieme: ampiezze come scritte (normalizzate sulla somma)
    setLines (e, "1 2:-6 3:-12 5:-18", PartialMode::harmonics); e.reset();
    auto o = render (e, p, 96000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    const double g[] = { 1.0, std::pow (10, -6 / 20.0), std::pow (10, -12 / 20.0), std::pow (10, -18 / 20.0) };
    const double norm = 1.0 / (g[0] + g[1] + g[2] + g[3]);
    const double h[] = { 1, 2, 3, 5 };
    for (int i = 0; i < 4; ++i)
    {
        const double a = amp (o.L, 9600, 96000, 220.0 * h[i]);
        CHECK (std::abs (dB (a) - dB (g[i] * norm)) < 0.05, "armonica %g: %.2f dB invece di %.2f", h[i], dB (a), dB (g[i] * norm));
    }
    CHECK (dB (amp (o.L, 9600, 96000, 880.0)) < -90.0, "componente spuria a 880 Hz: %.1f dB", dB (amp (o.L, 9600, 96000, 880.0)));
}

static void testWidth()
{
    std::printf ("larghezza: stonatura fra sinistra e destra\n");
    Engine e; e.prepare (SR);
    Params p = pure();
    for (double w : { 0.5, 1.0, 3.0 })
    {
        p.widthHz = w;
        setLines (e, "1", PartialMode::harmonics); e.reset();
        auto o = render (e, p, 192000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
        const double fl = zeroFreq (o.L, 4800, 192000), fr = zeroFreq (o.R, 4800, 192000);
        CHECK (std::abs ((fr - fl) - w) < 0.005 && std::abs (0.5 * (fl + fr) - 220.0) < 0.005, "larghezza %g: L %.4f R %.4f", w, fl, fr);
    }
    // secondo seno: stonatura opposta
    p.widthHz = 1.0;
    setLines (e, "1 3", PartialMode::harmonics); e.reset();
    auto o = render (e, p, 192000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    const double aL = amp (o.L, 9600, 192000, 660.5), aR = amp (o.R, 9600, 192000, 659.5);
    CHECK (aL > 0.4 && aR > 0.4, "secondo seno con stonatura opposta: %.3f %.3f", aL, aR);
}

static void testInharmonicity()
{
    std::printf ("inarmonicita'\n");
    Engine e; e.prepare (SR);
    Params p = pure(); p.inharmonicity = 1.0;
    setLines (e, "5", PartialMode::harmonics); e.reset();
    auto o = render (e, p, 96000, { { 0, MidiEvent::noteOn, 45, 1.0f } });
    const double f = zeroFreq (o.L, 4800, 96000), expect = 110.0 * 5.0 * std::sqrt (1.0 + 0.02 * 25.0) / std::sqrt (1.02);
    CHECK (std::abs (f - expect) < 0.005, "5a armonica stirata: %.4f invece di %.4f", f, expect);
    CHECK (std::abs (stretchedRatio (1.0, 1.0) - 1.0) < 1e-12, "the note non si sposta");
    std::printf ("  5a armonica con inarmonicita' 100%%: %.2f Hz invece di 550 (+%.1f%%)\n", f, 100 * (f / 550.0 - 1));
}

static void testAliasing()
{
    std::printf ("niente aliasing\n");
    Engine e; e.prepare (SR);
    Params p = pure();
    setLines (e, "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16", PartialMode::harmonics); e.reset();
    // Do6 = 1046,5 Hz: dalla 16a armonica oltre i 16 kHz
    auto o = render (e, p, 48000, { { 0, MidiEvent::noteOn, 84, 1.0f } });
    double worst = -300, worstF = 0;
    for (double f = 16100; f < 24000; f += 37.0)
    {
        const double a = dB (amp (o.L, 4800, 48000, f));
        if (a > worst) { worst = a; worstF = f; }
    }
    // componenti sotto i 16 kHz: le alias sarebbero ai riflessi di 48 kHz
    const double alias = dB (amp (o.L, 4800, 48000, 48000.0 - 16 * freqOf (84)));
    CHECK (worst < -100.0, "energia sopra 16 kHz: %.1f dB a %.0f Hz", worst, worstF);
    CHECK (alias < -100.0, "alias della 16a armonica: %.1f dB", alias);
    std::printf ("  massimo sopra 16 kHz: %.1f dB\n", worst);
}

static void testAttackAndEnd()
{
    std::printf ("attacco istantaneo, click d'attacco, fine senza click\n");
    Engine e; e.prepare (SR);
    Params p = pure(); p.attackMs = 0.0;
    setLines (e, "1", PartialMode::harmonics); e.reset();
    auto o = render (e, p, 9600, { { 0, MidiEvent::noteOn, 69, 1.0f } });
    double maxErr = 0;
    for (int i = 0; i < 200; ++i) maxErr = std::max (maxErr, std::abs (o.L[(size_t) i] - std::sin (2 * PI * 440.0 * i / SR)));
    CHECK (maxErr < 2e-3, "attacco istantaneo: scarto dal seno pieno %.2e", maxErr);
    CHECK (o.L[0] == 0.0f, "primo campione senza click: %g", (double) o.L[0]);

    p.click = 1.0; e.reset();
    auto c = render (e, p, 9600, { { 0, MidiEvent::noteOn, 69, 1.0f } });
    CHECK (std::abs (c.L[0]) > 0.5 && std::abs (c.L[5] - o.L[5]) < 1e-6, "click presente solo nei primi campioni: %g, %g", (double) c.L[0], (double) (c.L[5] - o.L[5]));
    std::printf ("  click d'attacco al 100%%: primo campione %.2f\n", (double) c.L[0]);

    // fine nota: rilascio minimo, niente salti
    p.click = 0.0; p.releaseMs = 0.0; e.reset();
    auto r = render (e, p, 24000, { { 0, MidiEvent::noteOn, 69, 1.0f }, { 4801, MidiEvent::noteOff, 69, 0.0f } });
    double maxStep = 0;
    for (size_t i = 4790; i < r.L.size(); ++i) maxStep = std::max (maxStep, (double) std::abs (r.L[i] - r.L[i - 1]));
    const double natural = 2 * PI * 440.0 / SR;
    CHECK (maxStep <= natural * 1.01, "fine nota: salto massimo %.4f (seno %.4f)", maxStep, natural);
    double tail = 0; for (size_t i = 20000; i < r.L.size(); ++i) tail = std::max (tail, (double) std::abs (r.L[i]));
    CHECK (tail < 1e-5, "dopo il rilascio: %.2e", tail);
}

static void testQuasi()
{
    std::printf ("quasi puro: seconda e terza armonica\n");
    Engine e; e.prepare (SR);
    Params p = pure(); p.quasi = 1.0;
    setLines (e, "1", PartialMode::harmonics); e.reset();
    auto o = render (e, p, 96000, { { 0, MidiEvent::noteOn, 43, 1.0f } });   // Sol2 = 98 Hz
    const double f = freqOf (43);
    const double a1 = amp (o.L, 9600, 96000, f), a2 = amp (o.L, 9600, 96000, 2 * f), a3 = amp (o.L, 9600, 96000, 3 * f);
    CHECK (std::abs (dB (a2 / a1) - dB (0.25)) < 0.05 && std::abs (dB (a3 / a1) - dB (0.15)) < 0.05, "98 Hz: 2a %.2f dB, 3a %.2f dB", dB (a2 / a1), dB (a3 / a1));
    std::printf ("  seno a 98 Hz: 2a armonica %.1f dB, 3a %.1f dB\n", dB (a2 / a1), dB (a3 / a1));
    e.reset();
    auto hi = render (e, p, 48000, { { 0, MidiEvent::noteOn, 84, 1.0f } });  // 1046 Hz: niente
    CHECK (dB (amp (hi.L, 4800, 48000, 2 * freqOf (84))) < -100.0, "seno acuto: nessuna armonica aggiunta");
    p.quasi = 0.0; e.reset();
    auto no = render (e, p, 96000, { { 0, MidiEvent::noteOn, 43, 1.0f } });
    CHECK (dB (amp (no.L, 9600, 96000, 2 * f)) < -100.0, "quasi a zero: seno puro");
}

static void testSubAndGlide()
{
    std::printf ("sub e portamento\n");
    Engine e; e.prepare (SR);
    Params p = pure(); p.subOctaves = 1; p.subGain = 0.5;
    setLines (e, "1", PartialMode::harmonics); e.reset();
    auto o = render (e, p, 96000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    const double a1 = amp (o.L, 9600, 96000, 220.0), as = amp (o.L, 9600, 96000, 110.0);
    CHECK (std::abs (dB (as / a1) - dB (0.5)) < 0.05, "sub un'ottava sotto: %.2f dB", dB (as / a1));
    CHECK (std::abs (amp (o.L, 9600, 96000, 110.0) - amp (o.R, 9600, 96000, 110.0)) < 1e-6, "sub uguale nei due canali");
    p.subOctaves = 2; e.reset();
    auto o2 = render (e, p, 96000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    CHECK (std::abs (dB (amp (o2.L, 9600, 96000, 55.0) / amp (o2.L, 9600, 96000, 220.0)) - dB (0.5)) < 0.05, "sub due ottave sotto");

    p = pure(); p.mono = true; p.glideMs = 100.0;
    e.reset();
    auto g = render (e, p, 72000, { { 0, MidiEvent::noteOn, 57, 1.0f }, { 24000, MidiEvent::noteOn, 69, 1.0f } });
    const double before = zeroFreq (g.L, 4800, 23000);
    const double mid = zeroFreq (g.L, 24000 + 2200, 24000 + 2600);     // attorno a 50 ms
    const double after = zeroFreq (g.L, 24000 + 6000, 72000);
    CHECK (std::abs (before - 220.0) < 0.01 && std::abs (after - 440.0) < 0.01, "portamento: prima %.3f, dopo %.3f", before, after);
    CHECK (std::abs (mid - 311.13) < 6.0, "a meta' portamento: %.1f Hz (atteso circa 311)", mid);
    std::printf ("  portamento 100 ms da 220 a 440 Hz: a meta' %.1f Hz\n", mid);
}

static void testPulse()
{
    std::printf ("pulsazione\n");
    Engine e; e.prepare (SR);
    Params p = pure(); p.pulseDepthDb = 18.0; p.pulseFall = 1.0;
    setLines (e, "1", PartialMode::harmonics, "4 2 2", "> . .");
    // passi attesi a 120 BPM: 1 sedicesimo = 6000 campioni
    const long expected[] = { 0, 24000, 36000, 48000, 72000, 84000, 96000 };
    for (int block : { 512, 1, 333 })
    {
        e.reset();
        std::vector<long> starts;
        Out o; o.L.assign (100000, 0); o.R.assign (100000, 0);
        double ppq = 0.0;
        for (long s = 0; s < 100000; s += block)
        {
            const int n = (int) std::min<long> (block, 100000 - s);
            Transport t; t.playing = true; t.hasPpq = true; t.ppq = ppq; t.bpm = 120.0;
            float* io[2] = { o.L.data() + s, o.R.data() + s };
            MidiEvent m; m.sample = 0; m.type = MidiEvent::noteOn; m.note = 57;
            e.process (io, 2, n, p, t, s == 0 ? &m : nullptr, s == 0 ? 1 : 0);
            for (int x : e.lastPulseStarts()) starts.push_back (s + x);
            ppq += n * 120.0 / (60.0 * SR);
        }
        CHECK (starts.size() >= 7, "blocco %d: %zu passi", block, starts.size());
        for (size_t i = 0; i < 7 && i < starts.size(); ++i)
            CHECK (starts[i] == expected[i], "blocco %d: passo %zu a %ld invece di %ld", block, i, starts[i], expected[i]);
    }
    // profondita': il forte all'inizio vale 0 dB, alla fine del passo -18 dB
    e.reset();
    auto o = render (e, p, 30000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    const double peak = amp (o.L, 400, 1600, 220.0), floor = amp (o.L, 22000, 23900, 220.0);
    std::printf ("  forte: inizio %.2f dB, fine passo %.2f dB\n", dB (peak), dB (floor));
    CHECK (std::abs (dB (peak)) < 1.0 && std::abs (dB (floor) + 18.0) < 1.5, "profondita': %.2f / %.2f dB", dB (peak), dB (floor));
    // senza caduta: forte 0 dB, debole -12 dB (due terzi della profondita')
    p.pulseFall = 0.0; e.reset();
    auto w = render (e, p, 40000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    const double strongFlat = amp (w.L, 1000, 23000, 220.0), weakFlat = amp (w.L, 25000, 35000, 220.0);
    CHECK (std::abs (dB (strongFlat)) < 0.05 && std::abs (dB (weakFlat) + 12.0) < 0.05, "senza caduta: forte %.2f, debole %.2f dB", dB (strongFlat), dB (weakFlat));
    std::printf ("  senza caduta: forte %.2f dB, debole %.2f dB\n", dB (strongFlat), dB (weakFlat));
    p.pulseFall = 1.0;

    // rampa di tempo: i passi cadono dove la posizione musicale li vuole
    e.reset();
    std::vector<long> starts; std::vector<double> ppqAt;
    {
        Out r; r.L.assign (200000, 0); r.R.assign (200000, 0);
        double ppq = 0.0;
        for (long s = 0; s < 200000; s += 1)
        {
            const double bpm = 120.0 - 60.0 * s / 200000.0;
            Transport t; t.playing = true; t.hasPpq = true; t.ppq = ppq; t.bpm = bpm;
            float* io[2] = { r.L.data() + s, r.R.data() + s };
            e.process (io, 2, 1, p, t, nullptr, 0);
            if (! e.lastPulseStarts().empty()) { starts.push_back (s); ppqAt.push_back (ppq); }
            ppq += bpm / (60.0 * SR);
        }
    }
    double worst = 0; const double bounds[] = { 0, 1.0, 1.5 };
    for (size_t i = 0; i < ppqAt.size(); ++i)
    {
        const double cyc = std::floor (ppqAt[i] / 2.0 + 1e-9);
        const double off = ppqAt[i] - cyc * 2.0;
        double best = 1e9; for (double b : bounds) best = std::min (best, std::abs (off - b));
        best = std::min (best, std::abs (off - 2.0));
        worst = std::max (worst, best);
    }
    CHECK (starts.size() >= 8 && worst < 120.0 / 60.0 / SR * 1.01, "rampa: %zu passi, scarto %.2e quarti", starts.size(), worst);
    std::printf ("  rampa 120 -> 60 BPM: %zu passi, scarto massimo %.3f quarti (meno di un campione)\n", starts.size(), worst);

    // passo muto
    setLines (e, "1", PartialMode::harmonics, "4 4s", ">"); e.reset();
    auto m = render (e, p, 60000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    CHECK (std::abs (dB (amp (m.L, 25000, 47000, 220.0)) + 18.0) < 0.5, "passo muto a -18 dB: %.2f", dB (amp (m.L, 25000, 47000, 220.0)));
}

static void testAvvio()
{
    std::printf ("Avvio\n");
    Engine e; e.prepare (SR);
    Params p = pure(); p.pulseDepthDb = 18.0;
    setLines (e, "1", PartialMode::harmonics, "4", ">");
    p.run = false; e.reset();
    auto o = render (e, p, 48000, { { 0, MidiEvent::noteOn, 57, 1.0f } });
    CHECK (std::abs (dB (amp (o.L, 4800, 48000, 220.0))) < 0.05, "Avvio spento: niente pulsazione (%.2f dB)", dB (amp (o.L, 4800, 48000, 220.0)));
    // accensione a meta' blocco con quantizzazione 1/16 e riferimento avvio
    p.refStart = true; p.startQuant = StartQuant::sixteenth;
    e.reset();
    std::vector<long> starts;
    Out r; r.L.assign (60000, 0); r.R.assign (60000, 0);
    double ppq = 0.0;
    for (long s = 0; s < 60000; s += 512)
    {
        const int n = (int) std::min<long> (512, 60000 - s);
        p.run = s >= 9000;
        Transport t; t.playing = true; t.hasPpq = true; t.ppq = ppq; t.bpm = 120.0;
        float* io[2] = { r.L.data() + s, r.R.data() + s };
        e.process (io, 2, n, p, t, nullptr, 0);
        for (int x : e.lastPulseStarts()) starts.push_back (s + x);
        ppq += n * 120.0 / (60.0 * SR);
    }
    // acceso nel blocco che inizia a 9216: il sedicesimo successivo e' 12000
    CHECK (! starts.empty() && starts[0] == 12000, "primo passo dopo l'avvio a %ld (atteso 12000)", starts.empty() ? -1L : starts[0]);
    CHECK (starts.size() >= 2 && starts[1] == 36000, "secondo passo a %ld (atteso 36000)", starts.size() > 1 ? starts[1] : -1L);
}

static void testPolyStress()
{
    std::printf ("polifonia e stress\n");
    unsigned s = 12345u;
    auto rnd = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / double (1u << 24); };
    long nonFinite = 0; double maxAbs = 0;
    for (int trial = 0; trial < 60; ++trial)
    {
        Engine e; e.prepare (rnd() < 0.5 ? 44100.0 : 96000.0);
        Params p;
        p.mode = rnd() < 0.5 ? PartialMode::harmonics : PartialMode::intervals;
        p.inharmonicity = rnd(); p.widthHz = 3 * rnd(); p.attackMs = rnd() < 0.5 ? 0 : 500 * rnd();
        p.decayMs = 2000 * rnd(); p.sustain = rnd(); p.releaseMs = 2000 * rnd(); p.tilt = rnd();
        p.click = rnd(); p.quasi = rnd(); p.subOctaves = (int) (rnd() * 3); p.subGain = rnd();
        p.mono = rnd() < 0.3; p.glideMs = 300 * rnd(); p.level = 0.5; p.pulseDepthDb = 24 * rnd(); p.pulseFall = rnd();
        setLines (e, p.mode == PartialMode::harmonics ? "1 2:-3 3:-6 4:-9 5:-12 7:-15 9 11 13" : "0 7 12 19 24 -12 31", p.mode, "3 3 2t 1/2 4s", "> . - .");
        std::vector<Ev> evs;
        for (int k = 0; k < 120; ++k)
        {
            const long at = (long) (rnd() * 200000);
            const int note = 24 + (int) (rnd() * 90);
            evs.push_back ({ at, MidiEvent::noteOn, note, (float) rnd() });
            evs.push_back ({ at + 100 + (long) (rnd() * 30000), MidiEvent::noteOff, note, 0.0f });
        }
        std::sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.sample < b.sample; });
        auto o = render (e, p, 240000, evs, 1 + (int) (rnd() * 1024));
        for (size_t i = 0; i < o.L.size(); ++i)
        {
            if (! std::isfinite (o.L[i]) || ! std::isfinite (o.R[i])) ++nonFinite;
            maxAbs = std::max (maxAbs, (double) std::max (std::abs (o.L[i]), std::abs (o.R[i])));
        }
    }
    CHECK (nonFinite == 0, "%ld campioni non finiti", nonFinite);
    CHECK (maxAbs < 16.0, "ampiezza massima %.2f", maxAbs);
    std::printf ("  60 prove con fino a 16 voci, ampiezza massima %.2f (livello 0,5)\n", maxAbs);

    // 20 note insieme: non piu' di 16 voci, nessun salto brusco
    Engine e; e.prepare (SR);
    Params p = pure(); p.level = 0.1;
    setLines (e, "1", PartialMode::harmonics);
    std::vector<Ev> evs;
    for (int k = 0; k < 20; ++k) evs.push_back ({ 1000 + k * 10, MidiEvent::noteOn, 40 + k, 1.0f });
    auto o = render (e, p, 48000, evs);
    CHECK (e.activeVoices() <= maxVoices, "voci attive %d", e.activeVoices());
    double step = 0; for (size_t i = 1; i < o.L.size(); ++i) step = std::max (step, (double) std::abs (o.L[i] - o.L[i - 1]));
    CHECK (step < 0.1, "voci rubate: salto massimo %.4f", step);
}

int main()
{
    testParsers();
    testFrequencies();
    testWidth();
    testInharmonicity();
    testAliasing();
    testAttackAndEnd();
    testQuasi();
    testSubAndGlide();
    testPulse();
    testAvvio();
    testPolyStress();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
