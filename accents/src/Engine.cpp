// Accenti: motore. Vedi Engine.h.

#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace accenti
{


namespace
{
    constexpr double rampMs     = 0.5;    // salita verso l'attacco
    constexpr double preMs      = 1.0;    // con l'anticipo la salita parte 1 ms prima del colpo
    constexpr double closeMs    = 5.0;    // chiusura della coda
    constexpr double muteMs     = 3.0;    // dissolvenza dei passi azzerati
    constexpr double runFadeMs  = 5.0;    // accensione e spegnimento di Avvio
    constexpr double minGapMs   = 30.0;   // distanza minima fra due colpi
    constexpr double earlyMs    = 30.0;   // un colpo poco prima di un passo appartiene a quel passo
    constexpr double detectHpHz = 1000.0;   // passa alto del riconoscimento
    constexpr double floorLevel = 3.0e-4; // circa -70 dBFS: sotto non si riconoscono colpi

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }
    double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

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
        for (char c : s)
            if (c == '>' || (c == '-' && s.size() == 1))
            {
                r.status = 1;
                r.why = quoted (token) + ": the accents > . - go in the accents row";
                return r;
            }
        if (s == ".") { r.status = 1; r.why = quoted (token) + ": the accents > . - go in the accents row"; return r; }
        bool triplet = false, rest = false;
        while (! s.empty() && (s.back() == 't' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : rest;
            if (flag) { r.status = 1; r.why = quoted (token) + ": suffix " + std::string (1, s.back()) + " repeated"; return r; }
            flag = true;
            s.pop_back();
        }
        double v = 0.0;
        if (s.empty()) { r.status = 1; r.why = quoted (token) + ": number of sixteenths missing, for example 4s"; return r; }
        if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": not a number of sixteenths";
            for (char c : s)
            {
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Accents"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) is not used in Accents"; break; }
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

    // ---- riga degli accenti: ogni carattere e' un passo
    struct AccentToken { int status = 0; std::vector<Accent> steps; std::string why; };

    AccentToken readAccents (const std::string& token)
    {
        AccentToken r;
        for (char c : token)
        {
            if (c == '>') r.steps.push_back (Accent::strong);
            else if (c == '.') r.steps.push_back (Accent::weak);
            else if (c == '-') r.steps.push_back (Accent::normal);
            else
            {
                r.status = 1;
                r.steps.clear();
                if (std::isdigit ((unsigned char) c))
                    r.why = quoted (token) + ": numbers are sixteenths and go in the times row; here use > . -";
                else if (c == 's' || c == 'S' || c == 't' || c == 'T')
                    r.why = quoted (token) + ": " + std::string (1, (char) std::tolower ((unsigned char) c)) + " goes in the times row; here use > . -";
                else if (c == '<')
                    r.why = quoted (token) + ": the strong accent is written >";
                else
                    r.why = quoted (token) + ": symbol '" + std::string (1, c) + "' not recognised, use > strong, . weak, - normal";
                return r;
            }
        }
        return r;
    }

    const char* accentWord (Accent a)
    {
        switch (a)
        {
            case Accent::strong: return "strong";
            case Accent::weak:   return "weak";
            case Accent::normal: break;
        }
        return "normal";
    }
}

// --------------------------------------------------------------- funzioni pubbliche

const char* symbolOf (Accent a)
{
    switch (a)
    {
        case Accent::strong: return ">";
        case Accent::weak:   return ".";
        case Accent::normal: break;
    }
    return "-";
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
            info.what = (r.rest ? std::string ("muted ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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

bool parseAccents (const std::string& text, AccentLine& out)
{
    AccentLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readAccents (token);
        if (r.status != 0) return;
        for (auto a : r.steps)
            if (l.size < maxSteps) l.steps[(size_t) l.size++] = a;
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeAccents (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readAccents (token);
        if (r.status != 0) { out.push_back ({ token, false, r.why }); return; }
        for (auto a : r.steps)
        {
            TokenInfo info { symbolOf (a), true, accentWord (a) };
            if (count >= maxSteps) { info.ok = false; info.what = quoted (symbolOf (a)) + ": beyond 64 steps, ignored"; }
            ++count;
            out.push_back (info);
        }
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

Engine::Engine() { prepare (48000.0, 2); }

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    // inseguitore veloce: salita 0,1 ms, discesa 15 ms. Il lento insegue il veloce: salita 12 ms, discesa 15 ms
    aFastAtt = std::exp (-1.0 / (0.0001 * sr));
    aFastRel = std::exp (-1.0 / (0.015 * sr));
    aSlowAtt = std::exp (-1.0 / (0.012 * sr));
    aSlowRel = aFastRel;
    viewChunk = std::max (1, (int) std::lround (sr * viewSeconds / viewPoints));
    {
        const double w = 2.0 * 3.141592653589793 * std::min (detectHpHz, 0.45 * sr) / sr;
        const double cw = std::cos (w), al = std::sin (w) / (2.0 * 0.7071067811865476);
        hpB0 = (1.0 + cw) / 2.0 / (1.0 + al);
        hpB1 = -(1.0 + cw) / (1.0 + al);
        hpA1 = -2.0 * cw / (1.0 + al);
        hpA2 = (1.0 - al) / (1.0 + al);
    }
    stepStarts.reserve (256);
    onsets.reserve (256);
    reset();
}

void Engine::reset()
{
    for (auto& d : delay) d.fill (0.0f);
    now = 0;
    envFast = envSlow = 0.0;
    hpZ1[0] = hpZ1[1] = hpZ2[0] = hpZ2[1] = 0.0;
    armed = true;
    lastOnset = -1000000;
    hit = false; k = 0; e0 = 1.0; gA = gT = 1.0; lenSmp = -1.0; zeroL = 0;
    env = 1.0;
    muteGain = 1.0;
    xfade = 0;
    oldL = curL;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    wasPatternOn = false;
    curAccent = -1;
    viewCount = 0; vAccIn = vAccOut = 0.0f; vPendingMark = -1;
    for (int i = 0; i < viewPoints; ++i)
    {
        vIn[(size_t) i].store (0.0f, std::memory_order_relaxed);
        vOut[(size_t) i].store (0.0f, std::memory_order_relaxed);
        vMark[(size_t) i].store (-1, std::memory_order_relaxed);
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

void Engine::trigger (int accent, const Params& p)
{
    const auto& sh = p.shapes[(size_t) std::max (0, std::min (2, accent))];
    hit = true;
    k = 0;
    e0 = env;
    gA = dbToGain (clampD (sh.attackDb, -60.0, 24.0));
    gT = dbToGain (clampD (sh.tailDb, -60.0, 24.0));
    lenSmp = sh.lengthMs > 0.0 ? sh.lengthMs * 0.001 * sr : -1.0;
    zeroL = curL;
}

// Guadagno del colpo in corso. k conta i campioni dal riconoscimento; il colpo arriva in uscita
// dopo zeroL campioni (l'anticipo). Con l'anticipo la salita parte 1 ms prima del colpo.
double Engine::envelopeStep (const Params& p)
{
    const double t = (double) k;
    const double Z = (double) zeroL;
    const double R = std::max (1.0, rampMs * 0.001 * sr);
    const double rs = zeroL > 0 ? std::max (0.0, Z - preMs * 0.001 * sr) : 0.0;
    const double A = std::max (R, clampD (p.attackMs, 1.0, 200.0) * 0.001 * sr);
    const double C = clampD (0.5 * A, 0.001 * sr, 0.010 * sr);
    double g;
    if (t < rs) g = e0;
    else if (t < rs + R) g = e0 + (gA - e0) * (t - rs) / R;
    else if (t < Z + A) g = gA;
    else if (t < Z + A + C) g = gA + (gT - gA) * (t - Z - A) / C;
    else g = gT;
    if (lenSmp > 0.0)
    {
        const double cs = Z + lenSmp;
        const double F = closeMs * 0.001 * sr;
        if (t >= cs) g *= std::max (0.0, 1.0 - (t - cs) / F);
    }
    ++k;
    return g;
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    stepStarts.clear();
    onsets.clear();
    numChannels = std::max (1, std::min (numChannels, channels));

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);
    const double runStep = 1.0 / std::max (1.0, runFadeMs * 0.001 * sr);
    const double muteStep = 1.0 / std::max (1.0, muteMs * 0.001 * sr - 1.0);
    const double thrRatio = dbToGain (clampD (p.thresholdDb, 1.0, 40.0));
    const double rearmRatio = dbToGain (0.5 * clampD (p.thresholdDb, 1.0, 40.0));
    const int64_t minGap = (int64_t) std::lround (minGapMs * 0.001 * sr);
    const double mix = clampD (p.mix, 0.0, 1.0);
    const double outG = std::isfinite (p.outGain) ? std::max (0.0, p.outGain) : 1.0;

    // ---- latenza: al cambio della precisione si passa da una presa all'altra in 5 ms
    const int wantL = latencyFor (p.precision);
    if (wantL != curL && now == 0) { curL = oldL = wantL; xfade = 0; }   // appena azzerato: nessuna dissolvenza
    if (wantL != curL)
    {
        oldL = curL;
        curL = wantL;
        xfadeLen = std::max (1, (int) std::lround (0.005 * sr));
        xfade = xfadeLen;
    }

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

    const double cycleQ = times.size > 0 ? std::max (1e-9, timesSum16 (times) / 4.0) : 1.0;

    auto accentOf = [&] (int64_t nonRest)
    {
        if (accents.size <= 0) return 2;
        int64_t si = nonRest % accents.size;
        if (si < 0) si += accents.size;
        return (int) accents.steps[(size_t) si];
    };
    auto enterStep = [&]
    {
        if (times.steps[(size_t) curTime].rest || accents.size <= 0) { curAccent = -1; return; }
        int64_t si = curNonRest % accents.size;
        if (si < 0) si += accents.size;
        curAccent = (int) si;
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
        enterStep();
    };

    // vero se la posizione qq (in quarti) cade in un passo s
    bool hasRest = false;
    for (int i = 0; i < times.size; ++i) hasRest = hasRest || times.steps[(size_t) i].rest;
    auto restAt = [&] (double qq)
    {
        const double rel = p.refStart ? qq - originQ : qq;
        const double off = rel - std::floor (rel / cycleQ + 1e-12) * cycleQ;
        double acc = 0.0;
        for (int i = 0; i < times.size; ++i)
        {
            acc += times.steps[(size_t) i].len16 / 4.0;
            if (off + 1e-9 < acc) return times.steps[(size_t) i].rest;
        }
        return times.steps[(size_t) (times.size - 1)].rest;
    };
    const double muteLen = std::max (1.0, muteMs * 0.001 * sr);

    constexpr int rmask = ring - 1;
    for (int n = 0; n < numSamples; ++n)
    {
        // ---- registra l'ingresso
        double x[maxChannels] = {};
        double lvl = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            x[c] = std::isfinite (io[c][n]) ? (double) io[c][n] : 0.0;
            delay[(size_t) c][(size_t) (now & rmask)] = (float) x[c];
            // il riconoscimento ascolta il segnale passato da un passa alto a 1 kHz (12 dB per ottava),
            // cosi' le code gravi (cassa, basso, note tenute) non coprono i colpi che arrivano sopra
            const double h = hpB0 * x[c] + hpZ1[c];
            hpZ1[c] = hpB1 * x[c] - hpA1 * h + hpZ2[c];
            hpZ2[c] = hpB0 * x[c] - hpA2 * h;
            lvl = std::max (lvl, std::abs (h));
        }

        // ---- pattern (tempo dell'ingresso)
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            stepValid = false;
        }
        const bool patternOn = running && times.size > 0 && accents.size > 0;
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
                    curTime = (curTime + 1) % times.size;
                    stepLenQ = times.steps[(size_t) curTime].len16 / 4.0;
                    enterStep();
                    if (stepStarts.size() < stepStarts.capacity()) stepStarts.push_back (n);
                }
            }
        }
        else if (wasPatternOn) stepValid = false;
        if (patternOn != wasPatternOn && hit) { hit = false; relaxStep = std::max (1e-9, std::abs (env - 1.0)) * runStep; }
        wasPatternOn = patternOn;

        // passi azzerati, nel tempo dell'uscita: si spegne all'inizio del passo s e si riaccende
        // in 3 ms che finiscono proprio all'inizio del passo dopo, cosi' il colpo che lo apre resta intero
        double muteTarget = 1.0;
        if (patternOn && hasRest)
        {
            const double qOut = q - curL * dq;
            if (restAt (qOut) && restAt (qOut + muteLen * dq)) muteTarget = 0.0;
        }

        // ---- riconoscimento del colpo: inseguitore veloce contro lento
        envFast = lvl + (lvl > envFast ? aFastAtt : aFastRel) * (envFast - lvl);
        envSlow = envFast + (envFast > envSlow ? aSlowAtt : aSlowRel) * (envSlow - envFast);
        const double ratio = (envFast + 1e-9) / (envSlow + 1e-9);
        if (! armed && ratio < rearmRatio) armed = true;
        if (patternOn && armed && envFast > floorLevel && ratio > thrRatio && now - lastOnset >= minGap)
        {
            armed = false;
            lastOnset = now;
            // un colpo che arriva poco prima dell'inizio di un passo appartiene a quel passo
            int step = curTime;
            int64_t nonRest = curNonRest;
            const double toNext = stepStartQ + stepLenQ - q;
            const double earlyQ = std::min (earlyMs * 0.001 * sr * dq, 0.25 * stepLenQ);
            if (toNext < earlyQ)
            {
                if (! times.steps[(size_t) curTime].rest) ++nonRest;
                step = (curTime + 1) % times.size;
            }
            const bool restStep = times.steps[(size_t) step].rest;
            const int acc = restStep ? 2 : accentOf (nonRest);
            trigger (acc, p);
            if (onsets.size() < onsets.capacity()) onsets.push_back ({ n, acc, step });
            vPendingMark = restStep ? 3 : acc;
        }

        // ---- inviluppo del colpo
        if (patternOn)
        {
            if (hit) env = envelopeStep (p);
            else env = env < 1.0 ? std::min (1.0, env + relaxStep) : std::max (1.0, env - relaxStep);
        }
        else
        {
            // Avvio spento: l'inviluppo torna a 1 in 5 ms qualunque fosse il guadagno
            if (env < 1.0) env = std::min (1.0, env + relaxStep);
            else if (env > 1.0) env = std::max (1.0, env - relaxStep);
        }

        // ---- passi azzerati
        if (muteGain < muteTarget) muteGain = std::min (muteTarget, muteGain + muteStep);
        else if (muteGain > muteTarget) muteGain = std::max (muteTarget, muteGain - muteStep);

        // ---- uscita
        const double w = xfade > 0 ? 1.0 - (double) xfade / (double) xfadeLen : 1.0;
        double maxIn = 0.0, maxOut = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            const auto& d = delay[(size_t) c];
            double xd = (double) d[(size_t) ((now - curL) & rmask)];
            if (xfade > 0) xd = w * xd + (1.0 - w) * (double) d[(size_t) ((now - oldL) & rmask)];
            const double y = xd * env * muteGain;
            double o = ((1.0 - mix) * xd + mix * y) * outG;
            if (! std::isfinite (o)) o = 0.0;
            io[c][n] = (float) o;
            maxIn = std::max (maxIn, std::abs (xd));
            maxOut = std::max (maxOut, std::abs (o));
        }
        if (xfade > 0) --xfade;

        // ---- disegno
        vAccIn = std::max (vAccIn, (float) maxIn);
        vAccOut = std::max (vAccOut, (float) maxOut);
        if (++viewCount >= viewChunk)
        {
            const int pos = viewPos.load (std::memory_order_relaxed);
            vIn[(size_t) pos].store (vAccIn, std::memory_order_relaxed);
            vOut[(size_t) pos].store (vAccOut, std::memory_order_relaxed);
            vMark[(size_t) pos].store (vPendingMark, std::memory_order_relaxed);
            viewPos.store ((pos + 1) % viewPoints, std::memory_order_relaxed);
            viewCount = 0; vAccIn = vAccOut = 0.0f; vPendingMark = -1;
        }

        if (n == numSamples - 1)
            viewFrac.store (patternOn ? (float) clampD ((q - stepStartQ) / std::max (1e-9, stepLenQ), 0.0, 1.0) : 0.0f, std::memory_order_relaxed);
        ++now;
    }

    clockQ += numSamples * dq;
    const bool on = running && times.size > 0 && accents.size > 0;
    viewStepIdx.store (on ? curTime : -1, std::memory_order_relaxed);
    viewNonRestIdx.store ((long long) curNonRest, std::memory_order_relaxed);
    viewAccentIdx.store (on ? curAccent : -1, std::memory_order_relaxed);
}

} // namespace accenti
