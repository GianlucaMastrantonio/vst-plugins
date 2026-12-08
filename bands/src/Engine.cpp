#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace bande
{

namespace
{
    constexpr double pi = 3.141592653589793;
    constexpr double ln10over20 = 0.11512925464970229;   // ln(10) / 20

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

    std::string trim (const std::string& s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace ((unsigned char) s[a])) ++a;
        while (b > a && std::isspace ((unsigned char) s[b - 1])) --b;
        return s.substr (a, b - a);
    }

    std::string quoted (const std::string& t) { return "'" + t + "'"; }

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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Bands"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) is not used in Bands"; break; }
                if (c == '>' || c == '-') { r.why = quoted (token) + ": there are no accents in Bands, the volume goes in its column"; break; }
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

    // numero di una cella: virgola o punto decimale, suffisso facoltativo (ms, db, hz, k)
    bool cellNumber (std::string s, const char* suffix, double& v)
    {
        s = lower (trim (s));
        const std::string suf (suffix);
        if (! suf.empty() && s.size() >= suf.size() && s.compare (s.size() - suf.size(), suf.size(), suf) == 0)
            s = trim (s.substr (0, s.size() - suf.size()));
        for (auto& c : s) if (c == ',') c = '.';
        if (s.empty()) return false;
        char* end = nullptr;
        v = std::strtod (s.c_str(), &end);
        return end != s.c_str() && *end == '\0' && std::isfinite (v);
    }

    bool readMs (const std::string& text, double lo, double hi, double& ms, std::string& why, const char* what)
    {
        double v = 0.0;
        if (! cellNumber (text, "ms", v)) { why = quoted (trim (text)) + ": " + what + " in milliseconds, for example 2 or 150"; return false; }
        if (v < 0.0) { why = quoted (trim (text)) + ": cannot be negative"; return false; }
        why.clear();
        if (v < lo) { v = lo; why = "limited to " + formatNumber (lo) + " ms"; }
        if (v > hi) { v = hi; why = "limited to " + formatNumber (hi) + " ms"; }
        ms = v;
        return true;
    }

    // centro di banda: "60", "1.5k", "250hz"
    bool readHz (const std::string& token, double& hz)
    {
        std::string s = lower (token);
        if (s.size() >= 2 && s.compare (s.size() - 2, 2, "hz") == 0) s = s.substr (0, s.size() - 2);
        double mult = 1.0;
        if (! s.empty() && s.back() == 'k') { mult = 1000.0; s.pop_back(); }
        if (s.empty()) return false;
        char* end = nullptr;
        const double v = std::strtod (s.c_str(), &end);
        if (end == s.c_str() || *end != '\0' || ! std::isfinite (v)) return false;
        hz = v * mult;
        return true;
    }

    std::string fmtHz (double hz)
    {
        if (hz >= 1000.0) return formatNumber (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + " kHz";
        return formatNumber (hz, hz < 100.0 ? 1 : 0) + " Hz";
    }

    constexpr double semitone = 1.0594630943592953;   // 2^(1/12)
}

std::string formatNumber (double v, int decimals)
{
    char buf[48];
    std::snprintf (buf, sizeof buf, "%.*f", decimals, v);
    std::string s = buf;
    if (s.find ('.') != std::string::npos)
    {
        while (! s.empty() && s.back() == '0') s.pop_back();
        if (! s.empty() && s.back() == '.') s.pop_back();
    }
    if (s == "-0") s = "0";
    for (auto& c : s) if (c == ',') c = '.';
    return s;
}

// --------------------------------------------------------------- righe di testo

bool parseTimes (const std::string& text, TimeLine& out)
{
    TimeLine l;
    bool bad = false;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readTime (token);
        if (r.status != 0) { bad = true; return; }
        if (l.size >= maxSteps) return;
        l.steps[(size_t) l.size].len16 = r.v16; l.steps[(size_t) l.size].rest = r.rest; ++l.size;
    });
    // Una riga con errori non vale (resta quella di prima). Una riga vuota vale: sempre aperta.
    if (bad) return false;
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
            info.what = (r.rest ? std::string ("rest ") : std::string ("opens, step ")) + formatSixteenths (r.v16) + "/16";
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
    return formatNumber (v, 2);
}

bool parseAttack (const std::string& text, double& ms, std::string& why)
{ return readMs (text, minAttackMs, maxAttackMs, ms, why, "the attack"); }

bool parseRelease (const std::string& text, double& ms, std::string& why)
{ return readMs (text, minReleaseMs, maxReleaseMs, ms, why, "the release"); }

bool parseVolume (const std::string& text, double& db, bool& mute, std::string& why)
{
    const std::string s = lower (trim (text));
    if (s == "mute" || s == "muta" || s == "m" || s == "-inf" || s == "-inf db" || s == "-infdb")
    {
        mute = true; db = minVolDb; why.clear();
        return true;
    }
    double v = 0.0;
    if (! cellNumber (s, "db", v)) { why = quoted (trim (text)) + ": volume in dB (for example -6 or +3) or mute"; return false; }
    mute = false;
    why.clear();
    if (v < minVolDb) { v = minVolDb; why = "limited to -60 dB"; }
    if (v > maxVolDb) { v = maxVolDb; why = "limited to +12 dB"; }
    db = v;
    return true;
}

bool parseCenters (const std::string& text, int bands, double sr, std::vector<double>& out, std::string& why)
{
    std::vector<double> c;
    bool bad = false;
    forEachToken (text, [&] (const std::string& token)
    {
        double hz = 0.0;
        if (! readHz (token, hz)) { bad = true; return; }
        c.push_back (hz);
    });
    const double hi = 0.45 * sr;
    if (bad) { why = "there is a value that is not a frequency"; return false; }
    if (c.empty()) { why = "no frequency written"; return false; }
    if (bands > 0 && (int) c.size() != bands)
    {
        why = "needs " + std::to_string (bands) + " frequencies, you wrote " + std::to_string (c.size());
        return false;
    }
    for (size_t i = 0; i < c.size(); ++i)
    {
        if (c[i] < minHz || c[i] > hi)
        {
            why = fmtHz (c[i]) + " is out of range (from 20 Hz to " + fmtHz (hi) + ")";
            return false;
        }
        if (i > 0 && c[i] < c[i - 1] * semitone * 0.9999)
        {
            why = fmtHz (c[i]) + " must be at least a semitone above " + fmtHz (c[i - 1]);
            return false;
        }
    }
    why.clear();
    out = c;
    return true;
}

std::vector<TokenInfo> describeCenters (const std::string& text, double sr)
{
    std::vector<TokenInfo> out;
    const double hi = 0.45 * sr;
    double prev = 0.0;
    int i = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        double hz = 0.0;
        if (! readHz (token, hz)) info.what = quoted (token) + ": not a frequency (write 250 or 1.5k)";
        else if (hz < minHz || hz > hi) info.what = quoted (token) + ": out of range (from 20 Hz to " + fmtHz (hi) + ")";
        else if (prev > 0.0 && hz < prev * semitone * 0.9999) info.what = quoted (token) + ": must be at least a semitone above the previous one";
        else
        {
            info.ok = true;
            info.what = "band " + std::to_string (i + 1) + ": " + fmtHz (hz);
            prev = hz;
        }
        ++i;
        out.push_back (info);
    });
    return out;
}

// --------------------------------------------------------------- banco

int fftSizeFor (double sr)
{
    if (sr <= 50000.0) return 4096;
    if (sr <= 100000.0) return 8192;
    return 16384;
}

Layout computeLayout (int bands, double fmin, double fmax, const std::vector<double>* centers, double sr, int fftN)
{
    Layout l;
    const int B = bands >= 16 ? 16 : 8;
    l.bands = B;
    const double hiLim = 0.45 * sr;
    auto& e = l.edge;
    bool manualOk = centers != nullptr && (int) centers->size() == B;
    if (manualOk)
        for (int k = 0; k < B; ++k)
        {
            const double c = (*centers)[(size_t) k];
            if (! std::isfinite (c) || c < minHz || c > hiLim || (k > 0 && c <= (*centers)[(size_t) k - 1])) manualOk = false;
        }
    if (manualOk)
    {
        l.manual = true;
        const auto& c = *centers;
        for (int j = 1; j < B; ++j) e[(size_t) j] = std::sqrt (c[(size_t) j - 1] * c[(size_t) j]);
        e[0] = c[0] * c[0] / e[1];
        e[(size_t) B] = c[(size_t) B - 1] * c[(size_t) B - 1] / e[(size_t) B - 1];
    }
    else
    {
        const double lo = clampD (std::isfinite (fmin) ? fmin : 60.0, minHz, hiLim / 2.0);
        const double hi = clampD (std::isfinite (fmax) ? fmax : 16000.0, 2.0 * lo, hiLim);
        for (int j = 0; j <= B; ++j) e[(size_t) j] = lo * std::pow (hi / lo, (double) j / B);
    }
    for (int k = 0; k < B; ++k) l.center[(size_t) k] = std::sqrt (e[(size_t) k] * e[(size_t) k + 1]);

    const double df = sr / std::max (16, fftN);
    for (int j = 1; j < B; ++j)
    {
        const double wl = std::log2 (e[(size_t) j] / e[(size_t) j - 1]);
        const double wr = std::log2 (e[(size_t) j + 1] / e[(size_t) j]);
        const double wmin = std::max (1e-6, std::min (wl, wr));
        double t = 0.25 * wmin;
        // almeno due bin di larghezza: e (2^(t/2) - 2^(-t/2)) >= 2 df
        const double r = 2.0 * df / e[(size_t) j];
        const double x = 0.5 * (r + std::sqrt (r * r + 4.0));
        t = std::max (t, 2.0 * std::log2 (x));
        // le transizioni di una banda non si sovrappongono
        t = std::min (t, 0.9 * wmin);
        l.tw[(size_t) j] = std::max (t, 1e-6);
    }
    return l;
}

namespace
{
    // gradino che sale da 0 a 1 attorno al bordo interno j
    inline double stepAt (const Layout& l, int j, double log2f)
    {
        const double t = l.tw[(size_t) j];
        const double x = (log2f - (std::log2 (l.edge[(size_t) j]) - 0.5 * t)) / t;
        if (x <= 0.0) return 0.0;
        if (x >= 1.0) return 1.0;
        return 0.5 - 0.5 * std::cos (pi * x);
    }
}

double bandWeight (const Layout& l, int k, double f)
{
    const int B = l.bands;
    if (k < 0 || k >= B) return 0.0;
    const double lf = f > 0.0 ? std::log2 (f) : -1e9;
    const double lo = k == 0 ? 1.0 : stepAt (l, k, lf);
    const double hi = k == B - 1 ? 0.0 : stepAt (l, k + 1, lf);
    return std::max (0.0, lo - hi);
}

// ------------------------------------------------------------------- Engine

void Engine::buildWindow()
{
    const int N = fftN;
    win.assign ((size_t) N, 0.0);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * pi * i / N);   // Hann periodica
    int bits = 0;
    while ((1 << bits) < N) ++bits;
    rev.assign ((size_t) N, 0);
    for (int i = 0; i < N; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev[(size_t) i] = r;
    }
    cosT.assign ((size_t) N / 2, 0.0);
    sinT.assign ((size_t) N / 2, 0.0);
    for (int k = 0; k < N / 2; ++k) { cosT[(size_t) k] = std::cos (2.0 * pi * k / N); sinT[(size_t) k] = std::sin (2.0 * pi * k / N); }
    fr.assign ((size_t) N, 0.0); fi.assign ((size_t) N, 0.0);
    zr.assign ((size_t) N, 0.0); zi.assign ((size_t) N, 0.0);
}

void Engine::fft (double* re, double* im, bool inverse) const
{
    const int n = fftN;
    for (int i = 0; i < n; ++i)
    {
        const int j = rev[(size_t) i];
        if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
    }
    for (int len = 2; len <= n; len <<= 1)
    {
        const int half = len >> 1, step = n / len;
        for (int i = 0; i < n; i += len)
            for (int j = 0; j < half; ++j)
            {
                const double c = cosT[(size_t) (j * step)];
                const double s = inverse ? sinT[(size_t) (j * step)] : -sinT[(size_t) (j * step)];
                const int a = i + j, b = a + half;
                const double vr = re[b] * c - im[b] * s;
                const double vi = re[b] * s + im[b] * c;
                re[b] = re[a] - vr; im[b] = im[a] - vi;
                re[a] += vr; im[a] += vi;
            }
    }
}

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    fftN = fftSizeFor (sr);
    hop = fftN / 4;
    buildWindow();
    for (auto& c : ch)
    {
        c.in.assign ((size_t) fftN, 0.0);
        for (auto& a : c.acc) a.assign ((size_t) fftN, 0.0);
        for (auto& r : c.ready) r.assign ((size_t) hop, 0.0);
    }
    for (auto& m : mask) m.assign ((size_t) fftN / 2 + 1, 0.0);
    hits.reserve (1024);
    hist.assign ((size_t) histCap, HistSeg {});
    limT = std::exp (limThreshDb * ln10over20);
    limRel = 1.0 - std::exp (-1.0 / (limReleaseS * sr));
    setRows (rows);   // ricalcola i coefficienti degli inviluppi
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        std::fill (c.in.begin(), c.in.end(), 0.0);
        for (auto& a : c.acc) std::fill (a.begin(), a.end(), 0.0);
        for (auto& r : c.ready) std::fill (r.begin(), r.end(), 0.0);
    }
    writePos = 0; hopPos = 0; accStart = 0;
    masksValid = false;
    for (int k = 0; k < maxBands; ++k)
    {
        env[(size_t) k] = 0.0; phase[(size_t) k] = 0; clk[(size_t) k].valid = false;
        volS[(size_t) k] = -1.0;
    }
    for (auto& lb : lastBand) lb.fill (0.0);
    runW = 1.0;
    paramsValid = false;
    limG = 1.0; limMinG = 1.0; reconErr = 0.0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false;
    histStart = 0; histSize = 0; absPos = 0;
    prevQValid = false; prevQ = 0.0;
}

void Engine::setRows (const Rows& r)
{
    rows = r;
    for (int k = 0; k < maxBands; ++k)
    {
        const auto& b = rows[(size_t) k];
        attLen[(size_t) k] = std::max (1.0, clampD (b.attackMs, minAttackMs, maxAttackMs) * 0.001 * sr);
        const double relS = std::max (1.0, clampD (b.releaseMs, minReleaseMs, maxReleaseMs) * 0.001 * sr);
        relCoef[(size_t) k] = std::exp (std::log (1e-3) / relS);   // -60 dB alla fine del rilascio
        clk[(size_t) k].valid = false;
    }
}

void Engine::setCenters (const std::vector<double>& c)
{
    centers = c;
    centersDirty = true;
}

void Engine::rebuildMasks (const Params& p)
{
    const int B = p.bands >= 16 ? 16 : 8;
    const bool useManual = p.manual && (int) centers.size() == B;
    layout = computeLayout (B, p.fmin, p.fmax, useManual ? &centers : nullptr, sr, fftN);
    const int half = fftN / 2;
    // gradini attorno ai bordi interni, poi w_k = S_k - S_(k+1) (somma esattamente 1)
    std::array<double, maxBands + 1> lo {}, inv {};
    for (int j = 1; j < B; ++j)
    {
        lo[(size_t) j] = std::log2 (layout.edge[(size_t) j]) - 0.5 * layout.tw[(size_t) j];
        inv[(size_t) j] = 1.0 / layout.tw[(size_t) j];
    }
    for (int i = 0; i <= half; ++i)
    {
        const double f = (double) i * sr / fftN;
        const double lf = f > 0.0 ? std::log2 (f) : -1e9;
        double prev = 1.0;   // S_0 = 1
        for (int k = 0; k < B; ++k)
        {
            double next = 0.0;   // S_B = 0
            if (k + 1 < B)
            {
                const double x = (lf - lo[(size_t) k + 1]) * inv[(size_t) k + 1];
                next = x <= 0.0 ? 0.0 : x >= 1.0 ? 1.0 : 0.5 - 0.5 * std::cos (pi * x);
            }
            mask[(size_t) k][(size_t) i] = prev - next;
            prev = next;
        }
    }
    for (int k = B; k < maxBands; ++k) std::fill (mask[(size_t) k].begin(), mask[(size_t) k].end(), 0.0);
    activeBands = B;
    maskBands = B; maskManual = p.manual; maskFmin = p.fmin; maskFmax = p.fmax;
    centersDirty = false;
    masksValid = true;
    layoutDirty = false;
}

void Engine::runFrame (int numChannels)
{
    const int N = fftN, mskN = N - 1, half = N / 2;
    const double scale = 1.0 / (1.5 * N);   // Hann^2 a passo N/4 somma a 1,5; IFFT non normalizzata
    for (int c = 0; c < numChannels; ++c)
    {
        auto& C = ch[(size_t) c];
        for (int k = 0; k < N; ++k) { fr[(size_t) k] = C.in[(size_t) ((writePos + k) & mskN)] * win[(size_t) k]; fi[(size_t) k] = 0.0; }
        fft (fr.data(), fi.data(), false);
        for (int pr = 0; pr < maxBands / 2; ++pr)
        {
            const int a = 2 * pr, b = a + 1;
            const bool actA = a < activeBands, actB = b < activeBands;
            if (! actA && ! actB) continue;
            const auto& ma = mask[(size_t) a];
            const auto& mb = mask[(size_t) b];
            for (int k = 0; k < N; ++k)
            {
                const int kk = k <= half ? k : N - k;
                const double wa = actA ? ma[(size_t) kk] : 0.0;
                const double wb = actB ? mb[(size_t) kk] : 0.0;
                const double xr = fr[(size_t) k], xi = fi[(size_t) k];
                zr[(size_t) k] = xr * wa - xi * wb;
                zi[(size_t) k] = xi * wa + xr * wb;
            }
            fft (zr.data(), zi.data(), true);
            auto& A = C.acc[(size_t) a];
            auto& Bv = C.acc[(size_t) b];
            for (int k = 0; k < N; ++k)
            {
                const int pos = (accStart + k) & mskN;
                const double w = win[(size_t) k] * scale;
                A[(size_t) pos] += zr[(size_t) k] * w;
                Bv[(size_t) pos] += zi[(size_t) k] * w;
            }
        }
        for (int k = 0; k < maxBands; ++k)
        {
            auto& A = C.acc[(size_t) k];
            auto& R = C.ready[(size_t) k];
            for (int i = 0; i < hop; ++i)
            {
                const int pos = (accStart + i) & mskN;
                R[(size_t) i] = A[(size_t) pos];
                A[(size_t) pos] = 0.0;
            }
        }
    }
    accStart = (accStart + hop) & mskN;
}

void Engine::triggerAt (int k, double elapsed)
{
    // Inviluppo come se il colpo fosse arrivato `elapsed` campioni fa partendo da chiuso.
    const size_t K = (size_t) k;
    if (elapsed < attLen[K]) { phase[K] = 1; attFrom[K] = 0.0; attPos[K] = std::max (0.0, elapsed); return; }
    const double v = std::exp (std::log (relCoef[K]) * (elapsed - attLen[K]));
    if (v < 1e-4) { env[K] = 0.0; phase[K] = 0; }
    else { env[K] = v; phase[K] = 2; }
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    hits.clear();
    numChannels = std::max (1, std::min (numChannels, channels));

    {
        const int pb = p.bands >= 16 ? 16 : 8;
        if (! masksValid) rebuildMasks (p);
        else if (pb != maskBands || p.manual != maskManual || centersDirty
                 || std::abs (p.fmin - maskFmin) > 1e-6 * maskFmin || std::abs (p.fmax - maskFmax) > 1e-6 * maskFmax)
            layoutDirty = true;   // le maschere cambiano al prossimo passo della STFT
    }

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);

    // ---- orologio del pattern (come negli altri plugin)
    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25
                       : p.startQuant == StartQuant::bar ? std::max (0.25, t.barQ) : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    auto invalidate = [&]() { for (auto& c : clk) c.valid = false; };
    const bool transportStarted = t.playing && ! wasPlaying;
    wasPlaying = t.playing;
    bool jumped = false;
    if (t.playing && t.hasPpq)
    {
        if (clockValid && std::abs (t.ppq - clockQ) > std::max (0.01, 4.0 * dq)) jumped = true;
        clockQ = t.ppq;
        clockValid = true;
    }
    else if (! clockValid)
    {
        clockQ = 0.0;
        clockValid = true;
    }

    // Storia della posizione dei blocchi: il pattern segue il tempo del suono che esce,
    // cioe' la posizione dell'ingresso di N campioni fa (latenza), anche con il tempo che cambia.
    {
        bool merge = false;
        if (histSize > 0)
        {
            const auto& last = hist[(size_t) ((histStart + histSize - 1) & histMask)];
            merge = std::abs (last.dq - dq) < 1e-18 && std::abs (last.q0 + (double) (absPos - last.abs) * last.dq - clockQ) < 1e-9;
        }
        if (! merge)
        {
            if (histSize == histCap) { histStart = (histStart + 1) & histMask; --histSize; }
            hist[(size_t) ((histStart + histSize) & histMask)] = { absPos, clockQ, dq };
            ++histSize;
        }
    }
    auto contentQ = [&] (int n, double& segDq)
    {
        const int64_t m = absPos + n - fftN;
        while (histSize >= 2 && hist[(size_t) ((histStart + 1) & histMask)].abs <= m)
        {
            histStart = (histStart + 1) & histMask;
            --histSize;
        }
        const auto& e = hist[(size_t) histStart];
        segDq = e.dq;
        return e.q0 + (double) (m - e.abs) * e.dq;
    };
    double dq0 = dq;
    const double q0 = contentQ (0, dq0);

    if (! p.run) { running = false; pendingStart = false; }
    else
    {
        if (! running && ! pendingStart) { pendingStart = true; startAtQ = quantized (q0); }
        else if (p.refStart && (transportStarted || jumped || ! originByStart))
        {
            running = false;
            pendingStart = true;
            // dopo un salto o una partenza l'origine e' la nuova posizione del brano,
            // che arriva in uscita N campioni dopo
            startAtQ = (transportStarted || jumped) ? quantized (clockQ) : quantized (q0);
        }
    }
    if (p.refStart != originByStart) invalidate();
    originByStart = p.refStart;

    // ---- coefficienti
    const double paramSmooth = 1.0 - std::exp (-1.0 / (0.010 * sr));   // mix, volume, profondita', volumi di banda
    const double runStep = 1.0 / std::max (1.0, runFadeMs / 1000.0 * sr);
    const double mixT = clampD (p.mix, 0.0, 1.0), outT = clampD (p.outGain, 0.0, 16.0), depthT = clampD (p.depth, 0.0, 1.0);
    if (! paramsValid) { mixS = mixT; outS = outT; depthS = depthT; paramsValid = true; }
    std::array<double, maxBands> volT {};
    for (int k = 0; k < maxBands; ++k)
    {
        const auto& r = rows[(size_t) k];
        volT[(size_t) k] = (r.mute ? 0.0 : std::exp (clampD (r.volDb, minVolDb, maxVolDb) * ln10over20));
        if (volS[(size_t) k] < 0.0) volS[(size_t) k] = volT[(size_t) k];
    }

    // posizione di una riga al tempo q: passo, inizio, e inviluppo come se si fosse suonato
    auto locateRow = [&] (int k, double q)
    {
        const auto& tl = rows[(size_t) k].times;
        auto& c = clk[(size_t) k];
        const double cycleQ = timesSum16 (tl) / 4.0;
        const double base = p.refStart ? originQ : 0.0;
        const double rel = q - base;
        const double cyc = std::floor (rel / cycleQ + 1e-12);
        const double off = rel - cyc * cycleQ;
        double acc = 0.0;
        int i = 0;
        for (; i < tl.size - 1; ++i)
        {
            const double l = tl.steps[(size_t) i].len16 / 4.0;
            if (off + 1e-9 < acc + l) break;
            acc += l;
        }
        c.idx = i;
        c.startQ = base + cyc * cycleQ + acc;
        c.lenQ = tl.steps[(size_t) i].len16 / 4.0;
        c.valid = true;
        // ultimo colpo (passo non pausa) prima di q
        if (nonRestCount (tl) == 0) { env[(size_t) k] = 0.0; phase[(size_t) k] = 0; return false; }
        double back = q - c.startQ;
        int j = i;
        if (tl.steps[(size_t) j].rest)
            for (int g = 0; g < tl.size; ++g)
            {
                j = (j - 1 + tl.size) % tl.size;
                back += tl.steps[(size_t) j].len16 / 4.0;
                if (! tl.steps[(size_t) j].rest) break;
            }
        const double el = back / dq;
        if (! tl.steps[(size_t) i].rest && el < 0.5)
        {
            // colpo proprio adesso
            const size_t K = (size_t) k;
            phase[K] = 1; attFrom[K] = env[K]; attPos[K] = 0.0;
            return true;
        }
        triggerAt (k, el);
        return false;
    };

    for (int n = 0; n < numSamples; ++n)
    {
        // ---- pattern
        double sdq = dq;
        const double q = contentQ (n, sdq);
        // salto nel tempo del contenuto (ciclo, spostamento): le righe si rimettono al loro posto
        if (prevQValid && std::abs (q - prevQ - sdq) > std::max (0.01, 4.0 * sdq))
        {
            invalidate();
            if (pendingStart) startAtQ = quantized (q);
        }
        prevQ = q; prevQValid = true;
        if (pendingStart && q + 1e-9 >= startAtQ && q - startAtQ < 0.5)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            invalidate();
        }
        const bool patternOn = running;
        runW = clampD (runW + (patternOn ? runStep : -runStep), 0.0, 1.0);

        mixS += (mixT - mixS) * paramSmooth;
        outS += (outT - outS) * paramSmooth;
        depthS += (depthT - depthS) * paramSmooth;

        std::array<double, maxBands> g {};
        for (int k = 0; k < maxBands; ++k)
        {
            const size_t K = (size_t) k;
            volS[K] += (volT[K] - volS[K]) * paramSmooth;
            if (k >= activeBands) { g[K] = 1.0; clk[K].valid = false; continue; }   // banda che si sta svuotando dopo un cambio da 16 a 8
            const auto& tl = rows[K].times;
            double open = 1.0;
            if (tl.size == 0) { env[K] = 1.0; phase[K] = 0; clk[K].valid = false; }
            else
            {
                if (patternOn)
                {
                    auto& c = clk[K];
                    if (! c.valid)
                    {
                        if (locateRow (k, q) && hits.size() < hits.capacity()) hits.push_back ({ k, n });
                    }
                    else
                    {
                        int guard = 0;
                        while (q + 1e-9 >= c.startQ + c.lenQ && guard++ < 64)
                        {
                            c.startQ += c.lenQ;
                            c.idx = (c.idx + 1) % tl.size;
                            c.lenQ = tl.steps[(size_t) c.idx].len16 / 4.0;
                            if (! tl.steps[(size_t) c.idx].rest)
                            {
                                phase[K] = 1; attFrom[K] = env[K]; attPos[K] = 0.0;
                                if (hits.size() < hits.capacity()) hits.push_back ({ k, n });
                            }
                        }
                    }
                }
                else clk[K].valid = false;

                // inviluppo
                if (phase[K] == 1)
                {
                    const double x = attPos[K] / attLen[K];
                    if (x >= 1.0) { env[K] = 1.0; phase[K] = 2; }
                    else env[K] = attFrom[K] + (1.0 - attFrom[K]) * (0.5 - 0.5 * std::cos (pi * x));
                    attPos[K] += 1.0;
                }
                else if (phase[K] == 2)
                {
                    env[K] *= relCoef[K];
                    if (env[K] < 1e-4) { env[K] = 0.0; phase[K] = 0; }
                }
                open = env[K];
            }
            g[K] = volS[K] * ((1.0 - depthS) + depthS * open);
        }

        const double w = runW * mixS;
        double y[maxChannels] = {};
        double peak = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            auto& C = ch[(size_t) c];
            const double dry = C.in[(size_t) writePos];   // ingresso di N campioni fa
            double wet = 0.0;
            if (solo >= 0) wet = C.ready[(size_t) solo][(size_t) hopPos];
            else
            {
                double raw = 0.0;
                for (int k = 0; k < maxBands; ++k)
                {
                    const double b = C.ready[(size_t) k][(size_t) hopPos];
                    lastBand[(size_t) c][(size_t) k] = b;
                    wet += g[(size_t) k] * b;
                    raw += b;
                }
                reconErr = std::max (reconErr, std::abs (raw - dry));
            }
            double x = io[c][n];
            if (! std::isfinite (x)) x = 0.0;
            C.in[(size_t) writePos] = x;
            double v = outS * (dry + w * (wet - dry));
            if (! std::isfinite (v)) v = 0.0;
            y[c] = v;
            peak = std::max (peak, std::abs (v));
        }
        writePos = (writePos + 1) & (fftN - 1);
        if (++hopPos >= hop)
        {
            if (layoutDirty) rebuildMasks (p);
            runFrame (numChannels);
            hopPos = 0;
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
            v = std::max (-1.0, std::min (1.0, v));   // ultima protezione: mai oltre 0 dBFS
            io[c][n] = (float) v;
        }
    }

    clockQ += numSamples * dq;
    absPos += numSamples;

    for (int k = 0; k < maxBands; ++k)
    {
        const size_t K = (size_t) k;
        const bool on = running && k < activeBands && rows[K].times.size > 0 && clk[K].valid;
        vStep[K].store (on ? clk[K].idx : -1, std::memory_order_relaxed);
        const double open = rows[K].times.size == 0 ? 1.0 : env[K];
        const double gk = k < activeBands ? volT[K] * ((1.0 - depthS) + depthS * (running ? open : 1.0)) : 0.0;
        vOpen[K].store (gk, std::memory_order_relaxed);
    }
    vQ.store (prevQ, std::memory_order_relaxed);
    vOrigin.store (p.refStart ? originQ : 0.0, std::memory_order_relaxed);
    vRun.store (running, std::memory_order_relaxed);
}

} // namespace bande
