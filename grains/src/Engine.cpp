#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>

// M_PI non c'e' in <cmath> con il compilatore di Windows (MSVC): stesso valore.
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace grani
{

namespace
{
    constexpr uint64_t seedValue = 0x9E3779B97F4A7C15ull;

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }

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

    long long lcmll (long long a, long long b)
    {
        if (a == 0 || b == 0) return 0;
        return a / gcdll (a, b) * b;
    }

    // Divide il testo in parole: spazi, virgole, punti e virgola. Con plusIsSeparator
    // anche '+' separa (righe dei tempi); nelle altezze '+' e' un segno.
    template <typename F>
    void forEachToken (const std::string& text, bool plusIsSeparator, F&& f)
    {
        std::string token;
        for (char c : text)
        {
            if (std::isspace ((unsigned char) c) || c == ',' || c == ';' || (plusIsSeparator && c == '+'))
            {
                if (! token.empty()) f (token);
                token.clear();
            }
            else
                token.push_back ((char) std::tolower ((unsigned char) c));
        }
        if (! token.empty()) f (token);
    }

    int64_t floorDiv (int64_t a, int64_t b)
    {
        int64_t q = a / b;
        if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
        return q;
    }

    int64_t posMod (int64_t a, int64_t b)
    {
        const int64_t m = a % b;
        return m < 0 ? m + b : m;
    }
}

// ------------------------------------------------------------------ testo

bool parseTimes (const std::string& text, TimeLine& out)
{
    TimeLine t;
    double sum = 0.0;
    bool full = false;
    forEachToken (text, true, [&] (const std::string& token)
    {
        if (full || t.size >= maxSteps) return;
        std::string s = token;
        bool triplet = false, reverse = false, rest = false;
        while (! s.empty() && (s.back() == 't' || s.back() == 'r' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : (s.back() == 'r' ? reverse : rest);
            if (flag) return;          // suffisso ripetuto: parola non valida
            flag = true;
            s.pop_back();
        }
        if (rest) reverse = false;     // una pausa non si rovescia
        double v = 0.0;
        if (! parseNumber (s, v) || ! std::isfinite (v) || v <= 0.0) return;
        if (triplet) v *= 2.0 / 3.0;
        v = clampD (v, minValue16, maxValue16);
        if (sum + v > maxSum16 + 1e-9) { full = true; return; }
        t.steps[(size_t) t.size] = { v, reverse, rest };
        ++t.size;
        sum += v;
    });
    if (t.size == 0) return false;
    out = t;
    return true;
}

bool parsePitches (const std::string& text, ValueLine& out)
{
    ValueLine l;
    forEachToken (text, false, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        double v = 0.0;
        if (! parseNumber (token, v) || ! std::isfinite (v)) return;
        l.values[(size_t) l.size++] = clampD (v, -maxPitchSt, maxPitchSt);
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

bool parsePositions (const std::string& text, ValueLine& out)
{
    ValueLine l;
    forEachToken (text, true, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        std::string s = token;
        bool triplet = false;
        if (! s.empty() && s.back() == 't') { triplet = true; s.pop_back(); }
        double v = 0.0;
        if (! parseNumber (s, v) || ! std::isfinite (v) || v < 0.0) return;
        if (triplet) v *= 2.0 / 3.0;
        l.values[(size_t) l.size++] = clampD (v, 0.0, maxPos16);
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

// ------------------------------------------------------------------ traduzione dal vivo

namespace
{
    std::string fmtDecimal (double v, int decimals)
    {
        char b[64];
        std::snprintf (b, sizeof b, "%.*f", decimals, v);
        std::string r = b;
        if (r.find ('.') != std::string::npos)
        {
            while (! r.empty() && r.back() == '0') r.pop_back();
            if (! r.empty() && r.back() == '.') r.pop_back();
        }
        for (char& c : r) if (c == ',') c = '.';
        return r;
    }

    // Sempre numero intero o misto seguito da "/16": "3/16", "1⅓/16".
    std::string fmt16 (double v) { return formatSixteenths (v) + "/16"; }

    // Prima lettera che non fa parte di un numero o di una frazione.
    char strangeLetter (const std::string& s)
    {
        for (char c : s)
            if (! (std::isdigit ((unsigned char) c) || c == '.' || c == '/' || c == '+' || c == '-'))
                return c;
        return 0;
    }

    std::string quoted (const std::string& t) { return "'" + t + "'"; }

    // Errore comune a tutte le righe: numero o frazione non leggibile.
    std::string numberError (const std::string& token, const std::string& s, const std::string& lettersHint,
                             const std::string& example = "")
    {
        if (s.empty()) return quoted (token) + ": number missing" + (example.empty() ? "" : ", for example " + example);
        if (const char c = strangeLetter (s))
        {
            if (c == '~') return quoted (token) + ": ~ (glide) is not used in Grains";
            return quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, " + lettersHint;
        }
        if (s.find ('/') != std::string::npos) return quoted (token) + ": fraction not valid";
        return quoted (token) + ": not a number";
    }
}

std::vector<TokenInfo> describeTimes (const std::string& text)
{
    std::vector<TokenInfo> out;
    double sum = 0.0;
    int count = 0;
    bool full = false;
    forEachToken (text, true, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        std::string s = token;
        bool triplet = false, reverse = false, rest = false;
        bool repeated = false;
        char repeatedChar = 0;
        while (! s.empty() && (s.back() == 't' || s.back() == 'r' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : (s.back() == 'r' ? reverse : rest);
            if (flag) { repeated = true; repeatedChar = s.back(); break; }
            flag = true;
            s.pop_back();
        }
        double v = 0.0;
        if (repeated)
            info.what = quoted (token) + ": suffix " + std::string (1, repeatedChar) + " repeated";
        else if (! parseNumber (s, v) || ! std::isfinite (v))
            info.what = numberError (token, s, "use t, r or s at the end of the number",
                                     "2" + std::string (rest ? "s" : reverse ? "r" : "t"));
        else if (v <= 0.0)
            info.what = quoted (token) + ": must be greater than zero";
        else
        {
            if (triplet) v *= 2.0 / 3.0;
            const double c = clampD (v, minValue16, maxValue16);
            if (full || count >= maxSteps)
                info.what = quoted (token) + ": beyond 32 values, ignored";
            else if (sum + c > maxSum16 + 1e-9)
            {
                full = true;
                info.what = quoted (token) + ": beyond a sum of 64/16, ignored";
            }
            else
            {
                info.ok = true;
                ++count;
                sum += c;
                std::string what = rest ? "rest " + fmt16 (c) : fmt16 (c);
                if (triplet)           what += " as triplet";
                if (reverse && ! rest) what += " reversed";
                if (reverse && rest)   what += " (with s the r does not apply)";
                if (c > v + 1e-12)     what += " (limited to " + fmt16 (minValue16) + ")";
                if (c < v - 1e-12)     what += " (limited to " + fmt16 (maxValue16) + ")";
                info.what = what;
            }
        }
        out.push_back (info);
    });
    return out;
}

std::vector<TokenInfo> describePitches (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, false, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        double v = 0.0;
        if (! parseNumber (token, v) || ! std::isfinite (v))
            info.what = numberError (token, token, "only semitones apply here (e.g. 7, -5, 3.5)");
        else if (count >= maxSteps)
            info.what = quoted (token) + ": beyond 32 values, ignored";
        else
        {
            const double c = clampD (v, -maxPitchSt, maxPitchSt);
            ++count;
            info.ok = true;
            info.what = (c > 0 ? "+" : "") + fmtDecimal (c, 2) + " st";
            if (std::abs (c - v) > 1e-12) info.what += " (limited to " + std::string (c > 0 ? "+" : "-") + fmtDecimal (maxPitchSt, 0) + " st)";
        }
        out.push_back (info);
    });
    return out;
}

std::vector<TokenInfo> describePositions (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, true, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        std::string s = token;
        bool triplet = false;
        if (! s.empty() && s.back() == 't') { triplet = true; s.pop_back(); }
        double v = 0.0;
        if (! s.empty() && (s.back() == 'r' || s.back() == 's'))
            info.what = quoted (token) + ": r and s apply only in the times";
        else if (! parseNumber (s, v) || ! std::isfinite (v))
            info.what = numberError (token, s, "only t at the end of the number applies here", "2t");
        else if (v < 0.0)
            info.what = quoted (token) + ": cannot be negative";
        else if (count >= maxSteps)
            info.what = quoted (token) + ": beyond 32 values, ignored";
        else
        {
            if (triplet) v *= 2.0 / 3.0;
            const double c = clampD (v, 0.0, maxPos16);
            ++count;
            info.ok = true;
            info.what = c <= 0.0 ? std::string ("now") : fmt16 (c) + " back";
            if (triplet && c > 0.0) info.what += " as triplet";
            if (c < v - 1e-12) info.what += " (limited to " + fmt16 (maxPos16) + ")";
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

int grainsPerTimeCycle (const TimeLine& t)
{
    int n = 0;
    for (int i = 0; i < t.size; ++i) if (! t.steps[(size_t) i].rest) ++n;
    return n;
}

long long fullCycleGrains (const Lines& l)
{
    const long long g = grainsPerTimeCycle (l.times);
    if (g == 0) return 0;
    long long c = g;
    c = lcmll (c, std::max (1, l.pitches.size));
    c = lcmll (c, std::max (1, l.positions.size));
    return c;
}

std::string formatSixteenths (double v)
{
    // Numero intero o misto, con le frazioni scritte come simboli: 8, 6½, 5⅓, ⅔.
    // Solo se non c'e' un simbolo: "6 1/12". Come in Raffica 0.4.
    struct Glyph { long long n, d; const char* s; };
    static const Glyph glyphs[] = {
        { 1, 2, "½" }, { 1, 3, "⅓" }, { 2, 3, "⅔" }, { 1, 4, "¼" }, { 3, 4, "¾" },
        { 1, 5, "⅕" }, { 2, 5, "⅖" }, { 3, 5, "⅗" }, { 4, 5, "⅘" }, { 1, 6, "⅙" }, { 5, 6, "⅚" },
        { 1, 8, "⅛" }, { 3, 8, "⅜" }, { 5, 8, "⅝" }, { 7, 8, "⅞" } };
    if (! std::isfinite (v) || v < 0.0)
        v = 0.0;

    for (long long d = 1; d <= 96; ++d)
    {
        const double x = v * (double) d;
        const long long n = std::llround (x);
        if (std::abs (x - (double) n) < 1e-6)
        {
            const long long whole = n / d, rest = n % d;
            if (rest == 0)
                return std::to_string (whole);
            const long long g = std::gcd (rest, d);
            const long long rn = rest / g, rd = d / g;
            const std::string w = whole > 0 ? std::to_string (whole) : std::string();
            for (const auto& gl : glyphs)
                if (gl.n == rn && gl.d == rd)
                    return w + gl.s;
            const std::string f = std::to_string (rn) + "/" + std::to_string (rd);
            return w.empty() ? f : w + " " + f;
        }
    }

    char b[64];
    std::snprintf (b, sizeof b, "%.2f", v);
    for (char* c = b; *c; ++c) if (*c == ',') *c = '.';
    return b;
}

// ------------------------------------------------------------------ anti-aliasing

namespace
{
    // Funzione di Bessel modificata I0 (serie), per la finestra di Kaiser.
    double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        const double q = x * x / 4.0;
        for (int k = 1; k < 64; ++k)
        {
            term *= q / ((double) k * (double) k);
            sum += term;
            if (term < 1e-12 * sum) break;
        }
        return sum;
    }

    double kaiser (double t, double beta)   // t in [-1, 1]
    {
        const double a = 1.0 - t * t;
        return a <= 0.0 ? 0.0 : besselI0 (beta * std::sqrt (a)) / besselI0 (beta);
    }

    constexpr int    sincRes  = 512;   // punti della tabella per campione d'uscita
    constexpr double sincBeta = 6.0;   // Kaiser: circa -63 dB fuori banda
    constexpr double hbBeta   = 8.0;   // mezza banda: circa -80 dB fuori banda
    constexpr int    hbHalf   = (hbTaps - 1) / 2;

    // Ritardo (in campioni del buffer originale) della copia dimezzata 'level'.
    double levelDelay (int level) { return (double) hbHalf * (double) ((1 << level) - 1); }

    // Copia e velocita' sulla copia per una velocita' assoluta r > 1: r' = r / 2^k in (1, 2].
    int levelFor (double r)
    {
        int k = 0;
        while (k < aaLevels && r / (double) (1 << k) > 2.0 + 1e-12) ++k;
        return k;
    }
}

double Engine::aaMargin (double absRate)
{
    if (absRate <= 1.0) return 0.0;
    const int k = levelFor (absRate);
    return levelDelay (k) + (double) (1 << k) * (2.0 * aaHalfWidth + 4.0);
}

void Engine::writeLevels (int64_t n)
{
    // Il campione n della copia k-1 e' appena stato scritto: se n e' pari nasce il
    // campione n/2 della copia k (filtro a mezza banda, poi un campione su due).
    for (int k = 1; k <= aaLevels; ++k)
    {
        if ((n & 1) != 0) return;
        const int64_t m = n / 2;
        const int srcCap = k == 1 ? cap : levCap[(size_t) k - 1];
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto& src = k == 1 ? buf[(size_t) ch] : lev[(size_t) k - 1][(size_t) ch];
            auto at = [&] (int64_t i) { return (double) src[(size_t) posMod (i, srcCap)]; };
            double acc = hb[(size_t) hbHalf] * at (n - hbHalf);
            for (int j = 1; j <= hbHalf; j += 2)   // coefficienti dispari: gli unici non nulli
                acc += hb[(size_t) (hbHalf - j)] * (at (n - hbHalf + j) + at (n - hbHalf - j));
            lev[(size_t) k][(size_t) ch][(size_t) posMod (m, levCap[(size_t) k])] = (float) acc;
        }
        n = m;
    }
}

void Engine::readFiltered (int level, double absPos, double lrate, int numChannels, double* out) const
{
    // Posizione sulla copia: il campione m della copia k corrisponde al campione
    // 2^k m - ritardo del buffer originale.
    const double scale = 1.0 / (double) (1 << level);
    const double u = (absPos + levelDelay (level)) * scale;
    const double T = aaHalfWidth * lrate;          // semilarghezza in campioni della copia
    const int64_t i0 = (int64_t) std::ceil (u - T), i1 = (int64_t) std::floor (u + T);
    const int n = (int) (i1 - i0 + 1);

    // Pesi: sinc con finestra in |u - i| / lrate campioni d'uscita, dalla tabella.
    // x scende di 'step' a ogni campione: a sinistra di u positivo, a destra negativo.
    float w[4 * aaHalfWidth + 4];
    const float step = (float) (sincRes / lrate);
    const float* tab = sincTab.data();
    const float lim = (float) (aaHalfWidth * sincRes);   // la tabella finisce con due zeri
    float x = (float) ((u - (double) i0) * sincRes / lrate);
    float wsum = 0.0f;
    for (int j = 0; j < n; ++j, x -= step)
    {
        const float ax = std::min (std::fabs (x), lim);
        const int ix = (int) ax;
        const float f = ax - (float) ix;
        const float v = tab[ix] + f * (tab[ix + 1] - tab[ix]);
        w[j] = v;
        wsum += v;
    }
    const float norm = std::abs (wsum) > 1e-20f ? 1.0f / wsum : 0.0f;

    const int c = level == 0 ? cap : levCap[(size_t) level];
    const int start = (int) posMod (i0, c);
    const int first = std::min (n, c - start);     // campioni prima del giro del buffer
    for (int ch = 0; ch < numChannels; ++ch)
    {
        const float* b = level == 0 ? buf[(size_t) ch].data() : lev[(size_t) level][(size_t) ch].data();
        float acc = 0.0f;
        const float* p0 = b + start;
        for (int j = 0; j < first; ++j) acc += w[j] * p0[j];
        for (int j = first; j < n; ++j) acc += w[j] * b[j - first];
        out[ch] = (double) (acc * norm);
    }
}

// ------------------------------------------------------------------ Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    channels = std::min (maxChannels, std::max (1, numChannels));
    size = (int) std::ceil (sr * bufferSeconds) + 64;
    cap = size + 64;                 // margine per i campioni piu' vecchi della sinc
    for (auto& b : buf)
        b.assign ((size_t) cap, 0.0f);
    for (int k = 1; k <= aaLevels; ++k)
    {
        levCap[(size_t) k] = (cap + (1 << k) - 1) / (1 << k) + 128;
        for (auto& b : lev[(size_t) k])
            b.assign ((size_t) levCap[(size_t) k], 0.0f);
    }

    // Filtro a mezza banda (Kaiser) e tabella della sinc, guadagno 1 in continua.
    hb.assign ((size_t) hbTaps, 0.0);
    double hs = 0.0;
    for (int j = 0; j < hbTaps; ++j)
    {
        const int d = j - hbHalf;
        double v = d == 0 ? 0.5 : ((d & 1) != 0 ? std::sin (M_PI * d / 2.0) / (M_PI * d) : 0.0);
        v *= kaiser ((double) d / (hbHalf + 1), hbBeta);
        hb[(size_t) j] = v;
        hs += v;
    }
    for (auto& v : hb) v /= hs;
    sincTab.assign ((size_t) aaHalfWidth * sincRes + 2, 0.0f);
    for (int i = 0; i < aaHalfWidth * sincRes; ++i)
    {
        const double t = (double) i / sincRes;                  // campioni d'uscita
        const double x = 2.0 * aaCutoff * t;
        const double sn = i == 0 ? 1.0 : std::sin (M_PI * x) / (M_PI * x);
        sincTab[(size_t) i] = (float) (sn * kaiser (t / aaHalfWidth, sincBeta));
    }
    binLen = std::max (1, size / viewBins);
    spawns.reserve (512);
    reset();
}

void Engine::reset()
{
    for (auto& b : buf)
        std::fill (b.begin(), b.end(), 0.0f);
    for (auto& l : lev)
        for (auto& b : l)
            std::fill (b.begin(), b.end(), 0.0f);
    writeCount = 0;
    for (auto& g : grains) g.active = false;
    clockQ = 0.0;
    clockValid = false;
    wasPlaying = false;
    stepsValid = false;
    cloudCountdown = 0.0;
    rng = seedValue;
    dropped = 0;
    running = true;
    pendingStart = false;
    originQ = 0.0;
    originByStart = false;
    spawns.clear();
    for (auto& v : peaks) v.store (0.0f, std::memory_order_relaxed);
    for (auto& v : grainView) v.store (-1.0f, std::memory_order_relaxed);
    peakHead.store (0, std::memory_order_relaxed);
    binMax = 0.0f;
    binCount = 0;
}

int Engine::activeGrains() const
{
    int n = 0;
    for (auto& g : grains) if (g.active) ++n;
    return n;
}

double Engine::nextRandom()
{
    // splitmix64: veloce e riproducibile.
    rng += 0x9E3779B97F4A7C15ull;
    uint64_t z = rng;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return (double) (z >> 11) * (1.0 / 9007199254740992.0);
}

float Engine::readAt (int ch, double absPos) const
{
    // Interpolazione di Hermite a 4 punti sul buffer circolare.
    const double fl = std::floor (absPos);
    const int64_t i = (int64_t) fl;
    const double f = absPos - fl;
    const auto& b = buf[(size_t) ch];
    auto at = [&] (int64_t k) { return b[(size_t) posMod (k, cap)]; };
    const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
    const double c1 = 0.5 * (y2 - y0);
    const double c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3;
    const double c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
    return (float) (((c3 * f + c2) * f + c1) * f + y1);
}

void Engine::spawn (const Params& p, int sampleInBlock, double delaySamples, double pitchSt,
                    bool reverse, int length, int fadeIn, int fadeOut, bool hann, double gain, int pre)
{
    Grain* g = nullptr;
    for (auto& c : grains)
        if (! c.active) { g = &c; break; }
    if (g == nullptr) { ++dropped; return; }

    const double rate = std::pow (2.0, clampD (pitchSt, -48.0, 48.0) / 12.0);
    // Materiale disponibile: tutto il buffer (prima dell'inizio della registrazione
    // ci sono zeri), meno un margine per l'interpolazione.
    const double avail = (double) size - 8.0;
    double d = std::max (0.0, delaySamples);
    double L = (double) length;
    // Lettura filtrata (trasposizione verso l'alto): la sinc e le copie dimezzate
    // guardano qualche campione piu' avanti, quindi serve un margine dalla testa.
    const bool filtered = antiAlias && rate > 1.0 + 1e-9;
    const double margin = filtered ? aaMargin (rate) : 0.0;

    if (! reverse)
    {
        // Un grano trasposto in su legge piu' in fretta di quanto si scrive: deve
        // partire abbastanza indietro da non raggiungere la testa di scrittura.
        const double adv = p.freeze ? 0.0 : 1.0;
        const double slope = rate - adv;              // quanto si avvicina alla testa per campione
        if (slope > 0.0 && slope * L + 4.0 + margin > avail)
            L = std::floor ((avail - 4.0 - margin) / slope);
        const double dMin = std::max (4.0, slope * L + 4.0) + margin;
        // Indietro non oltre il buffer: rate*L campioni letti in avanti da testa - d.
        const double dMax = std::max (dMin, avail - std::max (0.0, -slope) * L);
        d = std::min (std::max (d, dMin), dMax);
    }
    else
    {
        // Al contrario: legge il tratto [testa - d - rate*L, testa - d) partendo dalla fine.
        if (3.0 + margin + rate * L > avail)
            L = std::floor ((avail - 3.0 - margin) / rate);
        d = std::max (3.0 + margin, std::min (d, avail - rate * L));
    }

    if (L < 16.0) { ++dropped; return; }

    g->active  = true;
    g->rate    = reverse ? -rate : rate;
    g->reverse = reverse;
    g->length  = (int) L;
    g->age     = 0;
    g->pre     = std::max (0, pre);
    g->delay   = d;
    // Posizione della testa nel momento in cui il grano partira' davvero.
    g->start   = (double) (writeCount + (p.freeze ? 0 : g->pre)) - d;
    g->hann    = hann;
    g->fadeIn  = std::min (fadeIn, g->length / 2);
    g->fadeOut = std::min (fadeOut, g->length / 2);
    g->gain    = gain;
    g->level   = filtered ? levelFor (rate) : -1;
    g->lrate   = filtered ? rate / (double) (1 << g->level) : 1.0;

    if (spawns.size() < spawns.capacity())
        spawns.push_back ({ sampleInBlock + g->pre, d, g->rate, g->length });
}

void Engine::spawnPattern (const Params& p, int n, int64_t stepGlobal, double spq)
{
    const auto& tl = lines.times;
    const int N = tl.size;
    if (N <= 0) return;
    const int s = (int) posMod (stepGlobal, N);
    const int64_t cycle = floorDiv (stepGlobal, N);
    const auto& step = tl.steps[(size_t) s];
    if (step.rest) return;

    int before = 0;
    for (int i = 0; i < s; ++i) if (! tl.steps[(size_t) i].rest) ++before;
    const int64_t grainNo = cycle * grainsPerTimeCycle (tl) + before;

    const double pitchLine = lines.pitches.size > 0
        ? lines.pitches.values[(size_t) posMod (grainNo, lines.pitches.size)] : 0.0;
    const double posLine16 = lines.positions.size > 0
        ? lines.positions.values[(size_t) posMod (grainNo, lines.positions.size)] : 0.0;

    const double stepLen = step.len16 / 4.0 * spq;
    double pitch = p.pitchSt + pitchLine;
    double delay = p.positionMs * sr / 1000.0 + posLine16 / 4.0 * spq;
    int pre = 0;

    if (p.randomness > 0.0)
    {
        const double r = p.randomness;
        pre    = (int) std::floor (r * 0.5 * stepLen * nextRandom());
        pitch += r * 12.0 * randomSigned();
        delay += r * sr * nextRandom();
    }

    const bool reverse = step.reverse || p.direction == Direction::reverse;
    int length, fadeIn, fadeOut;
    bool hann;
    double gain;
    if (p.legato)
    {
        // Ogni grano dura fino al passo successivo, piu' una dissolvenza incrociata.
        const double f = p.shape == Shape::soft ? std::min (0.020 * sr, stepLen / 4.0)
                                                : std::min (0.002 * sr, stepLen / 8.0);
        fadeIn = fadeOut = std::max (1, (int) std::lround (f));
        length = (int) std::lround (stepLen) + fadeOut;
        hann = false;
        gain = 1.0;
    }
    else
    {
        length = std::max (16, (int) std::lround (p.sizeMs * sr / 1000.0));
        hann = p.shape == Shape::soft;
        fadeIn  = (int) std::lround (std::min (0.001 * sr, length / 8.0));
        fadeOut = (int) std::lround (std::min (0.005 * sr, length / 4.0));
        gain = 1.0 / std::sqrt (std::max (1.0, (double) length / std::max (1.0, stepLen)));
    }
    spawn (p, n, delay, pitch, reverse, length, fadeIn, fadeOut, hann, gain, pre);
}

void Engine::spawnCloud (const Params& p, int n)
{
    const double r = p.randomness;
    const int length = std::max (16, (int) std::lround (p.sizeMs * sr / 1000.0));
    double pitch = p.pitchSt;
    double delay = p.positionMs * sr / 1000.0;
    if (r > 0.0)
    {
        pitch += r * 12.0 * randomSigned();
        delay += r * sr * nextRandom();
    }
    const bool hann = p.shape == Shape::soft;
    const int fadeIn  = (int) std::lround (std::min (0.001 * sr, length / 8.0));
    const int fadeOut = (int) std::lround (std::min (0.005 * sr, length / 4.0));
    const double overlap = std::max (1.0, p.density * length / sr);
    spawn (p, n, delay, pitch, p.direction == Direction::reverse, length, fadeIn, fadeOut, hann,
           1.0 / std::sqrt (overlap), 0);
}

void Engine::process (float* const* io, int numChannels, int numSamples,
                      const Params& p, const Transport& t)
{
    spawns.clear();
    numChannels = std::min (numChannels, channels);

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double spq = sr * 60.0 / bpm;
    const double dq = 1.0 / spq;

    // Punto di partenza agganciato alla suddivisione scelta (contata dall'inizio del brano).
    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25
                       : p.startQuant == StartQuant::bar ? std::max (0.25, t.barQ) : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    auto restart = [&] (double fromQ)
    {
        running = false;
        pendingStart = true;
        startAtQ = quantized (fromQ);
    };

    // Avvio del trasporto: casualita' e nuvola ripartono dal seme.
    const bool transportStarted = t.playing && ! wasPlaying;
    if (transportStarted)
    {
        rng = seedValue;
        cloudCountdown = 0.0;
        stepsValid = false;
    }
    wasPlaying = t.playing;

    // Orologio: a trasporto in moto segue l'host; da fermo continua da solo.
    bool jumped = false;
    if (t.playing && t.hasPpq)
    {
        if (! clockValid || std::abs (t.ppq - clockQ) > std::max (0.01, 4.0 * dq))
        {
            stepsValid = false;
            jumped = clockValid;
        }
        clockQ = t.ppq;
        clockValid = true;
    }
    else if (! clockValid)
    {
        clockQ = 0.0;
        clockValid = true;
        stepsValid = false;
    }

    if (seenVersion != linesVersion)
    {
        seenVersion = linesVersion;
        stepsValid = false;
    }

    // Avvio: spento ferma i grani nuovi; l'accensione (e, con Riferimento = avvio,
    // anche la partenza del trasporto, un salto o il cambio di riferimento) fa
    // ripartire le righe da capo nel punto agganciato.
    if (! p.run)
    {
        running = false;
        pendingStart = false;
    }
    else
    {
        if (! running && ! pendingStart)
            restart (clockQ);
        else if (p.refStart && (transportStarted || jumped || ! originByStart))
            restart (clockQ);
    }
    if (p.refStart != originByStart)
        stepsValid = false;
    originByStart = p.refStart;

    // Bordi dei passi nel ciclo, in quarti.
    const auto& tl = lines.times;
    const int N = tl.size;
    std::array<double, maxSteps> bounds {};
    double cycleQ = 0.0;
    for (int i = 0; i < N; ++i) { bounds[(size_t) i] = cycleQ; cycleQ += tl.steps[(size_t) i].len16 / 4.0; }

    auto stepCount = [&] (double qAbs) -> int64_t
    {
        const double q = p.refStart ? qAbs - originQ : qAbs;
        const double c = std::floor (q / cycleQ + 1e-9);
        const double r = q - c * cycleQ;
        int k = 0;
        while (k < N && bounds[(size_t) k] <= r + 1e-9) ++k;
        return (int64_t) c * N + k;
    };

    const bool patternMode = p.mode == Mode::pattern && N > 0 && cycleQ > 0.0;
    if (! patternMode)
        stepsValid = false;
    else if (! stepsValid)
    {
        prevStep = stepCount (clockQ - dq);
        stepsValid = true;
    }

    for (int n = 0; n < numSamples; ++n)
    {
        float x[maxChannels] = {};
        for (int ch = 0; ch < numChannels; ++ch)
            x[ch] = io[ch][n];

        // 1. scrittura nel buffer (ferma con il congelamento)
        if (! p.freeze)
        {
            const size_t w = (size_t) posMod (writeCount, cap);
            float m = 0.0f;
            for (int ch = 0; ch < channels; ++ch)
            {
                const float v = x[std::min (ch, numChannels - 1)];
                buf[(size_t) ch][w] = v;
                m = std::max (m, std::abs (v));
            }
            writeLevels (writeCount);
            ++writeCount;
            binMax = std::max (binMax, m);
            if (++binCount >= binLen)
            {
                const int h = peakHead.load (std::memory_order_relaxed);
                peaks[(size_t) h].store (binMax, std::memory_order_relaxed);
                peakHead.store ((h + 1) % viewBins, std::memory_order_relaxed);
                binMax = 0.0f;
                binCount = 0;
            }
        }

        // 2. nuovi grani
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart)
                originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            if (patternMode)
                prevStep = stepCount (q - dq);   // un bordo proprio qui fa partire il grano
            cloudCountdown = 0.0;
        }

        if (patternMode)
        {
            const int64_t s = stepCount (q);
            if (running)
                for (int64_t k = prevStep + 1, fired = 0; k <= s && fired < 4; ++k, ++fired)
                    spawnPattern (p, n, k - 1, spq);
            prevStep = running ? std::max (prevStep, s) : s;
        }
        else if (p.mode == Mode::cloud && running)
        {
            cloudCountdown -= 1.0;
            if (cloudCountdown <= 0.0)
            {
                spawnCloud (p, n);
                double interval = sr / clampD (p.density, 0.1, 1000.0);
                if (p.randomness > 0.0)
                    interval *= 1.0 + 0.9 * p.randomness * randomSigned();
                cloudCountdown += std::max (1.0, interval);
            }
        }

        // 3. lettura dei grani
        double wet[maxChannels] = {};
        for (auto& g : grains)
        {
            if (! g.active) continue;
            if (g.pre > 0) { --g.pre; continue; }   // attesa (casualita' sui tempi)

            const double a = (double) g.age;
            double env;
            if (g.hann)
                env = 0.5 - 0.5 * std::cos (2.0 * M_PI * (a + 0.5) / g.length);
            else
            {
                env = 1.0;
                if (g.fadeIn > 0)  env *= std::min (1.0, (a + 0.5) / g.fadeIn);
                if (g.fadeOut > 0) env *= std::min (1.0, (g.length - a - 0.5) / g.fadeOut);
            }
            env *= g.gain;

            const double pos = g.start + g.rate * a;
            if (g.level < 0)
                for (int ch = 0; ch < numChannels; ++ch)
                    wet[ch] += env * readAt (ch, pos);
            else
            {
                double v[maxChannels] = {};
                readFiltered (g.level, pos, g.lrate, numChannels, v);
                for (int ch = 0; ch < numChannels; ++ch)
                    wet[ch] += env * v[ch];
            }

            if (++g.age >= g.length)
                g.active = false;
        }

        for (int ch = 0; ch < numChannels; ++ch)
            io[ch][n] = (float) (p.dryGain * x[ch] + p.wetGain * wet[ch]);
    }

    clockQ += numSamples * dq;
    uiRunning.store (running, std::memory_order_relaxed);
    uiPending.store (pendingStart, std::memory_order_relaxed);

    for (int i = 0; i < maxGrains; ++i)
    {
        const auto& g = grains[(size_t) i];
        const float v = g.active && g.pre == 0
            ? (float) (((double) writeCount - (g.start + g.rate * g.age)) / sr) : -1.0f;
        grainView[(size_t) i].store (v, std::memory_order_relaxed);
    }
}

// ------------------------------------------------------------------ limitatore

void SafetyLimiter::prepare (double sampleRate)
{
    thr = std::pow (10.0, limThreshDb / 20.0);
    rel = 1.0 - std::exp (-1.0 / (limReleaseS * std::max (1.0, sampleRate)));
    reset();
}

void SafetyLimiter::reset()
{
    g = 1.0;
    gMin = 1.0;
}

void SafetyLimiter::process (float* const* io, int numChannels, int numSamples)
{
    for (int n = 0; n < numSamples; ++n)
    {
        double peak = 0.0;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            if (! std::isfinite (io[ch][n]))
                io[ch][n] = 0.0f;
            peak = std::max (peak, (double) std::abs (io[ch][n]));
        }

        const double target = peak > thr ? thr / peak : 1.0;
        if (target < g)
            g = target;                    // attacco istantaneo
        else if (g < 1.0)
        {
            g += (target - g) * rel;       // rilascio di 100 ms
            if (target - g < 1e-9)
                g = target;
        }
        gMin = std::min (gMin, g);

        if (g < 1.0 || peak > 1.0)
            for (int ch = 0; ch < numChannels; ++ch)
                io[ch][n] = (float) std::max (-1.0, std::min (1.0, io[ch][n] * g));
    }
}

} // namespace grani
