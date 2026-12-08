// Nastro: motore. Vedi Engine.h.

#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace nastro
{

namespace
{
    constexpr double pi = 3.141592653589793;
    constexpr double kaiserBeta = 9.0;
    constexpr double fastCutoff = 0.9;    // taglio del filtro veloce, in frazioni di Nyquist/velocita'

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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) goes in the speeds row, for example 1r"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) goes in the speeds row, for example 0~"; break; }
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

    // ---- riga delle velocita'
    struct SpeedToken { int status = 0; Speed speed; bool clipped = false; std::string why; };

    SpeedToken readSpeed (const std::string& token)
    {
        SpeedToken r;
        std::string s = lower (token);
        auto setFlag = [&] (bool& flag, char c) -> bool
        {
            if (flag) { r.status = 1; r.why = quoted (token) + ": " + std::string (1, c) + " repeated, once is enough"; return false; }
            flag = true;
            return true;
        };
        if (! s.empty() && s.front() == '~') { if (! setFlag (r.speed.glide, '~')) return r; s.erase (0, 1); }
        while (! s.empty() && (s.back() == '~' || s.back() == 'r'))
        {
            const char c = s.back();
            if (! setFlag (c == '~' ? r.speed.glide : r.speed.reverse, c)) return r;
            s.pop_back();
        }
        if (s.empty()) { r.status = 1; r.why = quoted (token) + ": speed number missing, for example 1 or 0.5"; return r; }
        double v = 0.0;
        if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": not a speed, write a number from 0 to 4 such as 1, 0.5 or 2";
            for (char c : s)
            {
                if (c == 's') { r.why = quoted (token) + ": s (tape stopped) goes in the times row, here write 0 to stop"; break; }
                if (c == 't') { r.why = quoted (token) + ": t (triplet) goes in the times row"; break; }
                if (c == '~' || c == 'r') { r.why = quoted (token) + ": r and ~ go after the number, for example 1r or 0~"; break; }
                if (std::isalpha ((unsigned char) c)) { r.why = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, use r or ~"; break; }
            }
            return r;
        }
        if (v < 0.0) { r.status = 1; r.why = quoted (token) + ": speeds go from 0 to 4; to go in reverse use r, for example 1r"; return r; }
        if (v > maxSpeed) { v = maxSpeed; r.clipped = true; }
        r.speed.value = v;
        return r;
    }

    double hermite (double xm1, double x0, double x1, double x2, double f)
    {
        const double c1 = 0.5 * (x1 - xm1);
        const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1e-14 * sum) break;
        }
        return sum;
    }

    // Ampiezza del nastro quasi fermo: a velocita' zero non esce suono (niente continua).
    double tapeAmp (double speedAbs)
    {
        const double a = clampD (speedAbs / 0.08, 0.0, 1.0);
        return a * a * (3.0 - 2.0 * a);
    }
}

// --------------------------------------------------------------- funzioni pubbliche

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
            info.what = (r.rest ? std::string ("tape stopped ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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

bool parseSpeeds (const std::string& text, SpeedLine& out)
{
    SpeedLine l;
    forEachToken (text, false, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readSpeed (token);
        if (r.status == 0) l.steps[(size_t) l.size++] = r.speed;
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::string formatSpeed (double v) { return fmtNum (v, 3); }

std::vector<TokenInfo> describeSpeeds (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, false, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readSpeed (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            const double v = r.speed.value;
            std::string w = r.speed.glide ? "glides to " : "";
            w += formatSpeed (v);
            if (v < 1e-9) w += " (stopped)";
            else if (std::abs (v - 1.0) < 1e-9) w += " (normal)";
            else
            {
                const double st = 12.0 * std::log2 (v);
                const double rs = std::round (st);
                std::string stText = std::abs (st - rs) < 0.05 ? fmtNum (rs, 0) : fmtNum (st, 1);
                if (st > 0) stText = "+" + stText;
                if (std::abs (v - 0.5) < 1e-9) w += " (an octave down)";
                else if (std::abs (v - 2.0) < 1e-9) w += " (an octave up)";
                else if (std::abs (v - 0.25) < 1e-9) w += " (two octaves down)";
                else if (std::abs (v - 4.0) < 1e-9) w += " (two octaves up)";
                else w += " (" + stText + " semitones)";
            }
            if (r.speed.reverse) w += ", reversed";
            if (r.clipped) w += " (limited to 4)";
            info.what = w;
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

Engine::Engine()
{
    sincTable.resize ((size_t) sincRes * sincZeros + 2);
    const double i0b = besselI0 (kaiserBeta);
    for (size_t i = 0; i < sincTable.size(); ++i)
    {
        // h(u), u = distanza in campioni d'uscita (0..sincZeros): sinc con taglio fastCutoff per Kaiser
        const double u = std::min ((double) sincZeros, (double) i / (double) sincRes);
        const double w = u / (double) sincZeros;
        const double win = besselI0 (kaiserBeta * std::sqrt (std::max (0.0, 1.0 - w * w))) / i0b;
        const double x = pi * fastCutoff * u;
        sincTable[i] = (float) ((std::abs (x) < 1e-12 ? 1.0 : std::sin (x) / x) * win);
    }
    prepare (48000.0, 2);
}

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    const int need = (int) std::ceil (maxLagSec * sr) + 1024;
    int c = 1;
    while (c < need) c <<= 1;
    capacity = c;
    mask = c - 1;
    for (auto& b : buf) b.assign ((size_t) capacity, 0.0f);
    stepStarts.reserve (256);
    weights.assign ((size_t) (2 * sincZeros * (int) maxSpeed + 4), 0.0);
    reset();
}

void Engine::reset()
{
    for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
    now = 0;
    for (auto& r : readers) r = Reader();
    lastSpeed = 1.0;
    dryGain = 1.0; dryStep = 0.0; dryTarget = 1.0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    wasPatternOn = false;
    curSpeed = -1;
    dbgPos = 0.0; dbgNow = 0; dbgMaxAhead = -1e18; dbgSpeed = 1.0;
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

double Engine::speedAt (const Reader& r, double t) const
{
    if (r.G > 0.0 && t < r.G) return r.sFrom + (r.sTo - r.sFrom) * (t / r.G);
    return r.sTo;
}

double Engine::integralAt (const Reader& r, double t) const
{
    if (r.G > 0.0)
    {
        if (t <= r.G) return r.sFrom * t + (r.sTo - r.sFrom) * t * t / (2.0 * r.G);
        return r.sFrom * r.G + (r.sTo - r.sFrom) * r.G * 0.5 + r.sTo * (t - r.G);
    }
    return r.sTo * t;
}

void Engine::fadeOutReaders (double fadeSmp)
{
    for (auto& r : readers)
    {
        if (! r.active) continue;
        if (fadeSmp < 1.0) { r.active = false; continue; }
        r.gainTarget = 0.0;
        r.gainStep = std::max (r.gain, 1e-6) / fadeSmp;
    }
}

void Engine::startReader (double sFrom, const Speed& target, double L, double glideFrac, double glideMinSmp,
                          bool antialias, double fadeSmp)
{
    fadeOutReaders (fadeSmp);
    Reader* r = nullptr;
    for (auto& c : readers) if (! c.active) { r = &c; break; }
    if (r == nullptr)
    {
        // tutti in dissolvenza: si prende quello piu' basso
        r = &readers[0];
        for (auto& c : readers) if (c.gain < r->gain) r = &c;
    }
    *r = Reader();
    r->active = true;
    r->S = (double) now;
    r->L = std::max (1.0, L);
    r->sTo = target.value * (target.reverse ? -1.0 : 1.0);
    if (target.glide && std::abs (sFrom - r->sTo) > 1e-12)
    {
        r->sFrom = sFrom;
        r->G = std::min (r->L, std::max (glideFrac * r->L, glideMinSmp));
    }
    else { r->sFrom = r->sTo; r->G = 0.0; }

    // punto d'inizio: la lettura non supera mai il presente e lo tocca nel punto piu' avanzato
    // del passo. f(t) = I(t) - t; il massimo e' agli estremi, alla fine della scivolata o dove
    // la velocita' passa per 1.
    auto f = [&] (double t) { return integralAt (*r, t) - t; };
    double lag0 = std::max (0.0, f (r->L));
    if (r->G > 0.0)
    {
        lag0 = std::max (lag0, f (r->G));
        const double ds = r->sTo - r->sFrom;
        if (std::abs (ds) > 1e-12)
        {
            const double tStar = (1.0 - r->sFrom) / ds * r->G;
            if (tStar > 0.0 && tStar < r->G) lag0 = std::max (lag0, f (tStar));
        }
    }
    const double maxAbs = std::max (std::abs (r->sFrom), std::abs (r->sTo));
    r->fast = antialias && maxAbs > 1.0 + 1e-9;
    if (r->fast) lag0 += sincZeros * maxAbs + 2.0;
    const double lagCap = (double) capacity - (sincZeros * maxSpeed + 64.0);
    lag0 = std::min (lag0, lagCap);
    r->P0 = r->S - lag0;
    if (fadeSmp < 1.0) { r->gain = 1.0; r->gainTarget = 1.0; r->gainStep = 0.0; }
    else { r->gain = 0.0; r->gainTarget = 1.0; r->gainStep = 1.0 / fadeSmp; }
}

void Engine::readFrame (double pos, double speedAbs, bool fast, int64_t present, int nch, double amp, double* out) const
{
    const double fl = std::floor (pos);
    const int64_t i = (int64_t) fl;
    const double fr = pos - fl;
    if (! fast)
    {
        for (int c = 0; c < nch; ++c)
        {
            const auto& b = buf[(size_t) c];
            auto at = [&] (int64_t k) { return (double) b[(size_t) (k & mask)]; };
            double v;
            if (fr < 1e-9 || i >= present) v = at (std::min (i, present));
            else if (i + 2 <= present) v = hermite (at (i - 1), at (i), at (i + 1), at (i + 2), fr);
            else v = at (i) + (at (i + 1) - at (i)) * fr;   // ultimo campione prima del presente
            out[c] += amp * v;
        }
        const double ahead = fr < 1e-9 || i >= present ? (double) (std::min (i, present) - present)
                           : (double) (std::min (i + 2, present) - present);
        dbgMaxAhead = std::max (dbgMaxAhead, ahead);
        return;
    }
    // lettura veloce: sinc a banda limitata, taglio a Nyquist / velocita', pesi comuni ai canali
    const double R = std::max (1.0, speedAbs);
    const double W = sincZeros * R;
    const int64_t k0 = (int64_t) std::ceil (pos - W);
    int64_t k1 = (int64_t) std::floor (pos + W);
    if (k1 > present) k1 = present;
    dbgMaxAhead = std::max (dbgMaxAhead, (double) (k1 - present));
    const int n = (int) std::min<int64_t> ((int64_t) weights.size(), std::max<int64_t> (0, k1 - k0 + 1));
    const double scale = (double) sincRes / R;
    const int last = sincRes * sincZeros;
    double wsum = 0.0;
    for (int j = 0; j < n; ++j)
    {
        const double u = std::abs (pos - (double) (k0 + j)) * scale;
        const int ui = (int) u;
        double h = 0.0;
        if (ui < last)
        {
            const double wf = u - ui;
            h = sincTable[(size_t) ui] + (sincTable[(size_t) ui + 1] - sincTable[(size_t) ui]) * wf;
        }
        weights[(size_t) j] = h;
        wsum += h;
    }
    if (wsum < 1e-9) return;
    const double g = amp / wsum;
    for (int c = 0; c < nch; ++c)
    {
        const auto& b = buf[(size_t) c];
        double acc = 0.0;
        for (int j = 0; j < n; ++j) acc += weights[(size_t) j] * (double) b[(size_t) ((k0 + j) & mask)];
        out[c] += g * acc;
    }
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    stepStarts.clear();
    numChannels = std::max (1, std::min (numChannels, channels));

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);
    const double fadeSmp = std::max (0.0, p.fadeMs) * 0.001 * sr;
    const double runFadeSmp = std::max (fadeSmp, 0.005 * sr);
    const double glideMinSmp = std::max (0.0, p.glideMinMs) * 0.001 * sr;
    const double glideFrac = clampD (p.glide, 0.01, 1.0);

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
    double stepFade = fadeSmp;   // all'accensione del pattern la dissolvenza e' quella dell'Avvio

    auto enterStep = [&] (double q)
    {
        const double remainQ = std::max (0.0, stepStartQ + stepLenQ - q);
        const double L = std::max (1.0, remainQ / dq);
        if (times.steps[(size_t) curTime].rest || speeds.size <= 0)
        {
            fadeOutReaders (stepFade);
            lastSpeed = 0.0;
            return;
        }
        int64_t si = curNonRest % speeds.size;
        if (si < 0) si += speeds.size;
        curSpeed = (int) si;
        const Speed& sp = speeds.steps[(size_t) si];
        const double target = sp.value * (sp.reverse ? -1.0 : 1.0);
        startReader (sp.glide ? lastSpeed : target, sp, L, glideFrac, glideMinSmp, p.antialias, stepFade);
        lastSpeed = target;
    };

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
        enterStep (q);
    };

    for (int n = 0; n < numSamples; ++n)
    {
        // ---- registra il presente
        double x[maxChannels] = {};
        for (int c = 0; c < numChannels; ++c)
        {
            x[c] = std::isfinite (io[c][n]) ? (double) io[c][n] : 0.0;
            buf[(size_t) c][(size_t) (now & mask)] = (float) x[c];
        }

        // ---- pattern
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            stepValid = false;
        }
        const bool patternOn = running && times.size > 0 && speeds.size > 0;
        if (patternOn)
        {
            stepFade = wasPatternOn ? fadeSmp : runFadeSmp;
            if (! wasPatternOn) lastSpeed = 1.0;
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
                    curTime = (curTime + 1) % times.size;
                    stepLenQ = times.steps[(size_t) curTime].len16 / 4.0;
                    enterStep (q);
                    if (stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
                }
            }
        }
        else if (wasPatternOn)
        {
            stepValid = false;
            fadeOutReaders (runFadeSmp);
        }
        wasPatternOn = patternOn;

        dryTarget = (p.mix == Mix::insert && patternOn) ? 0.0 : 1.0;

        // ---- nastro
        double wet[maxChannels] = {};
        const Reader* newest = nullptr;
        for (auto& r : readers)
        {
            if (! r.active) continue;
            const double tt = (double) r.t;
            double pos = r.P0 + integralAt (r, tt);
            const double s = speedAt (r, tt);
            const double sAbs = std::abs (s);
            // sicurezza: mai oltre il presente (meno la meta' del filtro veloce)
            const double need = r.fast ? sincZeros * std::max (1.0, sAbs) : 0.0;
            if (pos > (double) now - need) pos = (double) now - need;
            const bool tooOld = (double) now - pos > (double) capacity - (sincZeros * maxSpeed + 32.0);
            const double amp = tooOld ? 0.0 : tapeAmp (sAbs) * r.gain;
            if (amp > 0.0) readFrame (pos, sAbs, r.fast, now, numChannels, amp, wet);
            if (r.gainTarget >= 1.0) { newest = &r; dbgPos = pos; dbgSpeed = s; }
            // dissolvenze
            if (r.gainStep > 0.0)
            {
                if (r.gainTarget > r.gain) { r.gain = std::min (1.0, r.gain + r.gainStep); if (r.gain >= 1.0) r.gainStep = 0.0; }
                else
                {
                    r.gain -= r.gainStep;
                    if (r.gain <= 0.0) { r.active = false; r.gain = 0.0; }
                }
            }
            ++r.t;
        }
        dbgNow = now;

        for (int c = 0; c < numChannels; ++c)
        {
            double y = dryGain * x[c] + p.tapeGain * wet[c];
            if (! std::isfinite (y)) y = 0.0;
            io[c][n] = (float) y;
        }
        // ---- originale: la dissolvenza va di pari passo con quella del nastro
        if (std::abs (dryGain - dryTarget) > 0.0)
        {
            const double st = runFadeSmp < 1.0 ? 1.0 : 1.0 / runFadeSmp;
            dryGain = dryTarget > dryGain ? std::min (dryTarget, dryGain + st) : std::max (dryTarget, dryGain - st);
        }

        if (n == numSamples - 1)
        {
            if (newest != nullptr)
            {
                const double tt = (double) newest->t - 1.0;
                viewSpeedNow.store ((float) speedAt (*newest, tt), std::memory_order_relaxed);
                viewLag.store ((float) (((double) now - (newest->P0 + integralAt (*newest, tt))) * 1000.0 / sr), std::memory_order_relaxed);
            }
            else
            {
                viewSpeedNow.store (patternOn ? 0.0f : 1.0f, std::memory_order_relaxed);
                viewLag.store (0.0f, std::memory_order_relaxed);
            }
            viewFrac.store (patternOn ? (float) clampD ((q - stepStartQ) / std::max (1e-9, stepLenQ), 0.0, 1.0) : 0.0f, std::memory_order_relaxed);
        }
        ++now;
    }

    clockQ += numSamples * dq;
    const bool on = running && times.size > 0 && speeds.size > 0;
    viewStepIdx.store (on ? curTime : -1, std::memory_order_relaxed);
    viewNonRestIdx.store ((long long) curNonRest, std::memory_order_relaxed);
    const bool restNow = times.size > 0 && times.steps[(size_t) curTime].rest;
    viewSpeedIdx.store (on && ! restNow ? curSpeed : -1, std::memory_order_relaxed);
}

} // namespace nastro
