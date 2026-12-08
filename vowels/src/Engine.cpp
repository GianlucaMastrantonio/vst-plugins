#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace vocali
{

namespace
{
    constexpr double pi = 3.141592653589793;
    constexpr double ln10over20 = 0.11512925464970229;   // ln(10) / 20

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }

    // Tabella delle formanti del manuale di Csound (appendice "Formant Values"), voce di
    // tenore: frequenza in Hz, larghezza di banda in Hz, livello in dB rispetto alla prima.
    const VowelData table[numVowels] = {
        { 'a', {{ { 650, 80, 0 },  { 1080, 90, -6 },  { 2650, 120, -7 },  { 2900, 130, -8 },  { 3250, 140, -22 } }} },
        { 'e', {{ { 400, 70, 0 },  { 1700, 80, -14 }, { 2600, 100, -12 }, { 3200, 120, -14 }, { 3580, 120, -20 } }} },
        { 'i', {{ { 290, 40, 0 },  { 1870, 90, -15 }, { 2800, 100, -18 }, { 3250, 120, -20 }, { 3540, 120, -30 } }} },
        { 'o', {{ { 400, 40, 0 },  { 800, 80, -10 },  { 2600, 100, -12 }, { 2800, 120, -12 }, { 3000, 120, -26 } }} },
        { 'u', {{ { 350, 40, 0 },  { 600, 60, -20 },  { 2700, 100, -17 }, { 2900, 120, -14 }, { 3300, 120, -26 } }} },
    };

    bool parseNumber (const std::string& s, double& out)
    {
        if (s.empty()) return false;
        const auto slash = s.find ('/');
        char* end = nullptr;
        if (slash == std::string::npos)
        {
            out = std::strtod (s.c_str(), &end);
            return end != s.c_str() && *end == '\0';
        }
        const auto a = s.substr (0, slash), b = s.substr (slash + 1);
        char* ea = nullptr; char* eb = nullptr;
        const double num = std::strtod (a.c_str(), &ea);
        const double den = std::strtod (b.c_str(), &eb);
        if (ea == a.c_str() || *ea != '\0' || eb == b.c_str() || *eb != '\0' || den <= 0.0)
            return false;
        out = num / den;
        return true;
    }

    long long gcdll (long long a, long long b)
    {
        while (b != 0) { const long long t = a % b; a = b; b = t; }
        return a < 0 ? -a : a;
    }

    template <typename F>
    void forEachToken (const std::string& text, F&& f)
    {
        std::string token;
        for (char c : text)
        {
            if (std::isspace ((unsigned char) c) || c == ',' || c == ';')
            {
                if (! token.empty()) f (token);
                token.clear();
            }
            else
                token.push_back (c);
        }
        if (! token.empty()) f (token);
    }

    std::string lower (const std::string& s)
    {
        std::string t;
        for (char c : s) t.push_back ((char) std::tolower ((unsigned char) c));
        return t;
    }

    std::string quoted (const std::string& t) { return "'" + t + "'"; }

    std::string fmtNum (double v, int decimals = 2)
    {
        char buf[48];
        std::snprintf (buf, sizeof buf, "%.*f", decimals, v);
        std::string s = buf;
        if (s.find ('.') != std::string::npos)
        {
            while (! s.empty() && s.back() == '0') s.pop_back();
            if (! s.empty() && s.back() == '.') s.pop_back();
        }
        for (auto& c : s) if (c == ',') c = '.';
        return s;
    }

    int vowelIndex (char c)
    {
        switch (std::tolower ((unsigned char) c))
        {
            case 'a': return 0;
            case 'e': return 1;
            case 'i': return 2;
            case 'o': return 3;
            case 'u': return 4;
            default:  return -1;
        }
    }

    // Vocali accentate in UTF-8 (à á è é ì í ò ó ù ú, anche maiuscole): secondo byte dopo 0xC3.
    int accentedVowel (unsigned char second)
    {
        switch (second)
        {
            case 0xA0: case 0xA1: case 0x80: case 0x81: return 0;
            case 0xA8: case 0xA9: case 0x88: case 0x89: return 1;
            case 0xAC: case 0xAD: case 0x8C: case 0x8D: return 2;
            case 0xB2: case 0xB3: case 0x92: case 0x93: return 3;
            case 0xB9: case 0xBA: case 0x99: case 0x9A: return 4;
            default: return -1;
        }
    }

    // ---- riga dei tempi
    struct TimeToken { int status = 0; double v16 = 0.0; bool rest = false, clipped = false; std::string why; };

    TimeToken readTime (const std::string& token)
    {
        TimeToken r;
        std::string s = lower (token);
        bool triplet = false, rest = false;
        while (! s.empty() && (s.back() == 't' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : rest;
            if (flag) { r.status = 1; r.why = quoted (token) + ": suffix " + std::string (1, s.back()) + " repeated"; return r; }
            flag = true;
            s.pop_back();
        }
        double v = 0.0;
        if (s.empty()) { r.status = 1; r.why = quoted (token) + ": number missing"; return r; }
        if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": not a number";
            for (char c : s)
            {
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Vowels"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) goes in the vowels row"; break; }
                if (c == '>' || c == '.' || c == '-') { r.why = quoted (token) + ": there are no accents in Vowels"; break; }
                if (vowelIndex (c) >= 0 || (unsigned char) c >= 0x80) { r.why = quoted (token) + ": vowels go in their own row"; break; }
                if (std::isalpha ((unsigned char) c)) { r.why = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, use t or s"; break; }
            }
            return r;
        }
        if (v <= 0.0) { r.status = 1; r.why = quoted (token) + ": must be greater than zero"; return r; }
        if (triplet) v *= 2.0 / 3.0;
        if (v < minValue16) { v = minValue16; r.clipped = true; }
        if (v > maxValue16) { v = maxValue16; r.clipped = true; }
        r.v16 = v;
        r.rest = rest;
        return r;
    }

    // ---- riga delle vocali: un gettone puo' contenere piu' vocali attaccate
    struct VowelToken { int status = 0; std::vector<VowelStep> steps; std::string why; };

    VowelToken readVowels (const std::string& token)
    {
        VowelToken r;
        bool pending = false;
        bool trailing = false;
        auto fail = [&] (const std::string& why) { r.status = 1; r.why = quoted (token) + ": " + why; r.steps.clear(); return r; };
        for (size_t i = 0; i < token.size(); ++i)
        {
            const unsigned char c = (unsigned char) token[i];
            int v = -1;
            if (c == 0xC3 && i + 1 < token.size()) { v = accentedVowel ((unsigned char) token[i + 1]); if (v >= 0) ++i; }
            else if (c < 0x80) v = vowelIndex ((char) c);
            if (v >= 0)
            {
                r.steps.push_back ({ v, pending });
                pending = false;
                continue;
            }
            if (c == '~')
            {
                if (pending) return fail ("~ repeated, once is enough");
                pending = true;
                trailing = i + 1 == token.size();
                continue;
            }
            if (std::isdigit (c) || c == '/' || c == 't' || c == 's' || c == 'T' || c == 'S')
                return fail ("numbers, t and s go in the times row");
            if (c == 'r' || c == 'R') return fail ("r (reverse) is not used in Vowels");
            if (c == '>' || c == '.' || c == '-') return fail ("there are no accents in Vowels");
            if (c < 0x80 && std::isalpha (c)) return fail ("letter '" + std::string (1, (char) c) + "' is not a vowel, use a e i o u");
            return fail (c < 0x80 ? "'" + std::string (1, (char) c) + "' not recognised, use a e i o u and ~"
                                  : std::string ("character not recognised, use a e i o u and ~"));
        }
        if (pending)
        {
            if (r.steps.empty()) return fail ("~ on its own, attach it to the vowel: ~u");
            if (trailing && r.steps.size() == 1)
            {
                if (r.steps[0].glide) return fail ("~ repeated, once is enough");
                r.steps[0].glide = true;
            }
            else return fail ("~ at the end, write it before the vowel to glide to: a~o");
        }
        return r;
    }
}

// --------------------------------------------------------------- dati delle vocali

const VowelData& vowelData (int v) { return table[std::max (0, std::min (numVowels - 1, v))]; }
char vowelName (int v) { return vowelData (v).name; }

double voiceFactor (double voce) { return std::exp2 (clampD (voce, -100.0, 100.0) / 100.0); }
double clarityBwFactor (double n) { return std::exp2 ((50.0 - clampD (n, 0.0, 100.0)) / 25.0); }

FormantSet vowelFormants (int v, double voce, double nettezza, double sr)
{
    const auto& d = vowelData (v);
    const double vf = voiceFactor (voce), bf = clarityBwFactor (nettezza);
    const double top = 0.45 * (sr > 0.0 ? sr : 48000.0);
    FormantSet s;
    for (int i = 0; i < numFormants; ++i)
    {
        const double hz = clampD (d.f[(size_t) i].hz * vf, 20.0, top);
        s.hz[(size_t) i] = hz;
        s.bw[(size_t) i] = clampD (d.f[(size_t) i].bw * vf * bf, 1.0, 2.0 * hz);
        s.gain[(size_t) i] = std::exp (d.f[(size_t) i].db * ln10over20);
    }
    return s;
}

Correction formantCorrection (int v, double nettezza, double sr)
{
    const FormantSet nom = vowelFormants (v, 0.0, nettezza, sr);
    FormantSet cur = nom;
    Correction c;
    for (size_t i = 0; i < (size_t) numFormants; ++i) c.hz[i] = 1.0;
    std::array<bool, numFormants> active {};
    active.fill (true);
    for (int it = 0; it < 80; ++it)
    {
        double worst = 0.0;
        const FormantSet snap = cur;
        for (size_t i = 0; i < (size_t) numFormants; ++i)
        {
            if (! active[i]) continue;
            const double F = nom.hz[i], half = 0.5 * nom.bw[i];
            // ricerca grossolana del massimo vicino alla formante, poi sezione aurea
            const int N = 40;
            int best = 0; double bm = -1.0;
            for (int k = 0; k <= N; ++k)
            {
                const double f = F - half + 2.0 * half * k / N;
                const double m = bankResponse (snap, f, sr);
                if (m > bm) { bm = m; best = k; }
            }
            if (best == 0 || best == N) { if (it == 0) active[i] = false; continue; }   // nessun picco: si lascia com'e'
            double lo = F - half + 2.0 * half * (best - 1) / N, hi = F - half + 2.0 * half * (best + 1) / N;
            for (int g = 0; g < 40; ++g)
            {
                const double a = lo + (hi - lo) * 0.381966, b = lo + (hi - lo) * 0.618034;
                if (bankResponse (snap, a, sr) > bankResponse (snap, b, sr)) hi = b; else lo = a;
            }
            const double pk = 0.5 * (lo + hi);
            worst = std::max (worst, std::abs (pk - F));
            // mezzo passo (in scala logaritmica) per non oscillare
            c.hz[i] = clampD (c.hz[i] * std::sqrt (F / pk), 0.92, 1.08);
            cur.hz[i] = nom.hz[i] * c.hz[i];
        }
        if (worst < 0.01 && it > 0) break;
    }
    return c;
}

FormantSet applyCorrection (FormantSet s, const Correction& c, double sr)
{
    const double top = 0.45 * (sr > 0.0 ? sr : 48000.0);
    for (size_t i = 0; i < (size_t) numFormants; ++i)
    {
        s.hz[i] = clampD (s.hz[i] * c.hz[i], 20.0, top);
        s.bw[i] = std::min (s.bw[i], 2.0 * s.hz[i]);
    }
    return s;
}

FormantSet filterFormants (int v, double voce, double nettezza, double sr)
{
    return applyCorrection (vowelFormants (v, voce, nettezza, sr), formantCorrection (v, nettezza, sr), sr);
}

FormantSet interpolate (const FormantSet& a, const FormantSet& b, double t)
{
    t = clampD (t, 0.0, 1.0);
    FormantSet s;
    for (size_t i = 0; i < (size_t) numFormants; ++i)
    {
        s.hz[i] = std::exp (std::log (a.hz[i]) + t * (std::log (b.hz[i]) - std::log (a.hz[i])));
        s.bw[i] = std::exp (std::log (a.bw[i]) + t * (std::log (b.bw[i]) - std::log (a.bw[i])));
        const double da = std::log (std::max (1e-9, a.gain[i])), db = std::log (std::max (1e-9, b.gain[i]));
        s.gain[i] = std::exp (da + t * (db - da));
    }
    return s;
}

// Rumore rosa: densita' c/f. Un passa banda a picco 1, frequenza f e larghezza B lascia
// passare circa (pi/2) * B * c/f (banda equivalente di rumore). Fra 20 Hz e 20 kHz il
// rumore porta c * ln(1000). Rapporto di potenza r = somma(g^2 (pi/2) B/f) / ln(1000).
// La formula ignora che fra due formanti vicine i filtri si sottraggono un poco: su rumore
// rosa misurato il risultato resta in media 1,4 dB sotto l'originale, e si aggiunge.
double compensationGain (const FormantSet& s)
{
    double r = 0.0;
    for (size_t i = 0; i < (size_t) numFormants; ++i)
        r += s.gain[i] * s.gain[i] * (pi / 2.0) * s.bw[i] / s.hz[i];
    r /= std::log (1000.0);
    const double g = std::exp (compTrimDb * ln10over20) / std::sqrt (std::max (r, 1e-12));
    return std::min (g, std::exp (maxCompDb * ln10over20));
}

double bankResponse (const FormantSet& s, double f, double sr)
{
    double re = 0.0, im = 0.0;
    const double tf = std::tan (pi * clampD (f, 1.0, 0.4999 * sr) / sr);
    for (size_t i = 0; i < (size_t) numFormants; ++i)
    {
        const double w = tf / std::tan (pi * s.hz[i] / sr);
        const double k = s.bw[i] / s.hz[i];
        // H = k j w / (1 - w^2 + j k w)
        const double dr = 1.0 - w * w, di = k * w;
        const double den = dr * dr + di * di;
        const double nr = 0.0, ni = k * w;
        re += s.gain[i] * (nr * dr + ni * di) / den;
        im += s.gain[i] * (ni * dr - nr * di) / den;
    }
    return std::sqrt (re * re + im * im);
}

// --------------------------------------------------------------- righe di testo

bool parseTimes (const std::string& text, TimeLine& out)
{
    TimeLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readTime (token);
        if (r.status == 0) { l.steps[(size_t) l.size].len16 = r.v16; l.steps[(size_t) l.size].rest = r.rest; ++l.size; }
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeTimes (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readTime (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = (r.rest ? std::string ("no filter ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
            if (r.clipped) info.what += " (limited)";
        }
        out.push_back (info);
    });
    return out;
}

double timesSum16 (const TimeLine& t)
{
    double s = 0.0;
    for (int i = 0; i < t.size; ++i) s += t.steps[(size_t) i].len16;
    return s;
}

int nonRestCount (const TimeLine& t)
{
    int n = 0;
    for (int i = 0; i < t.size; ++i) if (! t.steps[(size_t) i].rest) ++n;
    return n;
}

bool parseVowels (const std::string& text, VowelLine& out)
{
    VowelLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readVowels (token);
        if (r.status != 0) return;
        for (const auto& s : r.steps)
            if (l.size < maxSteps) l.steps[(size_t) l.size++] = s;
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeVowels (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readVowels (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 vowels, ignored";
        else
        {
            std::string w;
            int kept = 0;
            for (const auto& s : r.steps)
            {
                if (count >= maxSteps) break;
                ++count; ++kept;
                if (! w.empty()) w += ", ";
                w += s.glide ? std::string ("glides to ") + vowelName (s.vowel) : std::string (1, vowelName (s.vowel));
            }
            info.ok = true;
            info.what = w;
            if (kept < (int) r.steps.size()) info.what += " (beyond 64 vowels, the rest is ignored)";
        }
        out.push_back (info);
    });
    return out;
}

std::string formatSixteenths (double v)
{
    struct Glyph { int n, d; const char* s; };
    static const Glyph glyphs[] = {
        { 1, 2, "½" }, { 1, 3, "⅓" }, { 2, 3, "⅔" }, { 1, 4, "¼" }, { 3, 4, "¾" },
        { 1, 5, "⅕" }, { 2, 5, "⅖" }, { 3, 5, "⅗" }, { 4, 5, "⅘" }, { 1, 6, "⅙" }, { 5, 6, "⅚" },
        { 1, 8, "⅛" }, { 3, 8, "⅜" }, { 5, 8, "⅝" }, { 7, 8, "⅞" } };
    if (v < 0) v = 0;
    for (long long d = 1; d <= 96; ++d)
    {
        const double x = v * (double) d;
        const long long n = std::llround (x);
        if (std::abs (x - (double) n) < 1e-6)
        {
            const long long whole = n / d, rest = n % d;
            const long long g = gcdll (rest, d);
            const long long rn = g == 0 ? 0 : rest / g, rd = g == 0 ? 1 : d / g;
            std::string w = whole > 0 || rest == 0 ? std::to_string (whole) : std::string();
            if (rest == 0) return w;
            for (const auto& gl : glyphs)
                if (gl.n == rn && gl.d == rd) return w + gl.s;
            char buf[64];
            std::snprintf (buf, sizeof buf, "%lld/%lld", rn, rd);
            return w.empty() ? std::string (buf) : w + " " + buf;
        }
    }
    return fmtNum (v, 2);
}

// ------------------------------------------------------------------- Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    stepStarts.reserve (256);
    limT = std::exp (limThreshDb * ln10over20);
    limRel = 1.0 - std::exp (-1.0 / (limReleaseS * sr));
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
        for (auto& b : c.b) b.ic1 = b.ic2 = 0.0;
    shapeValid = false;
    paramsValid = false;
    restW = 1.0;
    runW = 1.0;
    limG = 1.0; limMinG = 1.0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    const auto s = vowelFormants (0, 0.0, 50.0, sr);
    cur = s;
    for (size_t i = 0; i < (size_t) numFormants; ++i)
    {
        curLogHz[i] = std::log (s.hz[i]);
        curLogBw[i] = std::log (s.bw[i]);
        curDb[i] = std::log (s.gain[i]);
    }
    compG = compensationGain (s);
    for (size_t i = 0; i < (size_t) numFormants; ++i)
    {
        viewHz[i].store (s.hz[i], std::memory_order_relaxed);
        viewBw[i].store (s.bw[i], std::memory_order_relaxed);
        viewGain[i].store (s.gain[i], std::memory_order_relaxed);
    }
}

void Engine::setTimes (const TimeLine& t)
{
    times = t;
    nonRestPerCycle = 0;
    for (int i = 0; i < t.size; ++i)
    {
        nonRestBefore[(size_t) i] = nonRestPerCycle;
        if (! t.steps[(size_t) i].rest) ++nonRestPerCycle;
    }
    nonRestBefore[(size_t) t.size] = nonRestPerCycle;
    stepValid = false;
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    stepStarts.clear();
    numChannels = std::max (1, std::min (numChannels, channels));

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);

    // ---- orologio del pattern (come negli altri plugin)
    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25
                       : p.startQuant == StartQuant::bar ? std::max (0.25, t.barQ) : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    const bool transportStarted = t.playing && ! wasPlaying;
    wasPlaying = t.playing;
    bool jumped = false;
    if (t.playing && t.hasPpq)
    {
        if (! clockValid || std::abs (t.ppq - clockQ) > std::max (0.01, 4.0 * dq))
        {
            stepValid = false;
            jumped = clockValid;
        }
        clockQ = t.ppq;
        clockValid = true;
    }
    else if (! clockValid)
    {
        clockQ = 0.0;
        clockValid = true;
        stepValid = false;
    }
    if (transportStarted) stepValid = false;

    if (! p.run) { running = false; pendingStart = false; }
    else
    {
        if (! running && ! pendingStart) { pendingStart = true; startAtQ = quantized (clockQ); }
        else if (p.refStart && (transportStarted || jumped || ! originByStart))
        {
            running = false;
            pendingStart = true;
            startAtQ = quantized (clockQ);
        }
    }
    if (p.refStart != originByStart) stepValid = false;
    originByStart = p.refStart;

    // ---- forme delle cinque vocali con voce e nettezza di questo blocco (in logaritmi)
    const double nett = clampD (p.nettezza, 0.0, 100.0);
    if (std::abs (nett - corrN) > 0.1 || corrSr != sr)
    {
        for (int v = 0; v < numVowels; ++v) corr[(size_t) v] = formantCorrection (v, nett, sr);
        corrN = nett;
        corrSr = sr;
    }
    std::array<std::array<double, numFormants>, numVowels> vLogHz {}, vLogBw {}, vLogG {};
    for (int v = 0; v < numVowels; ++v)
    {
        const auto s = applyCorrection (vowelFormants (v, p.voce, nett, sr), corr[(size_t) v], sr);
        for (size_t i = 0; i < (size_t) numFormants; ++i)
        {
            vLogHz[(size_t) v][i] = std::log (s.hz[i]);
            vLogBw[(size_t) v][i] = std::log (s.bw[i]);
            vLogG[(size_t) v][i] = std::log (s.gain[i]);
        }
    }

    auto vowelAt = [&] (int64_t k)
    {
        if (vowels.size <= 0) return 0;
        int64_t i = k % vowels.size;
        if (i < 0) i += vowels.size;
        return vowels.steps[(size_t) i].vowel;
    };
    auto glideAt = [&] (int64_t k)
    {
        if (vowels.size <= 0) return false;
        int64_t i = k % vowels.size;
        if (i < 0) i += vowels.size;
        return vowels.steps[(size_t) i].glide;
    };

    // tratto di s consecutive che contiene il passo corrente
    auto restSpan = [&]()
    {
        if (nonRestPerCycle == 0)
        {
            restFrom = -std::numeric_limits<double>::infinity();
            restTo = std::numeric_limits<double>::infinity();
            return;
        }
        restFrom = stepStartQ;
        int j = curTime;
        for (int g = 0; g < times.size; ++g)
        {
            const int pj = (j - 1 + times.size) % times.size;
            if (! times.steps[(size_t) pj].rest) break;
            j = pj;
            restFrom -= times.steps[(size_t) j].len16 / 4.0;
        }
        restTo = stepStartQ + stepLenQ;
        j = curTime;
        for (int g = 0; g < times.size; ++g)
        {
            const int nj = (j + 1) % times.size;
            if (! times.steps[(size_t) nj].rest) break;
            j = nj;
            restTo += times.steps[(size_t) j].len16 / 4.0;
        }
    };

    auto enterStep = [&]()
    {
        stepRest = times.steps[(size_t) curTime].rest;
        toVowel = vowelAt (curNonRest);
        fromVowel = vowelAt (curNonRest - 1);
        stepGlide = ! stepRest && glideAt (curNonRest);
        if (stepRest) restSpan();
    };

    const double cycleQ = times.size > 0 ? timesSum16 (times) / 4.0 : 1.0;
    auto locate = [&] (double q)
    {
        const double rel = p.refStart ? q - originQ : q;
        const double cyc = std::floor (rel / cycleQ + 1e-12);
        const double off = rel - cyc * cycleQ;
        double acc = 0.0;
        int i = 0;
        for (; i < times.size - 1; ++i)
        {
            const double l = times.steps[(size_t) i].len16 / 4.0;
            if (off + 1e-9 < acc + l) break;
            acc += l;
        }
        curTime = i;
        curGlobal = (int64_t) cyc * times.size + i;
        curNonRest = (int64_t) cyc * nonRestPerCycle + nonRestBefore[(size_t) i];
        stepStartQ = (p.refStart ? originQ : 0.0) + cyc * cycleQ + acc;
        stepLenQ = times.steps[(size_t) i].len16 / 4.0;
        enterStep();
    };

    // ---- coefficienti
    const double glideSmooth = 1.0 - std::exp (-1.0 / (0.001 * sr));   // dentro la scivolata
    const double jumpSmooth  = 1.0 - std::exp (-1.0 / (0.004 * sr));   // salti fra vocali
    const double paramSmooth = 1.0 - std::exp (-1.0 / (0.010 * sr));   // mix e volume
    const double restFadeQ = restFadeMs / 1000.0 * bpm / 60.0;
    const double runStep = 1.0 / std::max (1.0, runFadeMs / 1000.0 * sr);
    const double glideFrac = clampD (p.glide, 0.01, 1.0);
    const double trim = std::exp (compTrimDb * ln10over20);
    const double mixT = clampD (p.mix, 0.0, 1.0), outT = clampD (p.outGain, 0.0, 16.0);
    if (! paramsValid) { mixS = mixT; outS = outT; paramsValid = true; }

    for (int n = 0; n < numSamples; ++n)
    {
        // ---- pattern
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            stepValid = false;
        }
        const bool patternOn = running && times.size > 0 && vowels.size > 0;
        if (patternOn)
        {
            if (! stepValid)
            {
                locate (q);
                stepValid = true;
                if (q - stepStartQ < dq * 0.5 && stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
            }
            else
            {
                int guard = 0;
                while (q + 1e-9 >= stepStartQ + stepLenQ && guard++ < 64)
                {
                    if (! times.steps[(size_t) curTime].rest) ++curNonRest;
                    stepStartQ += stepLenQ;
                    ++curGlobal;
                    curTime = (curTime + 1) % times.size;
                    stepLenQ = times.steps[(size_t) curTime].len16 / 4.0;
                    enterStep();
                    if (stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
                }
            }
        }
        else stepValid = false;

        // ---- Avvio: rampa lineare verso il filtro o verso il suono pulito
        runW = clampD (runW + (patternOn ? runStep : -runStep), 0.0, 1.0);
        if (runW <= 0.0) { shapeValid = false; restW = 1.0; }   // alla ripartenza la forma salta subito al passo

        // ---- forma di arrivo per questo campione
        int va = toVowel, vb = toVowel;
        double frac = 1.0;
        bool smoothGlide = false;
        if (patternOn)
        {
            if (stepRest)
            {
                // s: il filtro sfuma via, poi si prepara sulla vocale con cui riparte
                const double sw = std::min (restFadeQ, 0.5 * (restTo - restFrom));
                const double up = clampD ((q - restFrom) / restFadeQ, 0.0, 1.0);
                const double down = clampD ((restTo - q) / restFadeQ, 0.0, 1.0);
                restW = 1.0 - std::min (up, down);
                const bool late = q >= restFrom + sw;
                const int nextStart = glideAt (curNonRest) ? fromVowel : toVowel;
                va = vb = late ? nextStart : fromVowel;
            }
            else
            {
                restW = 1.0;
                if (stepGlide)
                {
                    frac = clampD ((q - stepStartQ) / (glideFrac * stepLenQ), 0.0, 1.0);
                    va = fromVowel;
                    smoothGlide = true;
                }
            }
        }
        glideFracNow = frac;

        const double a = smoothGlide ? glideSmooth : jumpSmooth;
        double comp = 0.0;
        for (size_t i = 0; i < (size_t) numFormants; ++i)
        {
            const size_t A = (size_t) va, B = (size_t) vb;
            const double th = vLogHz[A][i] + frac * (vLogHz[B][i] - vLogHz[A][i]);
            const double tb = vLogBw[A][i] + frac * (vLogBw[B][i] - vLogBw[A][i]);
            const double tg = vLogG[A][i] + frac * (vLogG[B][i] - vLogG[A][i]);
            if (! shapeValid) { curLogHz[i] = th; curLogBw[i] = tb; curDb[i] = tg; }
            else
            {
                curLogHz[i] += (th - curLogHz[i]) * a;
                curLogBw[i] += (tb - curLogBw[i]) * a;
                curDb[i] += (tg - curDb[i]) * a;
            }
            cur.hz[i] = std::exp (curLogHz[i]);
            cur.bw[i] = std::exp (curLogBw[i]);
            cur.gain[i] = std::exp (curDb[i]);
            comp += cur.gain[i] * cur.gain[i] * cur.bw[i] / cur.hz[i];
        }
        shapeValid = true;
        // compensazione (vedi compensationGain), calcolata sulla forma corrente
        if (p.compensate)
        {
            const double r = comp * (pi / 2.0) / std::log (1000.0);
            compG = std::min (trim / std::sqrt (std::max (r, 1e-12)), std::exp (maxCompDb * ln10over20));
        }
        else compG = 1.0;

        mixS += (mixT - mixS) * paramSmooth;
        outS += (outT - outS) * paramSmooth;
        const double w = mixS * restW * runW;

        // ---- coefficienti dei cinque passa banda
        double a1[numFormants], a2[numFormants], a3[numFormants], kk[numFormants];
        for (size_t i = 0; i < (size_t) numFormants; ++i)
        {
            const double g = std::tan (pi * cur.hz[i] / sr);
            const double k = cur.bw[i] / cur.hz[i];
            a1[i] = 1.0 / (1.0 + g * (g + k));
            a2[i] = g * a1[i];
            a3[i] = g * a2[i];
            kk[i] = k * cur.gain[i] * compG;
        }

        double y[maxChannels] = {};
        double peak = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            auto& C = ch[(size_t) c];
            const double x = io[c][n];
            double wet = 0.0;
            for (size_t i = 0; i < (size_t) numFormants; ++i)
            {
                auto& b = C.b[i];
                const double v3 = x - b.ic2;
                const double v1 = a1[i] * b.ic1 + a2[i] * v3;
                const double v2 = b.ic2 + a2[i] * b.ic1 + a3[i] * v3;
                b.ic1 = 2.0 * v1 - b.ic1;
                b.ic2 = 2.0 * v2 - b.ic2;
                if (! std::isfinite (b.ic1) || ! std::isfinite (b.ic2)) { b.ic1 = b.ic2 = 0.0; }
                wet += kk[i] * v1;
            }
            double v = outS * (x + w * (wet - x));
            if (! std::isfinite (v)) v = 0.0;
            y[c] = v;
            peak = std::max (peak, std::abs (v));
        }

        // Limitatore di sicurezza: attacco istantaneo, rilascio di 100 ms, canali collegati.
        // Sotto la soglia (-1 dBFS) il guadagno resta 1 e il suono non cambia.
        const double target = peak > limT ? limT / peak : 1.0;
        if (target < limG) limG = target;
        else limG += (target - limG) * limRel;
        limMinG = std::min (limMinG, limG);
        for (int c = 0; c < numChannels; ++c)
        {
            double v = y[c] * limG;
            // ultima protezione: non si supera mai 0 dBFS
            v = std::max (-1.0, std::min (1.0, v));
            io[c][n] = (float) v;
        }
    }

    clockQ += numSamples * dq;

    const bool on = running && times.size > 0 && vowels.size > 0;
    viewStepIdx.store (on ? curTime : -1, std::memory_order_relaxed);
    if (on && vowels.size > 0)
    {
        int64_t i = (stepRest ? curNonRest - 1 : curNonRest) % vowels.size; if (i < 0) i += vowels.size;
        viewVowelIdx.store (stepRest ? -1 : (int) i, std::memory_order_relaxed);
        int64_t b = (curNonRest - nonRestBefore[(size_t) curTime]) % vowels.size; if (b < 0) b += vowels.size;
        viewBase.store ((int) b, std::memory_order_relaxed);
    }
    else viewVowelIdx.store (-1, std::memory_order_relaxed);
    viewFrom.store (stepGlide ? fromVowel : toVowel, std::memory_order_relaxed);
    viewTo.store (toVowel, std::memory_order_relaxed);
    viewFrac.store (stepGlide ? glideFracNow : 1.0, std::memory_order_relaxed);
    viewW.store (restW * runW, std::memory_order_relaxed);
    for (size_t i = 0; i < (size_t) numFormants; ++i)
    {
        viewHz[i].store (cur.hz[i], std::memory_order_relaxed);
        viewBw[i].store (cur.bw[i], std::memory_order_relaxed);
        viewGain[i].store (cur.gain[i], std::memory_order_relaxed);
    }
    viewCompVal.store (compG, std::memory_order_relaxed);
}

} // namespace vocali
