// Test delle novita' della 0.2 (Impulsi / Risposta): "s" come pausa, traduzione della
// sequenza, eventi silenziosi per l'Avvio, digitale e ping senza alias, saturazione,
// limitatore di sicurezza, Avvio. Uscita 0 se tutto passa.

#include "../src/sounds/SoundEngine.h"
#include "../src/sounds/Output.h"
#include "../src/sounds/Avvio.h"

#include <cmath>
#include <cstdio>
#include <vector>

using namespace impulsi;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FALLITO riga %d: ", __LINE__); \
    std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr double SR = 48000.0;
constexpr double PI = 3.14159265358979323846;

static std::vector<float> renderMono (Engine& e, int n)
{
    std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);
    for (int done = 0; done < n; done += 512)
        e.render (l.data() + done, r.data() + done, std::min (512, n - done));
    for (int i = 0; i < n; ++i) l[(size_t) i] += r[(size_t) i];
    return l;
}

// Spettro (in dB, finestra di Hann) di x[from .. from+len), a passi di df Hz.
static double levelAt (const std::vector<float>& x, int from, int len, double f)
{
    double re = 0.0, im = 0.0;
    for (int i = 0; i < len; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * PI * i / (len - 1));
        const double ph = 2.0 * PI * f * i / SR;
        re += w * x[(size_t) (from + i)] * std::cos (ph);
        im -= w * x[(size_t) (from + i)] * std::sin (ph);
    }
    return 20.0 * std::log10 (std::sqrt (re * re + im * im) + 1e-30);
}

// Livello piu' alto fuori dalle armoniche di f0 (oltre +-guard Hz), sotto 20 kHz,
// relativo alla fondamentale.
static double worstAlias (const std::vector<float>& x, int from, int len, double f0, double guard, double fromHz = 50.0)
{
    const double fund = levelAt (x, from, len, f0);
    double worst = -300.0;
    for (double f = fromHz; f < 20000.0; f += 25.0)
    {
        bool nearHarmonic = false;
        for (double h = f0; h < 0.5 * SR; h += f0)
            if (std::abs (f - h) < guard) nearHarmonic = true;
        if (! nearHarmonic)
            worst = std::max (worst, levelAt (x, from, len, f) - fund);
    }
    return worst;
}

static void testPausaS()
{
    std::printf ("\"s\" da sola e' una pausa\n");
    Sequence q;
    CHECK (parseSequence ("click s ping", q) && q.size == 3 && q.steps[1] == pausa, "click s ping");
    CHECK (parseSequence ("su s", q) && q.size == 2 && q.steps[0] == sub && q.steps[1] == pausa, "su resta sub");
    CHECK (! parseSequence ("s s .", q), "solo pause");
}

static void testDescribe()
{
    std::printf ("traduzione della sequenza\n");
    auto d = describeSequence ("cl xx 3 t . s Ping");
    CHECK (d.size() == 7, "sette parole (%d)", (int) d.size());
    if (d.size() == 7)
    {
        CHECK (d[0].ok && d[0].what == "click", "cl = click (%s)", d[0].what.c_str());
        CHECK (! d[1].ok && d[1].what.find ("not a sound") != std::string::npos, "xx: %s", d[1].what.c_str());
        CHECK (! d[2].ok && d[2].what.find ("no lengths") != std::string::npos, "3: %s", d[2].what.c_str());
        CHECK (! d[3].ok && d[3].what.find ("triplets") != std::string::npos, "t: %s", d[3].what.c_str());
        CHECK (d[4].ok && d[4].what == "rest" && d[5].ok && d[5].what == "rest", "pause");
        CHECK (d[6].ok && d[6].what == "ping", "maiuscole");
    }
    d = describeSequence ("   ");
    CHECK (d.size() == 1 && ! d[0].ok && d[0].what.find ("empty") != std::string::npos, "vuota");
    d = describeSequence (". s");
    CHECK (d.size() == 3 && ! d[2].ok && d[2].what.find ("only rests") != std::string::npos, "solo pause");
    d = describeSequence ("x");
    CHECK (d.size() == 2 && ! d[0].ok && d[0].what.find ("one letter") != std::string::npos
           && d[1].what.find ("no valid sound") != std::string::npos, "una lettera: %s", d[0].what.c_str());
    std::string many;
    for (int i = 0; i < 65; ++i) many += "cl ";
    d = describeSequence (many);
    CHECK (d.size() == 65 && d[63].ok && ! d[64].ok && d[64].what.find ("64 steps") != std::string::npos, "65 passi");

    // Le parole valide della traduzione sono esattamente i passi letti dal motore.
    Sequence q;
    const std::string t = "ra di , ru; su pi cl . s zz";
    parseSequence (t, q);
    d = describeSequence (t);
    int k = 0; bool same = true;
    for (const auto& i : d)
        if (i.ok) { same = same && k < q.size && soundName (q.steps[(size_t) k]) == i.what; ++k; }
    CHECK (same && k == q.size, "traduzione = lettura");
}

static void testSilent()
{
    std::printf ("eventi silenziosi (Avvio spento, riferimento brano)\n");
    Settings st;
    st.randomness = 0.6;
    Sequence q; parseSequence ("click ping sub rumore digitale raffica", q);
    Engine a, b;
    a.prepare (SR); b.prepare (SR);
    a.setSequence (0, q); b.setSequence (0, q);
    Trigger t; t.velocity = 1.0;
    bool sameTypes = true;
    for (int i = 0; i < 40; ++i)
    {
        const bool silentNow = (i % 3) == 0;
        const int ta = a.trigger (st, t, silentNow);
        const int tb = b.trigger (st, t, false);
        sameTypes = sameTypes && ta == tb;
        if (silentNow)
            CHECK (a.activeVoices() == 0 || i > 0, "nessuna voce dopo un evento silenzioso");
    }
    CHECK (sameTypes, "la sequenza e la casualita' avanzano allo stesso modo");
    Engine c; c.prepare (SR); c.setSequence (0, q);
    c.trigger (st, t, true);
    CHECK (c.activeVoices() == 0, "evento silenzioso: nessuna voce");
    const auto x = renderMono (c, 4800);
    double peak = 0.0; for (float v : x) peak = std::max (peak, (double) std::abs (v));
    CHECK (peak == 0.0, "evento silenzioso: silenzio");
}

static std::vector<float> oneSound (int s, double pitch, double chr, double durMs, int n)
{
    Engine e; e.prepare (SR);
    Settings st;
    st.tune = false;
    st.s[(size_t) s].levelDb = 0.0;
    st.s[(size_t) s].pitch = pitch;
    st.s[(size_t) s].chr = chr;
    st.s[(size_t) s].durMs = durMs;
    Trigger t; t.velocity = 1.0; t.forced = s;
    e.trigger (st, t);
    return renderMono (e, n);
}

static void testDigitaleAlias()
{
    std::printf ("digitale fino a 12 kHz senza alias (sporcizia 0)\n");
    CHECK (spec (digitale).pitch.hi == 12000.0, "limite 12 kHz");
    for (double f : { 8100.0, 9100.0, 10700.0, 11900.0, 12000.0 })
    {
        const auto x = oneSound (digitale, f, 0.0, 1000.0, 48000);
        const double w = worstAlias (x, 4000, 8192, f, 300.0);
        std::printf ("    %5.0f Hz: componente fuori armonica piu' alta %.1f dB\n", f, w);
        CHECK (w < -60.0, "%.0f Hz: alias a %.1f dB", f, w);
    }
}

static void testPing()
{
    std::printf ("ping fino a 16 kHz, caduta senza alias\n");
    CHECK (spec (ping).pitch.hi == 16000.0, "limite 16 kHz");
    const auto x = oneSound (ping, 16000.0, 0.0, 500.0, 24000);
    const double fund = levelAt (x, 2000, 8192, 16000.0);
    const double other = worstAlias (x, 2000, 8192, 16000.0, 300.0);
    CHECK (fund > 40.0 && other < -60.0, "ping a 16 kHz pulito (%.1f dB fuori)", other);

    // Caduta di 24 semitoni da 16 kHz: in partenza 64 kHz. Niente sotto i 15 kHz.
    const auto y = oneSound (ping, 16000.0, 24.0, 300.0, 14400);
    double low = -300.0, total = -300.0;
    for (int from = 0; from + 2048 < 14400; from += 1024)
    {
        for (double f = 100.0; f < 15000.0; f += 50.0) low = std::max (low, levelAt (y, from, 2048, f));
        for (double f = 15000.0; f < 22000.0; f += 50.0) total = std::max (total, levelAt (y, from, 2048, f));
    }
    std::printf ("    caduta 24 st da 16 kHz: sotto 15 kHz %.1f dB rispetto al picco\n", low - total);
    CHECK (low - total < -60.0, "alias della caduta a %.1f dB", low - total);
}

static void testSaturation()
{
    std::printf ("saturazione\n");
    std::vector<float> a (1000), b;
    for (int i = 0; i < 1000; ++i) a[(size_t) i] = (float) (0.9 * std::sin (i * 0.05));
    b = a;
    saturate (b.data(), nullptr, 1000, 0.0);
    CHECK (a == b, "a 0 %% il suono e' identico");
    std::vector<float> s1 { 0.001f }, s2 { 0.001f };
    saturate (s1.data(), s2.data(), 1, 1.0);
    CHECK (std::abs (s1[0] - 0.001f) < 1e-5 && s2[0] == s1[0], "segnali piccoli: guadagno 1");
    std::vector<float> big { 1.0f, -1.0f, 0.5f, 0.1f };
    saturate (big.data(), nullptr, 4, 0.2);
    CHECK (big[0] < 0.7f && big[1] == -big[0] && big[2] < 0.5f && big[2] > 0.43f && big[3] > 0.099f,
           "al 20 %%: picchi arrotondati, il resto quasi uguale (%.3f %.3f %.4f)", big[0], big[2], big[3]);
}

static void testLimiter()
{
    std::printf ("limitatore di sicurezza\n");
    SafetyLimiter lim; lim.prepare (SR);
    std::vector<float> l (48000), r (48000);
    for (int i = 0; i < 48000; ++i)
    {
        l[(size_t) i] = (float) (0.88 * std::sin (i * 0.01));
        r[(size_t) i] = (float) (0.5 * std::sin (i * 0.013));
    }
    auto l0 = l, r0 = r;
    float* io[2] = { l.data(), r.data() };
    lim.process (io, 2, 48000);
    CHECK (l == l0 && r == r0 && lim.minGain() == 1.0, "sotto -1 dBFS non tocca niente");

    for (int i = 0; i < 48000; ++i) l[(size_t) i] = (float) (4.0 * std::sin (i * 0.01)), r[(size_t) i] = 0.0f;
    lim.reset();
    lim.process (io, 2, 48000);
    double peak = 0.0;
    for (float v : l) peak = std::max (peak, (double) std::abs (v));
    CHECK (peak <= 1.0, "mai sopra 0 dBFS (%.4f)", peak);
    CHECK (peak > 0.85, "il segnale resta (%.3f)", peak);

    std::vector<float> nanv { NAN, INFINITY, 0.5f };
    float* io2[1] = { nanv.data() };
    lim.reset();
    lim.process (io2, 1, 3);
    CHECK (nanv[0] == 0.0f && nanv[1] == 0.0f && std::isfinite (nanv[2]), "valori non finiti a zero");
}

static void testStartGate()
{
    std::printf ("Avvio\n");
    bool started = false;
    {
        StartGate g;
        CHECK (! g.update (true, StartQuant::sixteenth, true, 0.0, 4.0, 0.0) && g.open (0.0, true, started) && ! started,
               "acceso dall'inizio: suona subito, come la 0.1");
    }
    {
        StartGate g;
        g.update (false, StartQuant::sixteenth, true, 1.0, 4.0, 0.0);
        CHECK (! g.open (1.05, true, started), "spento: non suona");
        g.update (true, StartQuant::sixteenth, true, 1.1, 4.0, 0.0);
        CHECK (g.isPending() && std::abs (g.startAt() - 1.25) < 1e-12, "1/16: dal sedicesimo successivo (%.3f)", g.startAt());
        CHECK (! g.open (1.2, true, started) && ! started, "prima del punto: no");
        CHECK (g.open (1.25, true, started) && started, "al punto: si', e scatta");
        CHECK (g.open (1.3, true, started) && ! started, "dopo: si', senza scattare di nuovo");
    }
    {
        StartGate g;
        g.update (false, StartQuant::bar, true, 5.0, 4.0, 4.0);
        g.update (true, StartQuant::bar, true, 5.0, 4.0, 4.0);
        CHECK (std::abs (g.startAt() - 8.0) < 1e-12, "1 battuta: dalla battuta successiva (%.3f)", g.startAt());
        g.update (true, StartQuant::bar, true, 6.0, 3.0, 6.0);
        CHECK (std::abs (g.startAt() - 8.0) < 1e-12, "resta il punto calcolato");
        g.update (true, StartQuant::bar, true, 0.5, 4.0, 0.0);
        CHECK (std::abs (g.startAt() - 4.0) < 1e-12, "salto indietro (loop): punto ricalcolato (%.3f)", g.startAt());
    }
    {
        StartGate g;
        g.update (false, StartQuant::none, true, 2.0, 4.0, 0.0);
        g.update (true, StartQuant::none, true, 2.3, 4.0, 0.0);
        CHECK (g.open (2.3, true, started) && started, "nessuna quantizzazione: subito");
    }
    {
        StartGate g;
        g.update (false, StartQuant::bar, false, 2.0, 4.0, 0.0);
        CHECK (g.update (true, StartQuant::bar, false, 2.0, 4.0, 0.0) && g.isRunning(), "trasporto fermo: immediately");
    }
    {
        StartGate g;
        g.update (true, StartQuant::sixteenth, true, 0.0, 4.0, 0.0);
        g.update (false, StartQuant::sixteenth, true, 1.0, 4.0, 0.0);
        CHECK (! g.isRunning() && ! g.isPending(), "spento durante il brano");
    }
}

int main()
{
    testPausaS();
    testDescribe();
    testSilent();
    testDigitaleAlias();
    testPing();
    testSaturation();
    testLimiter();
    testStartGate();
    std::printf (failures == 0 ? "\nTUTTI I TEST PASSATI\n" : "\n%d TEST FALLITI\n", failures);
    return failures == 0 ? 0 : 1;
}
