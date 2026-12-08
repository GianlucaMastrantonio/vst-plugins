// Terreno: motore. Vedi Engine.h.

#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <complex>
#include <cstdio>
#include <cstdlib>

namespace terreno
{

namespace
{
    constexpr double pi = 3.141592653589793;
    constexpr double twoPi = 2.0 * pi;
    constexpr double ln10over20 = 0.11512925464970229;

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }

    bool parseNumber (std::string s, double& out)
    {
        for (auto& c : s) if (c == ',') c = '.';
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
    void forEachToken (const std::string& text, bool commaSeparates, F&& f)
    {
        std::string token;
        for (char c : text)
        {
            if (std::isspace ((unsigned char) c) || c == ';' || (commaSeparates && c == ','))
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
        if (s == "-0") s = "0";
        for (auto& c : s) if (c == ',') c = '.';
        return s;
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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) does not exist here, a terrain has no direction"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) goes in the terrains row, for example 3~"; break; }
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

    // ---- riga dei terreni
    struct TerrainToken { int status = 0; TerrainStep step; std::string why; };

    TerrainToken readTerrain (const std::string& token)
    {
        TerrainToken r;
        std::string s = lower (token);
        auto glideFlag = [&]() -> bool
        {
            if (r.step.glide) { r.status = 1; r.why = quoted (token) + ": ~ repeated, once is enough"; return false; }
            r.step.glide = true;
            return true;
        };
        if (! s.empty() && s.front() == '~') { if (! glideFlag()) return r; s.erase (0, 1); }
        if (! s.empty() && s.back() == '~') { if (! glideFlag()) return r; s.pop_back(); }
        if (s.empty()) { r.status = 1; r.why = quoted (token) + ": terrain number missing, from 1 to 6"; return r; }
        for (char c : s)
        {
            if (c == 's') { r.status = 1; r.why = quoted (token) + ": s (rest) goes in the times row, for example 4s"; return r; }
            if (c == 't') { r.status = 1; r.why = quoted (token) + ": t (triplet) goes in the times row"; return r; }
            if (c == 'r') { r.status = 1; r.why = quoted (token) + ": r (reverse) does not exist here, a terrain has no direction"; return r; }
            if (c == '~') { r.status = 1; r.why = quoted (token) + ": ~ goes before or after the number, for example 3~"; return r; }
            if (std::isalpha ((unsigned char) c)) { r.status = 1; r.why = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, write the terrain number from 1 to 6"; return r; }
        }
        double v = 0.0;
        if (! parseNumber (s, v) || ! std::isfinite (v))
        { r.status = 1; r.why = quoted (token) + ": not a number, write the terrain number from 1 to 6"; return r; }
        if (std::abs (v - std::round (v)) > 1e-9)
        { r.status = 1; r.why = quoted (token) + ": terrains are whole numbers from 1 to 6"; return r; }
        const int n = (int) std::lround (v);
        if (n < 1 || n > numTerrains)
        { r.status = 1; r.why = quoted (token) + ": there is no terrain " + std::to_string (n) + ", terrains go from 1 to 6"; return r; }
        r.step.terrain = n - 1;
        return r;
    }

    // ---- terreni
    // Rumore a gradiente (tipo Perlin) con una tabella fissa: lo stesso terreno a ogni avvio.
    struct NoiseTable
    {
        std::array<int, 512> perm {};
        NoiseTable()
        {
            std::array<int, 256> p {};
            for (int i = 0; i < 256; ++i) p[(size_t) i] = i;
            uint32_t s = 12345u;
            for (int i = 255; i > 0; --i)
            {
                s = s * 1664525u + 1013904223u;
                const int j = (int) ((s >> 8) % (uint32_t) (i + 1));
                std::swap (p[(size_t) i], p[(size_t) j]);
            }
            for (int i = 0; i < 512; ++i) perm[(size_t) i] = p[(size_t) (i & 255)];
        }
    };
    const NoiseTable noiseTable;

    double fade5 (double t) { return t * t * t * (t * (t * 6.0 - 15.0) + 10.0); }

    double grad (int h, double x, double y)
    {
        switch (h & 7)
        {
            case 0: return  x + y;
            case 1: return -x + y;
            case 2: return  x - y;
            case 3: return -x - y;
            case 4: return  x;
            case 5: return -x;
            case 6: return  y;
            default: return -y;
        }
    }

    double gradientNoise (double x, double y)
    {
        const double fx = std::floor (x), fy = std::floor (y);
        const int xi = ((int) fx) & 255, yi = ((int) fy) & 255;
        const double xf = x - fx, yf = y - fy;
        const auto& P = noiseTable.perm;
        const int aa = P[(size_t) (P[(size_t) xi] + yi)], ab = P[(size_t) (P[(size_t) xi] + yi + 1)];
        const int ba = P[(size_t) (P[(size_t) (xi + 1)] + yi)], bb = P[(size_t) (P[(size_t) (xi + 1)] + yi + 1)];
        const double u = fade5 (xf), v = fade5 (yf);
        const double x1 = grad (aa, xf, yf) + u * (grad (ba, xf - 1.0, yf) - grad (aa, xf, yf));
        const double x2 = grad (ab, xf, yf - 1.0) + u * (grad (bb, xf - 1.0, yf - 1.0) - grad (ab, xf, yf - 1.0));
        return x1 + v * (x2 - x1);   // circa tra -1 e 1
    }

    double smooth01 (double t)
    {
        t = clampD (t, 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    double ridge (double t, double p)
    {
        return 1.0 - 2.0 * std::pow (std::abs (std::sin (t)), p);
    }
}

const char* terrainName (int index)
{
    static const char* names[numTerrains] = { "Waves", "Steps", "Ridges", "Spiral", "Noise", "Slope" };
    return index >= 0 && index < numTerrains ? names[index] : "";
}

// --------------------------------------------------------------- righe di testo

bool parseTimes (const std::string& text, TimeLine& out)
{
    TimeLine l;
    forEachToken (text, true, [&] (const std::string& token)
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
    forEachToken (text, true, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readTime (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = (r.rest ? std::string ("rest ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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

bool parseTerrains (const std::string& text, TerrainLine& out)
{
    TerrainLine l;
    forEachToken (text, true, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readTerrain (token);
        if (r.status == 0) l.steps[(size_t) l.size++] = r.step;
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeTerrains (const std::string& text)
{
    // Prima i passi validi, per sapere da quale terreno parte un "~".
    TerrainLine valid;
    parseTerrains (text, valid);
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, true, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readTerrain (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            info.ok = true;
            info.what = std::to_string (r.step.terrain + 1) + " " + terrainName (r.step.terrain);
            if (r.step.glide && valid.size > 0)
            {
                // Il terreno di prima e' quello del passo prima; per il primo passo e' l'ultimo
                // della riga, ma quando il pattern parte e' quello scelto nel menu.
                const auto& prev = valid.steps[(size_t) ((count + valid.size - 1) % valid.size)];
                if (prev.terrain == r.step.terrain) info.what += ", glides in from itself (stays the same)";
                else info.what += ", glides in from " + std::string (terrainName (prev.terrain));
                if (count == 0) info.what += "; at the start it glides from the menu terrain";
            }
            ++count;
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

// ------------------------------------------------------------------- terreni

double terrainHeight (int t, double a, double b, double shape)
{
    const double k = clampD (shape, 0.0, 1.0);
    double s = 0.0;
    switch (t)
    {
        case 0:   // Onde: somma di seni; densita' delle onde
        {
            const double w = 1.0 + 7.0 * k;
            s = 0.55 * std::sin (w * a + 0.9 * std::sin (0.5 * w * b))
              + 0.45 * std::cos (1.37 * w * b - 0.6 * w * a + 0.4);
            break;
        }
        case 1:   // Gradini: terrazze; numero di gradini da 2 a 24
        {
            const double n = std::round (2.0 + 22.0 * k);
            const double h = std::tanh (0.8 * a + 0.35 * std::sin (1.7 * b + 0.5));
            const double x = (h + 1.0) * 0.5 * n;
            const double fl = std::floor (x);
            const double fr = x - fl;
            const double q = fl + smooth01 ((fr - 0.8) / 0.2);   // gradino con lo spigolo smussato (contro l'aliasing)
            s = 2.0 * q / n - 1.0;
            break;
        }
        case 2:   // Creste: pieghe affilate; affilatura
        {
            const double p = 2.0 * (1.0 - k) + 0.12;
            s = 0.6 * ridge (2.2 * (0.8 * a + 0.6 * b), p)
              + 0.4 * ridge (3.1 * (-0.5 * a + 0.866 * b) + 0.7, p);
            break;
        }
        case 3:   // Spirale: onda che gira attorno al centro; giri per unita' di raggio
        {
            const double r = std::sqrt (a * a + b * b);
            const double phi = std::atan2 (b, a);
            const double n = 0.3 + 3.7 * k;
            s = std::sin (phi + twoPi * n * r) * (1.0 - std::exp (-(r * r) / 0.0225));
            break;
        }
        case 4:   // Rumore: superficie irregolare ma liscia e fissa; scala dei dettagli
        {
            const double f = 0.7 + 5.3 * k;
            const double n = gradientNoise (f * a + 17.3, f * b + 5.1)
                           + 0.5 * gradientNoise (2.03 * f * a + 3.7, 2.03 * f * b + 41.2)
                           + 0.25 * gradientNoise (4.11 * f * a + 23.9, 4.11 * f * b + 11.6);
            s = std::tanh (1.6 * n);
            break;
        }
        case 5:   // Piano inclinato: quasi piatto con una collina; altezza della collina
        {
            const double da = a - 0.9, db = b - 0.4;
            s = 0.12 * a + k * std::exp (-(da * da + db * db) / 0.35);
            break;
        }
        default: break;
    }
    return clampD (s, -1.0, 1.0);
}

// ------------------------------------------------------- sovracampionamento

namespace
{
    double ipow (double x, long long n)
    {
        double r = 1.0;
        while (n > 0) { if (n & 1) r *= x; x *= x; n >>= 1; }
        return r;
    }

    void transitionParams (double transition, double& k, double& q)
    {
        k = std::tan ((1.0 - transition * 2.0) * pi / 4.0);
        k *= k;
        const double kksqrt = std::pow (1.0 - k * k, 0.25);
        const double e = 0.5 * (1.0 - kksqrt) / (1.0 + kksqrt);
        const double e2 = e * e, e4 = e2 * e2;
        q = e * (1.0 + e4 * (2.0 + e4 * (15.0 + 150.0 * e4)));
    }

    double accNum (double q, int order, int c)
    {
        double acc = 0.0, term = 0.0;
        int i = 0, j = 1;
        do
        {
            term = ipow (q, (long long) i * (i + 1)) * std::sin ((i * 2 + 1) * c * pi / order) * j;
            acc += term;
            j = -j; ++i;
        } while (std::abs (term) > 1e-100 && i < 1000);
        return acc;
    }

    double accDen (double q, int order, int c)
    {
        double acc = 0.0, term = 0.0;
        int i = 1, j = -1;
        do
        {
            term = ipow (q, (long long) i * i) * std::cos (i * 2 * c * pi / order) * j;
            acc += term;
            j = -j; ++i;
        } while (std::abs (term) > 1e-100 && i < 1000);
        return acc;
    }
}

std::vector<double> designHalfband (double attenuationDb, double transition)
{
    double k = 0.0, q = 0.0;
    transitionParams (transition, k, q);
    const double attnP2 = std::pow (10.0, -attenuationDb / 10.0);
    const double aa = attnP2 / (1.0 - attnP2);
    int order = (int) std::ceil (std::log (aa * aa / 16.0) / std::log (q));
    if (order % 2 == 0) ++order;
    if (order < 3) order = 3;
    const int n = (order - 1) / 2;
    std::vector<double> c ((size_t) n);
    for (int i = 0; i < n; ++i)
    {
        const int idx = i + 1;
        const double num = accNum (q, order, idx) * std::pow (q, 0.25);
        const double den = accDen (q, order, idx) + 0.5;
        const double ww = num / den;
        const double wwsq = ww * ww;
        const double x = std::sqrt ((1.0 - wwsq * k) * (1.0 - wwsq / k)) / (1.0 + wwsq);
        c[(size_t) i] = (1.0 - x) / (1.0 + x);
    }
    return c;
}

void Upsampler2x::setCoefs (const std::vector<double>& c)
{
    coefs = c;
    x1.assign (c.size(), 0.0);
    y1.assign (c.size(), 0.0);
}

void Upsampler2x::reset()
{
    std::fill (x1.begin(), x1.end(), 0.0);
    std::fill (y1.begin(), y1.end(), 0.0);
}

void Upsampler2x::process (double in, double& out0, double& out1)
{
    double even = in, odd = in;
    const size_t n = coefs.size();
    for (size_t i = 0; i < n; i += 2)
    {
        const double t0 = (even - y1[i]) * coefs[i] + x1[i];
        x1[i] = even; y1[i] = t0; even = t0;
        if (i + 1 < n)
        {
            const double t1 = (odd - y1[i + 1]) * coefs[i + 1] + x1[i + 1];
            x1[i + 1] = odd; y1[i + 1] = t1; odd = t1;
        }
    }
    out0 = even;
    out1 = odd;
}

void Downsampler2x::setCoefs (const std::vector<double>& c)
{
    coefs = c;
    x1.assign (c.size(), 0.0);
    y1.assign (c.size(), 0.0);
}

void Downsampler2x::reset()
{
    std::fill (x1.begin(), x1.end(), 0.0);
    std::fill (y1.begin(), y1.end(), 0.0);
}

double Downsampler2x::process (double in0, double in1)
{
    double s0 = in1, s1 = in0;
    const size_t n = coefs.size();
    for (size_t i = 0; i < n; i += 2)
    {
        const double t0 = (s0 - y1[i]) * coefs[i] + x1[i];
        x1[i] = s0; y1[i] = t0; s0 = t0;
        if (i + 1 < n)
        {
            const double t1 = (s1 - y1[i + 1]) * coefs[i + 1] + x1[i + 1];
            x1[i + 1] = s1; y1[i + 1] = t1; s1 = t1;
        }
    }
    return 0.5 * (s0 + s1);
}

namespace
{
    // Coefficienti per stadio, con 100 dB di attenuazione. La banda di transizione (tb) e'
    // larga tb, centrata a un quarto della frequenza piu' alta: banda passante fino a
    // 0,25 - tb/2, banda attenuata da 0,25 + tb/2.
    // - stadio 0 (tra 1x e 2x), tb 0,04: passa fino a 0,23 della frequenza doppia (22 kHz a
    //   48 kHz) e attenua da 0,27, quindi quello che si ripiega cade sopra i 20 kHz;
    // - stadio 1 (tra 2x e 4x), tb 0,25, e stadio 2 (tra 4x e 8x), tb 0,35: devono lasciar
    //   passare solo fino a 20 kHz e togliere quello che si ripiegherebbe sotto i 20 kHz,
    //   quindi bastano bande di transizione molto piu' larghe e pochi coefficienti.
    const std::vector<double>& stageCoefs (int stage)
    {
        static const std::vector<double> c0 = designHalfband (100.0, 0.04);
        static const std::vector<double> c1 = designHalfband (100.0, 0.25);
        static const std::vector<double> c2 = designHalfband (100.0, 0.35);
        return stage == 0 ? c0 : (stage == 1 ? c1 : c2);
    }
}

void Oversampler::setup (int st)
{
    stages = std::max (1, std::min (maxStages, st));
    for (int s = 0; s < maxStages; ++s)
    {
        ups[(size_t) s].setCoefs (stageCoefs (s));
        downs[(size_t) s].setCoefs (stageCoefs (s));
    }
}

void Oversampler::reset()
{
    for (auto& u : ups) u.reset();
    for (auto& d : downs) d.reset();
}

void Oversampler::up (double in, double* out)
{
    // stadio 0: 1 -> 2, stadio 1: 2 -> 4, stadio 2: 4 -> 8
    tmpA[0] = in;
    int n = 1;
    for (int s = 0; s < stages; ++s)
    {
        double* dst = (s == stages - 1) ? out : tmpB.data();
        for (int i = 0; i < n; ++i)
            ups[(size_t) s].process (tmpA[(size_t) i], dst[2 * i], dst[2 * i + 1]);
        n *= 2;
        if (s != stages - 1)
            for (int i = 0; i < n; ++i) tmpA[(size_t) i] = tmpB[(size_t) i];
    }
}

double Oversampler::down (const double* in)
{
    int n = factor();
    for (int i = 0; i < n; ++i) tmpA[(size_t) i] = in[i];
    for (int s = stages - 1; s >= 0; --s)
    {
        n /= 2;
        for (int i = 0; i < n; ++i)
            tmpB[(size_t) i] = downs[(size_t) s].process (tmpA[(size_t) (2 * i)], tmpA[(size_t) (2 * i + 1)]);
        for (int i = 0; i < n; ++i) tmpA[(size_t) i] = tmpB[(size_t) i];
    }
    return tmpA[0];
}

double Oversampler::phaseDelay (int st, double freqOverSr)
{
    Oversampler o;
    o.setup (st);
    const int len = 4096;
    std::complex<double> acc (0.0, 0.0);
    std::array<double, 8> buf {};
    for (int n = 0; n < len; ++n)
    {
        o.up (n == 0 ? 1.0 : 0.0, buf.data());
        const double h = o.down (buf.data());
        acc += h * std::polar (1.0, -twoPi * freqOverSr * n);
    }
    const double phase = std::arg (acc);
    return -phase / (twoPi * freqOverSr);
}

// ------------------------------------------------------------------- Engine

Engine::Engine()
{
    for (auto& v : viewW) v.store (0.0f);
    prepare (48000.0, 2);
}

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    for (int s = 1; s <= Oversampler::maxStages; ++s)
        latencyTable[(size_t) s] = std::max (0, (int) std::lround (Oversampler::phaseDelay (s, 1000.0 / sr)));
    const int need = (int) std::ceil ((maxDelayMs + 1.0) * 0.001 * sr * 8.0) + 16;
    int c = 1;
    while (c < need) c <<= 1;
    delayMask = c - 1;
    for (auto& b : delayBuf) b.assign ((size_t) c, 0.0);
    for (auto& b : dryBuf) b.assign (64, 0.0);
    limT = std::exp (limThreshDb * ln10over20);
    limRel = 1.0 - std::exp (-1.0 / (limReleaseS * sr));
    stepStarts.reserve (256);
    reset();
}

int Engine::latencyFor (int qualityStages) const
{
    return latencyTable[(size_t) std::max (1, std::min (Oversampler::maxStages, qualityStages))];
}

void Engine::reset()
{
    for (int c = 0; c < maxChannels; ++c)
    {
        overX[(size_t) c].setup (stagesNow);
        overF[(size_t) c].setup (stagesNow);
        std::fill (delayBuf[(size_t) c].begin(), delayBuf[(size_t) c].end(), 0.0);
        std::fill (dryBuf[(size_t) c].begin(), dryBuf[(size_t) c].end(), 0.0);
    }
    latency = latencyFor (stagesNow);
    delayPos = 0; dryPos = 0;
    env.fill (0.0); envPrev.fill (0.0); dcX.fill (0.0); dcY.fill (0.0);
    smoothInit = false;
    weights.fill (0.0); fadeFrom.fill (0.0);
    weights[0] = 1.0;
    fadeLeft = 0.0; fadeLen = 1.0;
    restGate = -1.0; effectGate = -1.0;   // al primo campione prendono subito il loro valore
    lastTerrainParam = -1; lastTargetValid = false;
    powIn = powOut = 0.0; compGain = 1.0;
    limG = 1.0; limMinG = 1.0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    wasPatternOn = false;
    curTerrain = -1;
    trailCounter = 0;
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

int Engine::copyTrail (float* u, float* v, int maxPoints) const
{
    const int w = trailWrite.load (std::memory_order_acquire);
    const int n = std::min (maxPoints, trailSize);
    for (int i = 0; i < n; ++i)
    {
        const int idx = ((w - n + i) % trailSize + trailSize) % trailSize;
        u[i] = trailU[(size_t) idx];
        v[i] = trailV[(size_t) idx];
    }
    return n;
}

void Engine::startWeightFade (double fadeSmp)
{
    fadeFrom = weights;
    fadeLen = std::max (1.0, fadeSmp);
    fadeLeft = fadeLen;
}

void Engine::computeTargets (double q, std::array<double, numTerrains>& target, double& restTarget) const
{
    target.fill (0.0);
    restTarget = 1.0;
    if (times.steps[(size_t) curTime].rest || terrains.size <= 0)
    {
        target = lastTarget;   // in pausa il terreno resta quello di prima, ma tace
        restTarget = 0.0;
        return;
    }
    int64_t ti = curNonRest % terrains.size;
    if (ti < 0) ti += terrains.size;
    const auto& st = terrains.steps[(size_t) ti];
    if (st.glide)
    {
        // Come in Nastro: "N~" arriva a N scivolando per tutto il passo, partendo da come
        // era finito il passo prima. Dopo una pausa si parte dal suono pulito.
        const double a = clampD ((q - stepStartQ) / std::max (1e-12, stepLenQ), 0.0, 1.0);
        if (glideFromClean)
        {
            target[(size_t) st.terrain] = 1.0;
            restTarget = a;
        }
        else
        {
            for (int i = 0; i < numTerrains; ++i) target[(size_t) i] = (1.0 - a) * glideFrom[(size_t) i];
            target[(size_t) st.terrain] += a;
        }
    }
    else
        target[(size_t) st.terrain] = 1.0;
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    stepStarts.clear();
    numChannels = std::max (1, std::min (numChannels, channels));

    // ---- qualita': cambia la catena di sovracampionamento (e la latenza)
    const int wantStages = std::max (1, std::min (Oversampler::maxStages, p.qualityStages));
    if (wantStages != stagesNow)
    {
        stagesNow = wantStages;
        for (int c = 0; c < maxChannels; ++c)
        {
            overX[(size_t) c].setup (stagesNow);
            overF[(size_t) c].setup (stagesNow);
            std::fill (delayBuf[(size_t) c].begin(), delayBuf[(size_t) c].end(), 0.0);
        }
        latency = latencyFor (stagesNow);
    }
    const int K = 1 << stagesNow;
    const double osr = sr * K;

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);
    const double fadeSmp = std::max (0.0, p.fadeMs) * 0.001 * sr;
    const double runFadeSmp = std::max (fadeSmp, 0.005 * sr);
    const double menuFadeSmp = std::max (fadeSmp, 0.005 * sr);

    // ---- obiettivi dei parametri levigati
    const double tDepth = clampD (p.depth, 0.0, 1.0);
    const double tWalk = std::exp (clampD (p.walkDb, -24.0, 24.0) * ln10over20);
    const double tMix = clampD (p.mix, 0.0, 1.0);
    const double tVol = std::exp (clampD (p.volumeDb, -60.0, 24.0) * ln10over20);
    const double tDelay = clampD (p.delayMs, minDelayMs, maxDelayMs);
    const double tRot = clampD (p.rotationDeg, -180.0, 180.0) * pi / 180.0;
    const double tSpread = clampD (p.spreadDeg, 0.0, 90.0) * pi / 180.0;
    const double tShiftX = clampD (p.shiftX, -1.0, 1.0) * shiftScale;
    const double tShiftY = clampD (p.shiftY, -1.0, 1.0) * shiftScale;
    if (! smoothInit)
    {
        sDepth = tDepth; sWalk = tWalk; sMix = tMix; sVol = tVol; sDelay = tDelay;
        sRot = tRot; sSpread = tSpread; sShiftX = tShiftX; sShiftY = tShiftY;
        for (int i = 0; i < numTerrains; ++i) sShape[(size_t) i] = clampD (p.shape[(size_t) i], 0.0, 1.0);
        smoothInit = true;
    }
    const double aS = 1.0 - std::exp (-1.0 / (0.02 * sr));    // 20 ms
    const double aD = 1.0 - std::exp (-1.0 / (0.05 * sr));    // 50 ms per il ritardo
    const double envA = 1.0 - std::exp (-1.0 / (0.005 * sr));
    const double envR = 1.0 - std::exp (-1.0 / (0.15 * sr));
    const double dcR = std::exp (-twoPi * 10.0 / sr);
    const double powA = 1.0 - std::exp (-1.0 / (0.3 * sr));   // potenze per la compensazione
    const double gainA = 1.0 - std::exp (-1.0 / (0.25 * sr));
    const double powFloor = 1.0e-6;                           // circa -60 dBFS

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
        curNonRest = (int64_t) cyc * nonRestPerCycle + nonRestBefore[(size_t) i];
        stepStartQ = (p.refStart ? originQ : 0.0) + cyc * cycleQ + acc;
        stepLenQ = times.steps[(size_t) i].len16 / 4.0;
    };

    const int terrainParam = std::max (0, std::min (numTerrains - 1, p.terrain));
    const bool stereoCoords = p.stereo == StereoMode::coordinates && numChannels == 2;

    std::array<double, 8> xu[maxChannels], yu[maxChannels], fu;
    std::array<double, numTerrains> target {};

    for (int n = 0; n < numSamples; ++n)
    {
        double x[maxChannels] = {};
        for (int c = 0; c < numChannels; ++c)
            x[c] = std::isfinite (io[c][n]) ? (double) io[c][n] : 0.0;

        // ---- pattern
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            stepValid = false;
        }
        const bool patternOn = running && p.pattern && times.size > 0 && terrains.size > 0;
        double restTarget = 1.0;
        bool discontinuity = false;
        double discFade = fadeSmp;
        if (patternOn)
        {
            // Da dove parte un "~": dai terreni con cui finisce il passo che si lascia.
            // Quando il pattern parte (o riparte con Avvio) e' il terreno scelto nel menu.
            auto captureGlideStart = [&] (bool fromRest)
            {
                if (lastTargetValid) glideFrom = lastTarget;
                else { glideFrom.fill (0.0); glideFrom[(size_t) terrainParam] = 1.0; }
                glideFromClean = fromRest;
            };
            if (! stepValid)
            {
                locate (q);
                captureGlideStart (false);
                stepValid = true;
                discontinuity = true;
                discFade = wasPatternOn ? fadeSmp : menuFadeSmp;
                if (q - stepStartQ < dq * 0.5 && stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
            }
            else
            {
                int guard = 0;
                bool leftRest = false;
                while (q + 1e-9 >= stepStartQ + stepLenQ && guard++ < 64)
                {
                    leftRest = times.steps[(size_t) curTime].rest;
                    if (! leftRest) ++curNonRest;
                    stepStartQ += stepLenQ;
                    curTime = (curTime + 1) % times.size;
                    stepLenQ = times.steps[(size_t) curTime].len16 / 4.0;
                    discontinuity = true;
                    if (stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
                }
                if (discontinuity)
                {
                    captureGlideStart (leftRest);
                    // Un passo che non e' una pausa finisce sempre sul suo terreno, anche se ci
                    // arrivava scivolando: si riparte esattamente da li'.
                    if (! leftRest && terrains.size > 0)
                    {
                        int64_t pi = (curNonRest - 1) % terrains.size;
                        if (pi < 0) pi += terrains.size;
                        glideFrom.fill (0.0);
                        glideFrom[(size_t) terrains.steps[(size_t) pi].terrain] = 1.0;
                    }
                }
            }
            computeTargets (q, target, restTarget);
            int64_t ti = terrains.size > 0 ? curNonRest % terrains.size : 0;
            if (ti < 0) ti += terrains.size;
            curTerrain = (int) ti;
        }
        else
        {
            if (wasPatternOn) { stepValid = false; discontinuity = true; discFade = menuFadeSmp; }
            target.fill (0.0);
            target[(size_t) terrainParam] = 1.0;
            if (terrainParam != lastTerrainParam)
            {
                if (lastTerrainParam >= 0) { discontinuity = true; discFade = menuFadeSmp; }
                lastTerrainParam = terrainParam;
            }
        }
        if (! lastTargetValid) { weights = target; lastTargetValid = true; }
        else if (discontinuity) startWeightFade (discFade);
        if (! times.steps[(size_t) curTime].rest || ! patternOn) lastTarget = target;
        wasPatternOn = patternOn;

        if (fadeLeft > 0.0)
        {
            fadeLeft -= 1.0;
            const double cfd = 1.0 - std::max (0.0, fadeLeft) / fadeLen;
            for (int i = 0; i < numTerrains; ++i)
                weights[(size_t) i] = fadeFrom[(size_t) i] + cfd * (target[(size_t) i] - fadeFrom[(size_t) i]);
        }
        else
            weights = target;

        // pausa e Avvio
        {
            const double st = fadeSmp < 1.0 ? 1.0 : 1.0 / fadeSmp;
            if (restGate < 0.0) restGate = restTarget;
            if (effectGate < 0.0) effectGate = running ? 1.0 : 0.0;
            restGate = restTarget > restGate ? std::min (restTarget, restGate + st) : std::max (restTarget, restGate - st);
            const double eTarget = running ? 1.0 : 0.0;
            const double se = 1.0 / std::max (1.0, runFadeSmp);
            effectGate = eTarget > effectGate ? std::min (eTarget, effectGate + se) : std::max (eTarget, effectGate - se);
        }

        // ---- parametri levigati
        sDepth += (tDepth - sDepth) * aS;
        sWalk  += (tWalk - sWalk) * aS;
        sMix   += (tMix - sMix) * aS;
        sVol   += (tVol - sVol) * aS;
        sDelay += (tDelay - sDelay) * aD;
        sRot   += (tRot - sRot) * aS;
        sSpread += (tSpread - sSpread) * aS;
        sShiftX += (tShiftX - sShiftX) * aS;
        sShiftY += (tShiftY - sShiftY) * aS;
        for (int i = 0; i < numTerrains; ++i)
            sShape[(size_t) i] += (clampD (p.shape[(size_t) i], 0.0, 1.0) - sShape[(size_t) i]) * aS;

        // altezza del terreno sotto il centro (il centro ruotato resta il centro)
        double sOrigin = 0.0;
        for (int i = 0; i < numTerrains; ++i)
            if (weights[(size_t) i] > 1e-9)
                sOrigin += weights[(size_t) i] * terrainHeight (i, -sShiftX, -sShiftY, sShape[(size_t) i]);

        // ---- su: segnale sovracampionato e ritardo per la seconda coordinata
        const double dSmp = std::max (2.0, sDelay * 0.001 * osr);
        for (int c = 0; c < numChannels; ++c)
        {
            overX[(size_t) c].up (x[c], xu[c].data());
            envPrev[(size_t) c] = env[(size_t) c];
            const double ax = std::abs (x[c]);
            env[(size_t) c] += (ax - env[(size_t) c]) * (ax > env[(size_t) c] ? envA : envR);
        }
        for (int k = 0; k < K; ++k)
        {
            const int64_t pos = delayPos + k;
            for (int c = 0; c < numChannels; ++c)
                delayBuf[(size_t) c][(size_t) (pos & delayMask)] = xu[c][(size_t) k];
            for (int c = 0; c < numChannels; ++c)
            {
                if (p.ySource == YSource::envelope)
                {
                    const double fr = (k + 1.0) / K;
                    yu[c][(size_t) k] = envPrev[(size_t) c] + fr * (env[(size_t) c] - envPrev[(size_t) c]);
                }
                else
                {
                    const double rp = (double) pos - dSmp;
                    const double fl = std::floor (rp);
                    const double f = rp - fl;
                    const int64_t i0 = (int64_t) fl;
                    const auto& b = delayBuf[(size_t) c];
                    const double xm1 = b[(size_t) ((i0 - 1) & delayMask)], x0 = b[(size_t) (i0 & delayMask)];
                    const double x1 = b[(size_t) ((i0 + 1) & delayMask)], x2 = b[(size_t) ((i0 + 2) & delayMask)];
                    const double c1 = 0.5 * (x1 - xm1);
                    const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
                    const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
                    yu[c][(size_t) k] = ((c3 * f + c2) * f + c1) * f + x0;
                }
            }
        }
        delayPos += K;

        // ---- forma, sovracampionata, e ritorno giu'
        const double gw = walkScale * sWalk;
        double formDown[maxChannels] = {};
        double coordsDown = 0.0;
        bool coordsDone = false;
        float trailPu = 0.0f, trailPv = 0.0f;
        for (int c = 0; c < numChannels; ++c)
        {
            const double theta = sRot + (numChannels == 2 ? (c == 0 ? -0.5 : 0.5) * sSpread : 0.0);
            const double ct = std::cos (theta), sn = std::sin (theta);
            const auto& xs = stereoCoords ? xu[0] : xu[c];
            const auto& ys = stereoCoords ? xu[1] : yu[c];
            if (stereoCoords && coordsDone && sSpread < 1e-9)
            {
                // stessa rotazione: la forma e' la stessa per i due canali
                formDown[c] = coordsDown;
                continue;
            }
            for (int k = 0; k < K; ++k)
            {
                const double u = gw * xs[(size_t) k], v = gw * ys[(size_t) k];
                const double r2 = u * u + v * v;
                double val = 0.0;
                if (r2 > 1e-24)
                {
                    const double a = ct * u - sn * v - sShiftX;
                    const double b = sn * u + ct * v - sShiftY;
                    double s = 0.0;
                    for (int i = 0; i < numTerrains; ++i)
                        if (weights[(size_t) i] > 1e-9)
                            s += weights[(size_t) i] * terrainHeight (i, a, b, sShape[(size_t) i]);
                    val = centreWindow (r2) * (s - sOrigin);
                }
                fu[(size_t) k] = val;
                if (c == 0 && k == K - 1) { trailPu = (float) u; trailPv = (float) v; }
            }
            formDown[c] = overF[(size_t) c].down (fu.data());
            if (stereoCoords && ! coordsDone)
            {
                coordsDown = formDown[c];
                coordsDone = true;
                if (sSpread < 1e-9)
                    overF[1].down (fu.data());   // tiene allineato lo stato del secondo canale
            }
        }

        // ---- scia per il disegno
        if (++trailCounter >= trailDecim)
        {
            trailCounter = 0;
            const int w = trailWrite.load (std::memory_order_relaxed);
            trailU[(size_t) w] = trailPu;
            trailV[(size_t) w] = trailPv;
            trailWrite.store ((w + 1) % trailSize, std::memory_order_release);
        }

        // ---- uscita
        double y[maxChannels] = {};
        double pIn = 0.0, pOut = 0.0;
        double xD[maxChannels] = {};
        for (int c = 0; c < numChannels; ++c)
        {
            auto& db = dryBuf[(size_t) c];
            db[(size_t) dryPos] = x[c];
            xD[c] = db[(size_t) ((dryPos - latency) & 63)];

            // componente continua tolta dalla forma
            const double fIn = formDown[c];
            const double fdc = fIn - dcX[(size_t) c] + dcR * dcY[(size_t) c];
            dcX[(size_t) c] = fIn;
            dcY[(size_t) c] = std::isfinite (fdc) ? fdc : 0.0;

            const double wet = sWalk * xD[c] + sDepth * formAmp * restGate * dcY[(size_t) c];
            y[c] = xD[c] + sMix * (wet - xD[c]);
            pIn += xD[c] * xD[c];
            pOut += y[c] * y[c];
        }
        dryPos = (dryPos + 1) & 63;

        // ---- compensazione: riporta l'uscita al volume dell'ingresso, lentamente
        powIn += (pIn - powIn) * powA;
        powOut += (pOut - powOut) * powA;
        {
            double gTarget = 1.0;
            if (p.compensate)
            {
                if (powIn > powFloor && powOut > 1e-12) gTarget = clampD (std::sqrt (powIn / powOut), 0.0625, 4.0);
                else gTarget = compGain;   // nei silenzi il guadagno resta fermo: niente pompaggi
            }
            compGain += (gTarget - compGain) * gainA;
        }

        double peak = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            double v = (1.0 - effectGate) * xD[c] + effectGate * compGain * y[c];
            v *= sVol;
            if (! std::isfinite (v)) v = 0.0;
            y[c] = v;
            peak = std::max (peak, std::abs (v));
        }

        // Limitatore di sicurezza: attacco istantaneo, rilascio di 100 ms, canali collegati.
        // Sotto la soglia (-1 dBFS) il guadagno resta 1 e il suono non cambia.
        const double lt = peak > limT ? limT / peak : 1.0;
        if (lt < limG) limG = lt;
        else limG += (lt - limG) * limRel;
        limMinG = std::min (limMinG, limG);
        for (int c = 0; c < numChannels; ++c)
        {
            double v = y[c] * limG;
            v = std::max (-1.0, std::min (1.0, v));   // ultima protezione: mai sopra 0 dBFS
            io[c][n] = (float) v;
        }

        if (n == numSamples - 1)
        {
            viewFrac.store (patternOn ? (float) clampD ((q - stepStartQ) / std::max (1e-9, stepLenQ), 0.0, 1.0) : 0.0f,
                            std::memory_order_relaxed);
            for (int i = 0; i < numTerrains; ++i) viewW[(size_t) i].store ((float) weights[(size_t) i], std::memory_order_relaxed);
            viewGateV.store ((float) (restGate * effectGate), std::memory_order_relaxed);
        }
    }

    clockQ += numSamples * dq;
    const bool on = running && p.pattern && times.size > 0 && terrains.size > 0;
    viewStepIdx.store (on ? curTime : -1, std::memory_order_relaxed);
    const bool restNow = times.size > 0 && times.steps[(size_t) curTime].rest;
    viewTerrainIdx.store (on && ! restNow ? curTerrain : -1, std::memory_order_relaxed);
}

} // namespace terreno
