#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace dist
{

namespace
{
    constexpr double pi = 3.141592653589793;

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

    // ---- riga delle armoniche
    struct HarmToken { int status = 0; int order = 2; double gainDb = 0.0; bool clipped = false; std::string why; };

    HarmToken readHarmonic (const std::string& token)
    {
        HarmToken r;
        const std::string t = lower (token);
        const auto c = t.find (':');
        const std::string value = c == std::string::npos ? t : t.substr (0, c);
        std::string gain = c == std::string::npos ? std::string() : t.substr (c + 1);
        if (! gain.empty() && gain.front() == '+') gain.erase (0, 1);
        double v = 0.0;
        if (value.empty()) { r.status = 1; r.why = quoted (token) + ": harmonic number missing before the colon"; return r; }
        if (! parseNumber (value, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": not a number";
            for (char ch : value)
            {
                if (ch == 't' || ch == 'r' || ch == 's' || ch == '~') { r.why = quoted (token) + ": " + std::string (1, ch) + " is not used in this row, write the harmonic number and :dB"; break; }
                if (std::isalpha ((unsigned char) ch)) { r.why = quoted (token) + ": letter '" + std::string (1, ch) + "' not recognised, write a number from 2 to 9"; break; }
            }
            return r;
        }
        if (std::abs (v - std::round (v)) > 1e-9) { r.status = 1; r.why = quoted (token) + ": harmonics are whole numbers, from 2 to 9"; return r; }
        const int n = (int) std::lround (v);
        if (n == 1) { r.status = 1; r.why = quoted (token) + ": 1 is the note itself, it is already there; write the harmonics to add, from 2 to 9"; return r; }
        if (n < 2 || n > 9) { r.status = 1; r.why = quoted (token) + ": harmonics go from 2 to 9"; return r; }
        r.order = n;
        if (c != std::string::npos)
        {
            double g = 0.0;
            if (gain.empty()) { r.status = 1; r.why = quoted (token) + ": volume in dB missing after the colon"; return r; }
            if (! parseNumber (gain, g) || ! std::isfinite (g)) { r.status = 1; r.why = quoted (token) + ": the volume after the colon is not a number"; return r; }
            if (g < -60.0) { g = -60.0; r.clipped = true; }
            if (g > 0.0)   { g = 0.0;   r.clipped = true; }
            r.gainDb = g;
        }
        return r;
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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Distortions"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) goes in the amounts row"; break; }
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

    // ---- riga delle quantita'
    struct AmountToken { int status = 0; double value = 1.0; bool glide = false, clipped = false; std::string why; };

    AmountToken readAmount (const std::string& token)
    {
        AmountToken r;
        std::string s = lower (token);
        if (! s.empty() && s.front() == '~') { r.glide = true; s.erase (0, 1); }
        if (! s.empty() && s.back() == '~')
        {
            if (r.glide) { r.status = 1; r.why = quoted (token) + ": ~ repeated, once is enough"; return r; }
            r.glide = true; s.pop_back();
        }
        double v = 0.0;
        if (s.empty()) { r.status = 1; r.why = quoted (token) + ": number missing"; return r; }
        if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": not a number from 0 to 100";
            for (char c : s)
            {
                if (c == 't' || c == 's') { r.why = quoted (token) + ": " + std::string (1, c) + " goes in the times row, here only numbers from 0 to 100 and ~"; break; }
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Distortions"; break; }
                if (c == '%') { r.why = quoted (token) + ": write the number without %"; break; }
                if (std::isalpha ((unsigned char) c)) { r.why = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised"; break; }
            }
            return r;
        }
        if (v < 0.0) { v = 0.0; r.clipped = true; }
        if (v > 100.0) { v = 100.0; r.clipped = true; }
        r.value = v / 100.0;
        return r;
    }

    // ---- finestra di Kaiser
    double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 60; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1e-14 * sum) break;
        }
        return sum;
    }

    double tri (double v) { return (2.0 / pi) * std::asin (std::sin (0.5 * pi * v)); }
}

// --------------------------------------------------------------- righe di testo

bool parseHarmonics (const std::string& text, HarmonicList& out)
{
    HarmonicList l;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readHarmonic (token);
        if (r.status != 0) return;
        for (int i = 0; i < l.size; ++i)
            if (l.order[(size_t) i] == r.order) { l.gainDb[(size_t) i] = r.gainDb; return; }
        if (l.size >= maxHarmonics) return;
        l.order[(size_t) l.size] = r.order;
        l.gainDb[(size_t) l.size] = r.gainDb;
        ++l.size;
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeHarmonics (const std::string& text)
{
    std::vector<TokenInfo> out;
    std::vector<int> seen;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readHarmonic (token);
        if (r.status != 0) info.what = r.why;
        else
        {
            info.ok = true;
            info.what = "harmonic " + std::to_string (r.order) + " at " + fmtNum (r.gainDb, 1) + " dB";
            if (r.clipped) info.what += " (limited, from -60 to 0)";
            if (std::find (seen.begin(), seen.end(), r.order) != seen.end()) info.what += " (repeated: this one applies)";
            seen.push_back (r.order);
        }
        out.push_back (info);
    });
    return out;
}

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
            info.what = (r.rest ? std::string ("clean ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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

bool parseAmounts (const std::string& text, AmountLine& out)
{
    AmountLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readAmount (token);
        if (r.status == 0) { l.steps[(size_t) l.size].value = r.value; l.steps[(size_t) l.size].glide = r.glide; ++l.size; }
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeAmounts (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readAmount (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 values, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = (r.glide ? std::string ("glides to ") : std::string()) + fmtNum (r.value * 100.0, 1) + "%";
            if (r.clipped) info.what += " (limited, from 0 to 100)";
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

bool parseCurve (const std::string& text, Curve& out)
{
    std::vector<std::pair<double, double>> pts;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto c = token.find (':');
        if (c == std::string::npos) return;
        double x = 0.0, y = 0.0;
        if (! parseNumber (token.substr (0, c), x) || ! parseNumber (token.substr (c + 1), y)) return;
        if (! std::isfinite (x) || ! std::isfinite (y)) return;
        pts.push_back ({ clampD (x, 0.0, 1.0), clampD (y, 0.0, 1.0) });
    });
    if (pts.size() < 2) return false;
    std::stable_sort (pts.begin(), pts.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    if (pts.size() > (size_t) maxCurvePoints)
    {
        const auto last = pts.back();
        pts.resize ((size_t) maxCurvePoints - 1);
        pts.push_back (last);
    }
    pts.front().first = 0.0;
    pts.back().first = 1.0;
    Curve c;
    for (const auto& p : pts) { c.x[(size_t) c.size] = p.first; c.y[(size_t) c.size] = p.second; ++c.size; }
    out = c;
    return true;
}

std::string curveToString (const Curve& c)
{
    std::string s;
    for (int i = 0; i < c.size; ++i)
    {
        char buf[48];
        std::snprintf (buf, sizeof buf, "%s%.4f:%.4f", i ? " " : "", c.x[(size_t) i], c.y[(size_t) i]);
        s += buf;
    }
    return s;
}

double curveValue (const Curve& c, double x)
{
    if (c.size <= 0) return 1.0;
    if (x <= c.x[0]) return c.y[0];
    for (int i = 1; i < c.size; ++i)
        if (x <= c.x[(size_t) i])
        {
            const double x0 = c.x[(size_t) i - 1], x1 = c.x[(size_t) i];
            const double f = x1 > x0 ? (x - x0) / (x1 - x0) : 1.0;
            return c.y[(size_t) i - 1] + f * (c.y[(size_t) i] - c.y[(size_t) i - 1]);
        }
    return c.y[(size_t) c.size - 1];
}

// ------------------------------------------------------------------ funzioni

double harmonicsShape (double xn, const HarmonicList& h, double amount)
{
    xn = clampD (xn, -1.0, 1.0);
    // T0..T9 con la ricorrenza di Chebyshev
    double T[10];
    T[0] = 1.0; T[1] = xn;
    for (int k = 2; k < 10; ++k) T[k] = 2.0 * xn * T[k - 1] - T[k - 2];
    double s = 0.0;
    for (int i = 0; i < h.size; ++i)
        s += std::pow (10.0, h.gainDb[(size_t) i] / 20.0) * T[h.order[(size_t) i]];
    return amount * s;
}

double crossoverShape (double x, double threshold, double amount)
{
    const double t = std::max (1e-6, threshold);
    const double a = std::abs (x);
    if (a >= t) return x;
    const double p = 1.0 + 7.0 * clampD (amount, 0.0, 1.0);
    const double y = t * std::pow (a / t, p);
    return x < 0.0 ? -y : y;
}

double foldShape (double xn, int folds, double symmetry, double amount)
{
    const double a = clampD (amount, 0.0, 1.0);
    const double g = 1.0 + 2.0 * std::max (1, folds) * a;
    return tri (g * clampD (xn, -1.0, 1.0) + clampD (symmetry, -1.0, 1.0) * a);
}

// ------------------------------------------------------------------- Engine

Engine::Engine()
{
    // passa basso a 4x: taglio 0,11 cicli per campione (0,44 della frequenza base), Kaiser beta 9
    fir.h.assign ((size_t) firTaps, 0.0);
    const double fc = 0.11, beta = 9.0;
    const int M = firTaps - 1;
    double sum = 0.0;
    for (int n = 0; n < firTaps; ++n)
    {
        const double m = n - 0.5 * M;
        const double sinc = std::abs (m) < 1e-12 ? 2.0 * fc : std::sin (2.0 * pi * fc * m) / (pi * m);
        const double r = 2.0 * n / M - 1.0;
        const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
        fir.h[(size_t) n] = sinc * w;
        sum += fir.h[(size_t) n];
    }
    for (auto& v : fir.h) v /= sum;
}

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    phaseCentre = std::max (8, (int) std::lround (phaseMaxMs * sr / 1000.0));
    latency = (firTaps - 1) / osFactor + phaseCentre;
    holdLen = std::max (1, (int) std::lround (0.025 * sr * osFactor));
    envRelease = std::exp (-1.0 / (0.08 * sr * osFactor));
    const int upLen = firTaps / osFactor + 2;
    for (auto& c : ch)
    {
        c.upHist.assign ((size_t) upLen, 0.0);
        c.downHist.assign ((size_t) firTaps, 0.0);
        c.qVal.assign ((size_t) holdLen + 2, 0.0);
        c.qIdx.assign ((size_t) holdLen + 2, 0);
        c.dryLine.assign ((size_t) (latency + phaseCentre + 8), 0.0);
        c.wetDelay.assign ((size_t) (phaseCentre + 2), 0.0);
    }
    wLine.assign ((size_t) latency + 1, 0.0);
    amtLine.assign ((size_t) latency + 1, 0.0);
    stepStarts.reserve (256);
    onsets.reserve (256);
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        std::fill (c.upHist.begin(), c.upHist.end(), 0.0);
        std::fill (c.downHist.begin(), c.downHist.end(), 0.0);
        std::fill (c.dryLine.begin(), c.dryLine.end(), 0.0);
        std::fill (c.wetDelay.begin(), c.wetDelay.end(), 0.0);
        c.upPos = c.downPos = c.dryPos = c.wetPos = 0;
        c.qHead = c.qTail = 0; c.osIndex = 0; c.env = 0.0;
        c.modLp = c.phaseEnv = 0.0;
        c.dcX = c.dcY = c.tone = c.toneDry = 0.0;
    }
    bucketDry.fill (0.0); bucketWet.fill (0.0); bucketFill.fill (0.0);
    compGain = 1.0; amtOutPrev = 0.0;
    wetW = 0.0; amountS = 0.0;
    std::fill (wLine.begin(), wLine.end(), 0.0); wPos = 0;
    std::fill (amtLine.begin(), amtLine.end(), 0.0);
    fastEnv = slowEnv = 0.0; sinceOnset = 1 << 30; holdoff = 0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    std::fill (scope.begin(), scope.end(), 0.0f);
}

void Engine::pushUp (Channel& c, double x)
{
    c.upPos = (c.upPos + 1) % (int) c.upHist.size();
    c.upHist[(size_t) c.upPos] = x;
}

double Engine::upsampleTap (Channel& c, int phase) const
{
    // y[4n+p] = 4 * sum_j h[4j+p] x[n-j]
    const int L = (int) c.upHist.size();
    double s = 0.0;
    int idx = c.upPos;
    for (int k = phase; k < firTaps; k += osFactor)
    {
        s += fir.h[(size_t) k] * c.upHist[(size_t) idx];
        idx = idx == 0 ? L - 1 : idx - 1;
    }
    return osFactor * s;
}

double Engine::pushDown (Channel& c, double v, bool compute)
{
    c.downPos = (c.downPos + 1) % firTaps;
    c.downHist[(size_t) c.downPos] = v;
    if (! compute) return 0.0;
    double s = 0.0;
    int idx = c.downPos;
    for (int k = 0; k < firTaps; ++k)
    {
        s += fir.h[(size_t) k] * c.downHist[(size_t) idx];
        idx = idx == 0 ? firTaps - 1 : idx - 1;
    }
    return s;
}

double Engine::holdEnvelope (Channel& c, double v)
{
    const double a = std::abs (v);
    const int cap = (int) c.qVal.size();
    const int64_t i = c.osIndex++;
    while (c.qHead != c.qTail)
    {
        const int last = (c.qTail - 1 + cap) % cap;
        if (c.qVal[(size_t) last] <= a) c.qTail = last; else break;
    }
    c.qVal[(size_t) c.qTail] = a; c.qIdx[(size_t) c.qTail] = i;
    c.qTail = (c.qTail + 1) % cap;
    while (c.qIdx[(size_t) c.qHead] <= i - holdLen) c.qHead = (c.qHead + 1) % cap;
    const double hold = c.qVal[(size_t) c.qHead];
    c.env = std::max (hold, c.env * envRelease);
    return c.env;
}

void Engine::copyScope (float* dest) const
{
    const int pos = scopePos.load (std::memory_order_relaxed);
    for (int i = 0; i < scopeSize; ++i) dest[i] = scope[(size_t) ((pos + i) % scopeSize)];
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    stepStarts.clear();
    onsets.clear();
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
        stepStartQ = (p.refStart ? originQ : 0.0) + cyc * cycleQ + acc;
        stepLenQ = times.steps[(size_t) i].len16 / 4.0;
    };

    // ---- coefficienti
    const double fastA = 1.0 - std::exp (-1.0 / (0.0005 * sr)), fastR = 1.0 - std::exp (-1.0 / (0.015 * sr));
    const double slowA = 1.0 - std::exp (-1.0 / (0.040 * sr)), slowR = 1.0 - std::exp (-1.0 / (0.250 * sr));
    const double onsetFloor = std::pow (10.0, -55.0 / 20.0);
    const double sensRatio = std::pow (10.0, clampD (p.sensitivityDb, 1.0, 40.0) / 20.0);
    const int holdoffLen = (int) std::lround (0.040 * sr);
    const double curveLen = std::max (1.0, p.curveMs * sr / 1000.0);
    const double amountSmooth = 1.0 - std::exp (-1.0 / (0.002 * sr));
    const double wSmooth = 1.0 - std::exp (-1.0 / (0.005 * sr));
    const double powC = 1.0 - std::exp (-1.0 / (0.3 * sr));
    const double gainC = 1.0 - std::exp (-1.0 / (0.005 * sr));
    const double dcR4 = std::exp (-2.0 * pi * 5.0 / (sr * osFactor));
    const bool toneOn = p.toneHz < 19999.0;
    const double toneC = 1.0 - std::exp (-2.0 * pi * clampD (p.toneHz, 200.0, 20000.0) / sr);
    const double modC = 1.0 - std::exp (-2.0 * pi * clampD (p.colourHz, 5.0, 8000.0) / sr);
    const double phaseEnvR = std::exp (-1.0 / (0.08 * sr));
    const bool osType = p.type != Type::phase;
    const int dryLen = (int) ch[0].dryLine.size();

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
        double patternVal = 1.0;
        bool rest = false;
        if (running && p.usePattern && times.size > 0)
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
                    stepStartQ += stepLenQ;
                    ++curGlobal;
                    curTime = (curTime + 1) % times.size;
                    stepLenQ = times.steps[(size_t) curTime].len16 / 4.0;
                    if (stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
                }
            }
            rest = times.steps[(size_t) curTime].rest;
            if (amounts.size > 0)
            {
                int64_t k = curGlobal % amounts.size;
                if (k < 0) k += amounts.size;
                const auto& a = amounts.steps[(size_t) k];
                patternVal = a.value;
                if (a.glide)
                {
                    const int64_t kp = (k - 1 + amounts.size) % amounts.size;
                    const double prev = amounts.steps[(size_t) kp].value;
                    const double frac = clampD ((q - stepStartQ) / stepLenQ, 0.0, 1.0);
                    patternVal = prev + (a.value - prev) * frac;
                }
            }
        }
        else if (! p.usePattern) stepValid = false;

        // ---- attacchi (sull'ingresso, somma dei canali)
        double mono = 0.0;
        for (int c = 0; c < numChannels; ++c) mono += std::abs ((double) io[c][n]);
        mono /= numChannels;
        fastEnv += (mono - fastEnv) * (mono > fastEnv ? fastA : fastR);
        slowEnv += (mono - slowEnv) * (mono > slowEnv ? slowA : slowR);
        if (holdoff > 0) --holdoff;
        if (holdoff == 0 && fastEnv > onsetFloor && fastEnv > sensRatio * std::max (slowEnv, 1e-9))
        {
            sinceOnset = 0;
            holdoff = holdoffLen;
            if (onsets.size() < onsets.capacity()) onsets.push_back (n);
        }
        const double cx = std::min (1.0, (double) sinceOnset / curveLen);
        if (sinceOnset < (1 << 30)) ++sinceOnset;
        const double curveVal = p.followNote ? curveValue (curve, cx) : 1.0;

        const double amountTarget = clampD (p.amount, 0.0, 1.0) * patternVal * curveVal;
        amountS += (amountTarget - amountS) * amountSmooth;
        const double amt = amountS;
        lastAmountValue = amt;

        // il peso dell'effetto arriva all'uscita insieme all'audio a cui si riferisce
        const double wNow = (running && ! rest) ? clampD (p.mix, 0.0, 1.0) : 0.0;
        const int wl = (int) wLine.size();
        wPos = (wPos + 1) % wl;
        wLine[(size_t) wPos] = wNow;
        const double wTarget = wLine[(size_t) ((wPos + 1) % wl)];   // il valore di 'latency' campioni fa
        amtLine[(size_t) wPos] = amt;
        // la quantita' a cui corrisponde il suono che esce adesso (la fase la usa subito)
        const double amtOut = osType ? amtLine[(size_t) ((wPos + 1) % wl)] : amt;
        wetW += (wTarget - wetW) * wSmooth;

        double dryPow = 0.0, wetPow = 0.0;
        double outCh[maxChannels] = {};
        double wetCh[maxChannels] = {};
        double dryCh[maxChannels] = {};
        for (int c = 0; c < numChannels; ++c)
        {
            auto& C = ch[(size_t) c];
            const double x = io[c][n];

            // originale ritardato della latenza comune
            C.dryPos = (C.dryPos + 1) % dryLen;
            C.dryLine[(size_t) C.dryPos] = x;
            const int di = (C.dryPos - latency + dryLen * 4) % dryLen;
            const double dry = C.dryLine[(size_t) di];

            double wet;
            if (osType)
            {
                pushUp (C, x);
                double dec = 0.0;
                for (int ph = 0; ph < osFactor; ++ph)
                {
                    const double v = upsampleTap (C, ph);
                    const double e = std::max (holdEnvelope (C, v), 1e-5);
                    double y = v;
                    switch (p.type)
                    {
                        case Type::harmonics: y = v + e * harmonicsShape (v / e, harmonics, amt); break;
                        case Type::crossover: y = crossoverShape (v, p.threshold, amt); break;
                        case Type::fold:      y = e * foldShape (v / e, p.folds, p.symmetry, amt); break;
                        case Type::phase:     y = v; break;
                    }
                    // la continua nasce solo dalla parte aggiunta: si toglie a quella,
                    // cosi' il segnale originale non viene filtrato
                    const double added = y - v;
                    const double hp = added - C.dcX + dcR4 * C.dcY;
                    C.dcX = added; C.dcY = hp;
                    y = v + hp;
                    const double d = pushDown (C, y, ph == 0);
                    if (ph == 0) dec = d;
                }
                // ritardo fino alla latenza comune
                const int wdl = (int) C.wetDelay.size();
                C.wetPos = (C.wetPos + 1) % wdl;
                C.wetDelay[(size_t) C.wetPos] = dec;
                wet = C.wetDelay[(size_t) ((C.wetPos - phaseCentre + wdl * 4) % wdl)];
            }
            else
            {
                // fase: il ritardo segue il suono (diviso per il suo inviluppo)
                const double a = std::abs (x);
                C.phaseEnv = std::max (a, C.phaseEnv * phaseEnvR);
                C.modLp += (x / std::max (C.phaseEnv, 1e-5) - C.modLp) * modC;
                const double m = std::tanh (2.0 * C.modLp);
                const double delay = (double) latency + amt * (double) phaseCentre * m;
                const double rp = (double) C.dryPos - delay;
                const double fl = std::floor (rp);
                const double fr = rp - fl;
                auto at = [&] (int k) { return C.dryLine[(size_t) ((((int) fl + k) % dryLen + dryLen * 4) % dryLen)]; };
                const double y0 = at (-1), y1 = at (0), y2 = at (1), y3 = at (2);
                const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
                wet = ((c3 * fr + c2) * fr + c1) * fr + y1;
            }

            if (toneOn) { C.tone += (wet - C.tone) * toneC; wet = C.tone; }
            else C.tone = wet;

            dryPow += dry * dry;
            wetPow += wet * wet;
            dryCh[c] = dry;
            wetCh[c] = wet;
        }

        // ---- compensazione del volume
        {
            const double pos = clampD (amtOut, 0.0, 1.0) * (compBuckets - 1);
            const int k0 = std::min (compBuckets - 2, (int) pos);
            const double f = pos - k0;
            // si misura quando la quantita' non sta saltando (dopo i primi millisecondi di un salto)
            if (std::abs (amtOut - amtOutPrev) < 2e-3)
                for (int k = k0; k <= k0 + 1; ++k)
                {
                    const double wt = (k == k0 ? 1.0 - f : f) * powC;
                    if (wt <= 0.0) continue;
                    bucketFill[(size_t) k] += (1.0 - bucketFill[(size_t) k]) * wt;
                    bucketDry[(size_t) k] += (dryPow - bucketDry[(size_t) k]) * wt;
                    bucketWet[(size_t) k] += (wetPow - bucketWet[(size_t) k]) * wt;
                }
            amtOutPrev = amtOut;
            auto ratio = [&] (int k, int dir) -> double
            {
                for (int j = k; j >= 0 && j < compBuckets; j += dir)
                    if (bucketFill[(size_t) j] > 0.1 && bucketDry[(size_t) j] > 1e-14) return bucketWet[(size_t) j] / bucketDry[(size_t) j];
                return -1.0;
            };
            double r0 = ratio (k0, -1), r1 = ratio (k0 + 1, +1);
            if (r0 < 0.0) r0 = r1;
            if (r1 < 0.0) r1 = r0;
            const double r = r0 < 0.0 ? 1.0 : r0 + (r1 - r0) * f;
            // al massimo +6 dB; il crossover solo verso il basso: toglie energia alle code e ai piani,
            // e alzarlo per compensare alzerebbe i colpi forti, che passano intatti
            const double maxGain = p.type == Type::crossover ? 1.0 : 2.0;
            const double target = p.compensate ? clampD (1.0 / std::sqrt (std::max (r, 1e-6)), 0.125, maxGain) : 1.0;
            compGain += (target - compGain) * gainC;
        }

        for (int c = 0; c < numChannels; ++c)
        {
            const double w = wetCh[c] * compGain;
            outCh[c] = (dryCh[c] + wetW * (w - dryCh[c])) * p.outGain;
            io[c][n] = (float) outCh[c];
        }
        const int sp = scopePos.load (std::memory_order_relaxed);
        scope[(size_t) sp] = (float) outCh[0];
        scopePos.store ((sp + 1) % scopeSize, std::memory_order_relaxed);
    }

    clockQ += numSamples * dq;
    viewStepIdx.store (running && p.usePattern && times.size > 0 ? curTime : -1, std::memory_order_relaxed);
    if (running && p.usePattern && amounts.size > 0)
    {
        int64_t k = curGlobal % amounts.size;
        if (k < 0) k += amounts.size;
        viewAmountIdx.store ((int) k, std::memory_order_relaxed);
    }
    else viewAmountIdx.store (-1, std::memory_order_relaxed);
    viewAmountVal.store (amountS, std::memory_order_relaxed);
    viewCurveX.store (p.followNote ? std::min (1.0, (double) sinceOnset / curveLen) : -1.0, std::memory_order_relaxed);
}

} // namespace dist
