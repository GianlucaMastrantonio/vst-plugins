// Eco: motore. Vedi Engine.h.

#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace eco
{

namespace
{
    constexpr double pi = 3.141592653589793;
    constexpr double twoPi = 6.283185307179586;
    constexpr double ln10over20 = 0.11512925464970229;
    constexpr uint64_t seedValue = 0x9E3779B97F4A7C15ull;

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }

    bool parseNumber (std::string s, double& out)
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
            if (std::isspace ((unsigned char) c) || c == ';' || c == ',')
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
        if (s.empty())
        {
            r.status = 1;
            r.why = quoted (token) + ": number missing" + (rest ? ", for example 4s" : triplet ? ", for example 2t" : "");
            return r;
        }
        if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": not a number";
            for (char c : s)
            {
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Echo"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) is not used in Echo"; break; }
                if (c == '+') { r.why = quoted (token) + ": + goes in the heads row, for example 1+3"; break; }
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

    // ---- riga delle testine
    struct HeadToken { int status = 0; int mask = 0; std::string why; };

    HeadToken readHeads (const std::string& token)
    {
        HeadToken r;
        const std::string s = lower (token);
        auto fail = [&] (const std::string& why) { r.status = 1; r.why = quoted (token) + ": " + why; return r; };
        if (s == "s") return r;   // nessuna testina
        if (s.find ('s') != std::string::npos)
            return fail ("s (no head) goes alone, without other heads");

        size_t start = 0;
        while (true)
        {
            const size_t plus = s.find ('+', start);
            const std::string part = s.substr (start, plus == std::string::npos ? std::string::npos : plus - start);
            if (part.empty())
                return fail (start == 0 ? "a head is missing before +" : "a head is missing after +");
            for (char c : part)
                if (! std::isdigit ((unsigned char) c))
                {
                    if (std::isalpha ((unsigned char) c))
                        return fail ("letter '" + std::string (1, c) + "' not recognised, use 1, 2, 3, + or s");
                    return fail ("character '" + std::string (1, c) + "' not valid, use 1, 2, 3, + or s");
                }
            if (part.size() > 1)
            {
                bool allHeads = true;
                for (char c : part) allHeads = allHeads && c >= '1' && c <= '3';
                if (allHeads) return fail ("for several heads together use +, for example 1+3");
                return fail ("head " + part + " does not exist, use 1, 2 or 3");
            }
            const int h = part[0] - '0';
            if (h < 1 || h > numHeads) return fail ("head " + part + " does not exist, use 1, 2 or 3");
            if (r.mask & (1 << (h - 1))) return fail ("head " + part + " repeated");
            r.mask |= 1 << (h - 1);
            if (plus == std::string::npos) break;
            start = plus + 1;
        }
        return r;
    }

    double cosInterp (double a, double b, double t) { return a + (b - a) * 0.5 * (1.0 - std::cos (pi * t)); }
}

// ------------------------------------------------------------------ selettore del tempo

namespace
{
    const double syncTable[numSyncValues] = { 0.5, 2.0 / 3.0, 1.0, 4.0 / 3.0, 1.5, 2.0, 8.0 / 3.0,
                                              3.0, 4.0, 16.0 / 3.0, 6.0, 8.0, 12.0, 16.0 };
    const char* syncTriplet[numSyncValues] = { nullptr, "1t", nullptr, "2t", nullptr, nullptr, "4t",
                                               nullptr, nullptr, "8t", nullptr, nullptr, nullptr, nullptr };
}

double syncValue16 (int index) { return syncTable[std::min (numSyncValues - 1, std::max (0, index))]; }

std::string syncLabel (int index)
{
    index = std::min (numSyncValues - 1, std::max (0, index));
    std::string s = formatSixteenths (syncTable[index]) + "/16";
    if (syncTriplet[index] != nullptr) s += std::string (" (") + syncTriplet[index] + ")";
    return s;
}

int defaultSyncIndex() { return 7; }

// ------------------------------------------------------------------ righe

bool parseTimes (const std::string& text, TimeLine& out)
{
    TimeLine l;
    bool any = false;
    forEachToken (text, [&] (const std::string& token)
    {
        any = true;
        if (l.size >= maxSteps) return;
        const auto r = readTime (token);
        if (r.status == 0) l.steps[(size_t) l.size++] = { r.v16, r.rest };
    });
    if (any && l.size == 0) return false;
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
            info.what = (r.rest ? std::string ("no head for ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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

bool parseHeads (const std::string& text, HeadsLine& out)
{
    HeadsLine l;
    bool any = false;
    forEachToken (text, [&] (const std::string& token)
    {
        any = true;
        if (l.size >= maxSteps) return;
        const auto r = readHeads (token);
        if (r.status == 0) l.masks[(size_t) l.size++] = (uint8_t) r.mask;
    });
    if (any && l.size == 0) return false;
    out = l;
    return true;
}

std::string headsName (int mask)
{
    std::vector<int> on;
    for (int k = 0; k < numHeads; ++k) if (mask & (1 << k)) on.push_back (k + 1);
    if (on.empty()) return "no head";
    if (on.size() == 1) return "head " + std::to_string (on[0]);
    std::string s = "heads ";
    for (size_t i = 0; i < on.size(); ++i)
    {
        if (i > 0) s += i + 1 == on.size() ? " and " : ", ";
        s += std::to_string (on[i]);
    }
    return s;
}

std::string headsShort (int mask)
{
    std::string s;
    for (int k = 0; k < numHeads; ++k)
        if (mask & (1 << k)) { if (! s.empty()) s += "+"; s += std::to_string (k + 1); }
    return s.empty() ? std::string ("s") : s;
}

std::vector<TokenInfo> describeHeads (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readHeads (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 entries, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = headsName (r.mask);
        }
        out.push_back (info);
    });
    return out;
}

std::string formatSixteenths (double v)
{
    // Numero intero o misto, con le frazioni scritte come simboli: 8, 6½, 5⅓, ⅔.
    // Solo se non c'e' un simbolo: "6 1/12".
    struct Glyph { int n, d; const char* s; };
    static const Glyph glyphs[] = {
        { 1, 2, "½" }, { 1, 3, "⅓" }, { 2, 3, "⅔" }, { 1, 4, "¼" }, { 3, 4, "¾" },
        { 1, 5, "⅕" }, { 2, 5, "⅖" }, { 3, 5, "⅗" }, { 4, 5, "⅘" }, { 1, 6, "⅙" }, { 5, 6, "⅚" },
        { 1, 8, "⅛" }, { 3, 8, "⅜" }, { 5, 8, "⅝" }, { 7, 8, "⅞" } };
    if (! std::isfinite (v) || v < 0) v = 0;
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
    char buf[64];
    std::snprintf (buf, sizeof buf, "%.2f", v);
    for (char* c = buf; *c; ++c) if (*c == ',') *c = '.';
    return buf;
}

double combinedCycle16 (const TimeLine& t, const HeadsLine& h)
{
    if (t.size <= 0) return 0.0;
    const double sum = timesSum16 (t);
    int nonRest = 0;
    for (int i = 0; i < t.size; ++i) if (! t.steps[(size_t) i].rest) ++nonRest;
    if (h.size <= 0 || nonRest == 0) return sum;
    const long long l = (long long) nonRest / gcdll (nonRest, h.size) * h.size;
    return sum * (double) (l / nonRest);
}

// ------------------------------------------------------------------ curve

double saturate (double x, double drive)
{
    if (drive < 1e-6) return x;
    return std::tanh (drive * x) / drive;
}

double loopSoftLimit (double v)
{
    const double a = std::abs (v), k = loopKnee;
    if (a <= k) return v;
    const double y = k + (1.0 - k) * std::tanh ((a - k) / (1.0 - k));
    return v < 0 ? -y : y;
}

double toneCoefficient (double toneHz, double sr)
{
    if (toneHz >= toneOpenHz - 0.5) return -1.0;
    const double fc = std::min (std::max (toneMinHz, toneHz), 0.45 * sr);
    return 1.0 - std::exp (-twoPi * fc / sr);
}

double hpCoefficient (double sr) { return std::exp (-twoPi * loopHpHz / sr); }

// ------------------------------------------------------------------ Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 && std::isfinite (sampleRate) ? sampleRate : 48000.0;
    channels = std::min (maxChannels, std::max (1, numChannels));

    maxT = sr * std::max (maxTimeMs / 1000.0, 16.0 * 60.0 / minBpmForBuffers / 4.0);
    const double modMax = (wowMax / (twoPi * wowHz) + flutterMax / (twoPi * flutterHz)) * sr;
    size = (int) std::ceil (headRatio (numHeads - 1) * maxT + modMax) + 16;
    for (auto& b : tape)
        b.assign ((size_t) size, 0.0f);

    reset();
}

void Engine::reset()
{
    for (auto& b : tape)
        std::fill (b.begin(), b.end(), 0.0f);
    writePos = 0;
    timeInit = false;
    xfadeLeft = 0;
    smoothInit = false;
    for (int c = 0; c < maxChannels; ++c) { hpY[c] = hpX[c] = lp[c] = 0.0; }
    rng = seedValue;
    wowPh = flPh = 0.0;
    rwA = rfA = 0.0;
    rwB = 2.0 * nextRandom() - 1.0;
    rfB = 2.0 * nextRandom() - 1.0;
    rwT = rfT = 0.0;
    modNow = 0.0;
    clockValid = false;
    wasPlaying = false;
    running = true;
    pendingStart = false;
    originByStart = false;
    originQ = 0.0;
    inGate = 1.0;
    stepValid = false;
    limT = std::exp (limThreshDb * ln10over20);
    limRel = 1.0 - std::exp (-1.0 / (limReleaseS * sr));
    limG = 1.0;
    limMinG = 1.0;
    tapePeakAll = 0.0;
    levelHold = 0.0f;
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
    cycleQ = std::max (minValue16 / 4.0, timesSum16 (t) / 4.0);
    stepValid = false;
}

double Engine::nextRandom()
{
    // xorshift64*: deterministico, nessuna allocazione.
    rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
    return (double) ((rng * 2685821657736338717ull) >> 11) * (1.0 / 9007199254740992.0);
}

double Engine::readTape (int ch, double delay) const
{
    delay = std::min ((double) size - 4.0, std::max (2.0, delay));
    double rp = (double) writePos - delay;
    if (rp < 0.0) rp += (double) size;
    int i = (int) rp;
    const double f = rp - (double) i;
    const auto& b = tape[(size_t) ch];
    auto at = [&] (int k) { if (k < 0) k += size; else if (k >= size) k -= size; return (double) b[(size_t) k]; };
    const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    // Interpolazione di Hermite a 4 punti: esatta sui campioni interi.
    const double c1 = 0.5 * (x1 - xm1);
    const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
    const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

void Engine::locate (double q, const Params& p)
{
    const double origin = p.refStart ? originQ : 0.0;
    const double rel = q - origin;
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
    stepStartQ = origin + cyc * cycleQ + acc;
    stepLenQ = times.steps[(size_t) i].len16 / 4.0;
    stepValid = true;
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    numChannels = std::min (numChannels, channels);
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? std::min (t.bpm, 999.0) : 120.0;
    const double barQ = (t.barQ > 0.0 && std::isfinite (t.barQ)) ? std::max (0.25, t.barQ) : 4.0;
    const double spq = sr * 60.0 / bpm;
    const double dq = 1.0 / spq;

    const bool transportStarted = t.playing && ! wasPlaying;
    wasPlaying = t.playing;

    // ---- tempo della testina 1
    const double modMax = (wowMax / (twoPi * wowHz) + flutterMax / (twoPi * flutterHz)) * sr;
    double target = p.mode == TimeMode::ms ? clampD (std::isfinite (p.timeMs) ? p.timeMs : 375.0, minTimeMs, maxTimeMs) / 1000.0 * sr
                                           : clampD (std::isfinite (p.time16) ? p.time16 : 3.0, 0.125, 16.0) * spq / 4.0;
    target = clampD (target, modMax + 4.0, maxT);
    if (! timeInit)
    {
        tA = tB = lastTarget = target;
        timeInit = true;
    }
    else if (std::abs (target - lastTarget) > jumpRatio * lastTarget)
    {
        // Salto (selettore, cambio di modo, tempo dell'host che cambia di colpo): invece
        // di una lunga scivolata si passa al tempo nuovo con una dissolvenza incrociata.
        tOld = tB;
        tA = tB = target;
        xfadeLen = xfadeLeft = std::max (1, (int) (jumpFadeS * sr));
    }
    lastTarget = target;
    tTarget = target;

    // ---- parametri
    const double fbTarget = p.run ? clampD (p.feedback, 0.0, maxFeedback) : std::min (clampD (p.feedback, 0.0, maxFeedback), offFeedback);
    const double satTarget = clampD (p.saturation, 0.0, 1.0) * satMaxDrive;
    const double mixTarget = clampD (p.mix, 0.0, 1.0);
    const double dryTarget = p.run ? 1.0 - mixTarget : 1.0;
    const double outTarget = std::isfinite (p.outGain) ? clampD (p.outGain, 0.0, 8.0) : 1.0;
    const double wowTarget = clampD (p.wow, 0.0, 1.0);
    const double rndTarget = clampD (p.randomness, 0.0, 1.0);
    int switchMask = 0;
    for (int k = 0; k < numHeads; ++k) if (p.heads[k]) switchMask |= 1 << k;

    if (! smoothInit)
    {
        fbS = fbTarget; satS = satTarget; mixS = mixTarget; dryS = dryTarget; outS = outTarget;
        depthS = wowTarget; rndS = rndTarget;
        inGate = p.run ? 1.0 : 0.0;
        for (int k = 0; k < numHeads; ++k) headG[k] = (switchMask >> k) & 1;
        smoothInit = true;
    }

    const double aT   = 1.0 - std::exp (-1.0 / (timeSmoothS * sr));
    const double aPar = 1.0 - std::exp (-1.0 / (0.02 * sr));   // 20 ms
    const double headStep = 1.0 / std::max (1.0, headGlideMs * 0.001 * sr);
    const double gateStep = 1.0 / std::max (1.0, gateMs * 0.001 * sr);
    const double lpA = toneCoefficient (p.toneHz, sr);
    const double hpR = hpCoefficient (sr);
    const double aw = wowMax / (twoPi * wowHz) * sr, af = flutterMax / (twoPi * flutterHz) * sr;
    const double dWow = wowHz / sr, dFl = flutterHz / sr;

    // ---- orologio musicale
    bool jumped = false;
    if (t.playing && t.hasPpq && std::isfinite (t.ppq))
    {
        if (! clockValid) { clockQ = t.ppq; clockValid = true; }
        else if (std::abs (clockQ - t.ppq) > std::max (1e-3, 2.0 * dq)) { clockQ = t.ppq; jumped = true; }
        else clockQ = t.ppq;
    }
    else if (! clockValid)
    {
        clockQ = 0.0;
        clockValid = true;
    }
    if (jumped) stepValid = false;

    // ---- Avvio
    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25 : p.startQuant == StartQuant::bar ? barQ : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    auto restart = [&] (double fromQ)
    {
        running = false;
        pendingStart = true;
        startAtQ = quantized (fromQ);
    };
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
    if (originByStart != p.refStart) stepValid = false;
    originByStart = p.refStart;

    double blockPeak = 0.0;
    double blockLimMin = 1.0;
    const bool patternLine = times.size > 0;

    for (int n = 0; n < numSamples; ++n)
    {
        const double q = clockQ + n * dq;

        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            stepValid = false;
        }

        // ---- testine accese adesso
        int mask = switchMask;
        const bool patternOn = running && patternLine;
        if (patternOn)
        {
            if (! stepValid || q < stepStartQ - 1e-9)
                locate (q, p);
            else
            {
                int guard = 0;
                while (q + 1e-9 >= stepStartQ + stepLenQ && guard++ <= maxSteps)
                {
                    if (! times.steps[(size_t) curTime].rest) ++curNonRest;
                    stepStartQ += stepLenQ;
                    curTime = (curTime + 1) % times.size;
                    stepLenQ = times.steps[(size_t) curTime].len16 / 4.0;
                }
                if (guard > maxSteps) locate (q, p);
            }
            const auto& st = times.steps[(size_t) curTime];
            if (st.rest) mask = 0;
            else if (headsLine.size > 0)
            {
                int64_t i = curNonRest % headsLine.size;
                if (i < 0) i += headsLine.size;
                mask = headsLine.masks[(size_t) i];
            }
        }
        maskNow = mask;

        // ---- lisciamenti
        tA += aT * (tTarget - tA);
        tB += clampD (aT * (tA - tB), -maxGlideRate, maxGlideRate);
        if (std::abs (tTarget - tA) < 1e-9 && std::abs (tA - tB) < 1e-9) tA = tB = tTarget;

        fbS  += aPar * (fbTarget - fbS);
        satS += aPar * (satTarget - satS);
        mixS += aPar * (mixTarget - mixS);
        dryS += aPar * (dryTarget - dryS);
        outS += aPar * (outTarget - outS);
        depthS += aPar * (wowTarget - depthS);
        rndS += aPar * (rndTarget - rndS);
        if (std::abs (fbTarget - fbS) < 1e-12) fbS = fbTarget;
        if (std::abs (mixTarget - mixS) < 1e-12) mixS = mixTarget;
        if (std::abs (dryTarget - dryS) < 1e-12) dryS = dryTarget;
        if (std::abs (outTarget - outS) < 1e-12) outS = outTarget;
        if (std::abs (satTarget - satS) < 1e-12) satS = satTarget;
        if (std::abs (wowTarget - depthS) < 1e-12) depthS = wowTarget;

        const double gateTarget = running ? 1.0 : 0.0;
        if (inGate < gateTarget) inGate = std::min (gateTarget, inGate + gateStep);
        else if (inGate > gateTarget) inGate = std::max (gateTarget, inGate - gateStep);

        double gSum = 0.0;
        for (int k = 0; k < numHeads; ++k)
        {
            const double gt = (mask >> k) & 1;
            if (headG[k] < gt) headG[k] = std::min (gt, headG[k] + headStep);
            else if (headG[k] > gt) headG[k] = std::max (gt, headG[k] - headStep);
            gSum += headG[k];
        }
        const double norm = 1.0 / std::max (1.0, gSum);

        // ---- wow e flutter
        wowPh += dWow; if (wowPh >= 1.0) wowPh -= 1.0;
        flPh += dFl;   if (flPh >= 1.0) flPh -= 1.0;
        rwT += 2.0 * dWow; if (rwT >= 1.0) { rwT -= 1.0; rwA = rwB; rwB = 2.0 * nextRandom() - 1.0; }
        rfT += 2.0 * dFl;  if (rfT >= 1.0) { rfT -= 1.0; rfA = rfB; rfB = 2.0 * nextRandom() - 1.0; }
        double mod = 0.0;
        if (depthS > 1e-9)
        {
            const double mw = (1.0 - rndS) * std::sin (twoPi * wowPh) + rndS * cosInterp (rwA, rwB, rwT);
            const double mf = (1.0 - rndS) * std::sin (twoPi * flPh) + rndS * cosInterp (rfA, rfB, rfT);
            mod = depthS * (aw * mw + af * mf);
        }
        modNow = mod;

        const bool xf = xfadeLeft > 0;
        const double beta = xf ? 1.0 - (double) xfadeLeft / (double) xfadeLen : 1.0;

        double y[maxChannels] = {};
        double peak = 0.0;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const double x = std::isfinite (io[ch][n]) ? (double) io[ch][n] : 0.0;

            double wet = 0.0;
            for (int k = 0; k < numHeads; ++k)
            {
                if (headG[k] <= 0.0) continue;
                double v = readTape (ch, headRatio (k) * tB + mod);
                if (xf) v = beta * v + (1.0 - beta) * readTape (ch, headRatio (k) * tOld + mod);
                wet += headG[k] * v;
            }

            // ritorno: media delle testine accese, passa-alto fisso
            const double ret = wet * norm;
            const double hp = hpR * (hpY[ch] + ret - hpX[ch]);
            hpX[ch] = ret;
            hpY[ch] = hp;

            double r = inGate * x + fbS * hp;
            if (lpA > 0.0) { lp[ch] += lpA * (r - lp[ch]); r = lp[ch]; }
            else lp[ch] = r;
            r = saturate (r, satS);
            r = loopSoftLimit (r);
            if (! std::isfinite (r)) { r = 0.0; hpX[ch] = hpY[ch] = lp[ch] = 0.0; }
            tape[(size_t) ch][(size_t) writePos] = (float) r;
            blockPeak = std::max (blockPeak, std::abs (r));

            double v = outS * (dryS * x + mixS * wet);
            if (! std::isfinite (v)) v = 0.0;
            y[ch] = v;
            peak = std::max (peak, std::abs (v));
        }

        // Limitatore di sicurezza: attacco istantaneo, rilascio di 100 ms, canali collegati.
        // Sotto la soglia (-1 dBFS) il guadagno resta 1 e il suono non cambia.
        const double target2 = peak > limT ? limT / peak : 1.0;
        if (target2 < limG) limG = target2;
        else limG += (target2 - limG) * limRel;
        limMinG = std::min (limMinG, limG);
        blockLimMin = std::min (blockLimMin, limG);
        for (int ch = 0; ch < numChannels; ++ch)
        {
            double v = y[ch] * limG;
            v = std::max (-1.0, std::min (1.0, v));   // ultima protezione: mai sopra 0 dBFS
            io[ch][n] = (float) v;
        }

        writePos = (writePos + 1 == size) ? 0 : writePos + 1;
        if (xfadeLeft > 0) --xfadeLeft;
    }

    clockQ += numSamples * dq;
    tapePeakAll = std::max (tapePeakAll, blockPeak);

    // ---- per il disegno
    const float decay = (float) std::exp (-(double) numSamples / (0.3 * sr));
    levelHold = std::max ((float) blockPeak, levelHold * decay);
    const bool on = running && patternLine;
    vMask.store (maskNow, std::memory_order_relaxed);
    vStep.store (on ? curTime : -1, std::memory_order_relaxed);
    vNonRest.store ((long long) curNonRest, std::memory_order_relaxed);
    vFrac.store (on ? (float) clampD ((clockQ - stepStartQ) / std::max (1e-9, stepLenQ), 0.0, 1.0) : 0.0f, std::memory_order_relaxed);
    vLevel.store (levelHold, std::memory_order_relaxed);
    vFb.store ((float) fbS, std::memory_order_relaxed);
    vTimeMs.store ((float) (tB / sr * 1000.0), std::memory_order_relaxed);
    vRun.store (running, std::memory_order_relaxed);
    vLim.store ((float) (20.0 * std::log10 (std::max (1e-6, blockLimMin))), std::memory_order_relaxed);
}

} // namespace eco
