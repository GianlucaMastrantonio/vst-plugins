#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace wah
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

    std::string fmtHz (double hz)
    {
        if (hz >= 1000.0) return fmtNum (hz / 1000.0, 2) + " kHz";
        return fmtNum (hz, 1) + " Hz";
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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Wah"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) goes in the positions row"; break; }
                if (c == '>' || c == '.' || c == '-') { r.why = quoted (token) + ": accents go in their own row"; break; }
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

    // ---- riga delle posizioni 0..100
    struct LevelToken { int status = 0; double value = 0.5; bool glide = false, clipped = false; std::string why; };

    LevelToken readLevel (const std::string& token)
    {
        LevelToken r;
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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Wah"; break; }
                if (c == '%') { r.why = quoted (token) + ": write the number without %"; break; }
                if (std::isalpha ((unsigned char) c)) { r.why = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised; for notes choose the Notes mode"; break; }
            }
            return r;
        }
        if (v < 0.0) { v = 0.0; r.clipped = true; }
        if (v > 100.0) { v = 100.0; r.clipped = true; }
        r.value = v / 100.0;
        return r;
    }

    // ---- riga delle note
    struct NoteToken { int status = 0; int midi = 69; bool glide = false, clipped = false; std::string why; };

    NoteToken readNoteTok (const std::string& token)
    {
        NoteToken r;
        std::string s = token;
        if (! s.empty() && s.front() == '~') { r.glide = true; s.erase (0, 1); }
        if (! s.empty() && s.back() == '~')
        {
            if (r.glide) { r.status = 1; r.why = quoted (token) + ": ~ repeated, once is enough"; return r; }
            r.glide = true; s.pop_back();
        }
        std::string why;
        if (! parseNoteName (s, r.midi, why)) { r.status = 1; r.why = quoted (token) + ": " + why; return r; }
        return r;
    }

    // ---- accenti
    struct AccentToken { int status = 0; std::vector<Accent> acc; std::string why; };

    AccentToken readAccents (const std::string& token)
    {
        AccentToken r;
        for (char c : token)
        {
            if (c == '>') r.acc.push_back (Accent::strong);
            else if (c == '.') r.acc.push_back (Accent::weak);
            else if (c == '-') r.acc.push_back (Accent::normal);
            else
            {
                r.status = 1;
                if (c == '~') r.why = quoted (token) + ": ~ (glide) goes in the positions row";
                else if (c == 's' || c == 't' || std::isdigit ((unsigned char) c)) r.why = quoted (token) + ": numbers, t and s go in the times row";
                else r.why = quoted (token) + ": '" + std::string (1, c) + "' is not an accent, use > . -";
                r.acc.clear();
                return r;
            }
        }
        return r;
    }

    const char* italianNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}

// --------------------------------------------------------------- funzioni pubbliche

double midiToHz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

std::string noteName (int midi)
{
    const int pc = ((midi % 12) + 12) % 12;
    const int oct = (midi - pc) / 12 - 2;
    return std::string (italianNames[pc]) + std::to_string (oct);
}

bool parseNoteName (const std::string& token, int& midi, std::string& why)
{
    const std::string t = lower (token);
    if (t.empty()) { why = "note missing"; return false; }
    static const struct { const char* n; int pc; } it[] = { { "sol", 7 }, { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "la", 9 }, { "si", 11 } };
    int pc = -1;
    size_t i = 0;
    for (const auto& e : it)
    {
        const size_t L = std::char_traits<char>::length (e.n);
        if (t.compare (0, L, e.n) == 0) { pc = e.pc; i = L; break; }
    }
    if (pc < 0)
    {
        static const int en[7] = { 9, 11, 0, 2, 4, 5, 7 };   // a b c d e f g
        const char c = t[0];
        if (c >= 'a' && c <= 'g') { pc = en[c - 'a']; i = 1; }
    }
    if (pc < 0)
    {
        if (std::isdigit ((unsigned char) t[0])) why = "is a number: in Notes mode write notes like A3, E4, C5 (for numbers from 0 to 100 choose the 0–100 mode)";
        else why = "note name not recognised, use C D E F G A B or Do Re Mi Fa Sol La Si";
        return false;
    }
    int acc = 0;
    while (i < t.size() && (t[i] == '#' || t[i] == 'b'))
    {
        // la b subito dopo un nome inglese a una lettera, o dopo un nome italiano, e' un bemolle
        acc += t[i] == '#' ? 1 : -1;
        ++i;
        if (std::abs (acc) > 2) { why = "too many accidentals"; return false; }
    }
    if (i >= t.size()) { why = "octave missing, for example A3 (A3 = 440 Hz, C3 = middle C as in Ableton)"; return false; }
    const std::string octS = t.substr (i);
    char* end = nullptr;
    const long oct = std::strtol (octS.c_str(), &end, 10);
    if (end == octS.c_str() || *end != '\0')
    {
        why = "octave not valid: the name is followed by a whole number, for example A3";
        if (octS.find ('~') != std::string::npos) why = "~ goes at the start or at the end, for example A3~";
        return false;
    }
    if (oct < -2 || oct > 8) { why = "octave out of range, from -2 to 8"; return false; }
    midi = (int) ((oct + 2) * 12 + pc + acc);
    if (midi < 0 || midi > 127) { why = "note outside the MIDI range"; return false; }
    return true;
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
            info.what = (r.rest ? std::string ("still ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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

bool parseLevels (const std::string& text, PosLine& out)
{
    PosLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readLevel (token);
        if (r.status == 0) { l.steps[(size_t) l.size].value = r.value; l.steps[(size_t) l.size].glide = r.glide; ++l.size; }
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeLevels (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readLevel (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 values, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = (r.glide ? std::string ("glides to ") : std::string()) + fmtNum (r.value * 100.0, 1);
            if (r.clipped) info.what += " (limited, from 0 to 100)";
        }
        out.push_back (info);
    });
    return out;
}

bool parseNotes (const std::string& text, PosLine& out)
{
    PosLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readNoteTok (token);
        if (r.status == 0) { l.steps[(size_t) l.size].value = midiToHz (r.midi); l.steps[(size_t) l.size].glide = r.glide; ++l.size; }
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeNotes (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readNoteTok (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 notes, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = (r.glide ? std::string ("glides to ") : std::string()) + noteName (r.midi) + " " + fmtHz (midiToHz (r.midi));
        }
        out.push_back (info);
    });
    return out;
}

bool parseAccents (const std::string& text, AccentLine& out)
{
    AccentLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readAccents (token);
        if (r.status != 0) return;
        for (auto a : r.acc) if (l.size < maxSteps) l.steps[(size_t) l.size++] = a;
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
        TokenInfo info { token, false, {} };
        const auto r = readAccents (token);
        if (r.status != 0) { info.what = r.why; out.push_back (info); return; }
        std::string w;
        for (auto a : r.acc)
        {
            if (! w.empty()) w += ", ";
            if (count++ >= maxSteps) { w += "(beyond 64, ignored)"; break; }
            w += a == Accent::strong ? "strong" : a == Accent::weak ? "weak" : "normal";
        }
        info.ok = true;
        info.what = w;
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

double resonanceToQ (double r) { return 0.6 * std::pow (20.0, clampD (r, 0.0, 1.0)); }

double accentQFactor (Accent a, double amount)
{
    amount = clampD (amount, 0.0, 1.0);
    if (a == Accent::strong) return 1.0 + 2.0 * amount;
    if (a == Accent::weak)   return 1.0 - 0.5 * amount;
    return 1.0;
}

double accentGain (Accent a, double amount)
{
    amount = clampD (amount, 0.0, 1.0);
    if (a == Accent::strong) return std::pow (10.0, 3.0 * amount / 20.0);
    if (a == Accent::weak)   return std::pow (10.0, -3.0 * amount / 20.0);
    return 1.0;
}

double levelToHz (double level, double closedHz, double openHz)
{
    closedHz = std::max (minHz, closedHz);
    openHz = std::max (minHz, openHz);
    return closedHz * std::pow (openHz / closedHz, clampD (level, 0.0, 1.0));
}

double bandpassGain (double f, double fc, double q, double sr)
{
    // filtro TPT: equivalente analogico con la frequenza precompensata
    const double w = std::tan (pi * f / sr) / std::tan (pi * fc / sr);
    const double k = 1.0 / q;
    return k * w / std::sqrt ((1.0 - w * w) * (1.0 - w * w) + k * k * w * w);
}

// ------------------------------------------------------------------- Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    followLatency = std::max (1, (int) std::lround (followLatencyMs * sr / 1000.0));
    for (auto& c : ch) c.look.assign ((size_t) followLatency + 2, 0.0);
    // analisi a circa 24 kHz
    const int dec = std::max (1, (int) std::lround (sr / 24000.0));
    decPhase = 0;
    const double asr = sr / dec;
    yinTauMax = (int) std::ceil (asr / 60.0);
    yinTauMin = std::max (2, (int) std::floor (asr / 2000.0));
    yinW = (int) std::lround (0.020 * asr);
    hopLen = std::max (16, (int) std::lround (0.0053 * asr));
    pBuf.assign ((size_t) (yinW + yinTauMax + 2), 0.0);
    frame.assign (pBuf.size(), 0.0);
    yinD.assign ((size_t) yinTauMax + 2, 0.0);
    stepStarts.reserve (256);
    onsets.reserve (256);
    latMix = 0.0;
    freshStart = true;
    reset();
}

void Engine::reset()
{
    for (auto& c : ch)
    {
        c.ic1 = c.ic2 = 0.0;
        std::fill (c.look.begin(), c.look.end(), 0.0);
        c.lookPos = 0;
    }
    std::fill (pBuf.begin(), pBuf.end(), 0.0);
    pPos = pFill = 0; decPrev = decLp = 0.0; decPhase = 0; hopCount = 0;
    pitchHz = 0.0; pitchLog2 = pitchTargetLog2 = 0.0; levelEnv = 0.0;
    curLog2 = std::log2 (1000.0); curQ = 1.0; curGain = 1.0;
    wetW = 0.0;   // latMix resta: dipende solo dal modo, che reset() non cambia
    stepFromLog2 = stepToLog2 = curLog2; stepGlide = false; stepAccent = Accent::normal;
    fastEnv = slowEnv = 0.0; sinceOnset = 1 << 30; holdoff = 0; curveX = 1.0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    activeLatency = 0;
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

double Engine::analysePitch()
{
    // frame in ordine cronologico
    const int N = (int) pBuf.size();
    for (int i = 0; i < N; ++i) frame[(size_t) i] = pBuf[(size_t) ((pPos + i) % N)];
    double energy = 0.0;
    for (int i = 0; i < N; ++i) energy += frame[(size_t) i] * frame[(size_t) i];
    if (energy / N < 1e-7) return -1.0;   // sotto circa -70 dBFS: niente nota

    const int W = yinW;
    yinD[0] = 1.0;
    double cum = 0.0;
    int best = -1;
    for (int tau = 1; tau <= yinTauMax; ++tau)
    {
        double d = 0.0;
        const double* a = frame.data();
        const double* b = frame.data() + tau;
        for (int j = 0; j < W; ++j) { const double v = a[j] - b[j]; d += v * v; }
        cum += d;
        yinD[(size_t) tau] = cum > 0.0 ? d * tau / cum : 1.0;
    }
    const double thr = 0.15;
    for (int tau = yinTauMin; tau <= yinTauMax; ++tau)
        if (yinD[(size_t) tau] < thr)
        {
            while (tau + 1 <= yinTauMax && yinD[(size_t) tau + 1] < yinD[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    if (best < 0)
    {
        double mn = 1e9;
        for (int tau = yinTauMin; tau <= yinTauMax; ++tau)
            if (yinD[(size_t) tau] < mn) { mn = yinD[(size_t) tau]; best = tau; }
        if (mn > 0.35) return -1.0;
    }
    double t = best;
    if (best > 1 && best < yinTauMax)
    {
        const double s0 = yinD[(size_t) best - 1], s1 = yinD[(size_t) best], s2 = yinD[(size_t) best + 1];
        const double den = s0 - 2.0 * s1 + s2;
        if (std::abs (den) > 1e-12) t += 0.5 * (s0 - s2) / den;
    }
    const int dec = std::max (1, (int) std::lround (sr / 24000.0));
    return (sr / dec) / t;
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
    if (p.mode != lastMode) { stepValid = false; lastMode = p.mode; }

    const PosLine& line = p.mode == PosMode::notes ? notes : levels;
    auto posLog2 = [&] (int64_t k)
    {
        if (line.size <= 0) return std::log2 (levelToHz (p.pedal, p.closedHz, p.openHz));
        int64_t i = k % line.size;
        if (i < 0) i += line.size;
        const double v = line.steps[(size_t) i].value;
        return std::log2 (p.mode == PosMode::notes ? v : levelToHz (v, p.closedHz, p.openHz));
    };
    auto glideOf = [&] (int64_t k)
    {
        if (line.size <= 0) return false;
        int64_t i = k % line.size;
        if (i < 0) i += line.size;
        return line.steps[(size_t) i].glide;
    };
    auto accentOf = [&] (int64_t k)
    {
        if (accents.size <= 0) return Accent::normal;
        int64_t i = k % accents.size;
        if (i < 0) i += accents.size;
        return accents.steps[(size_t) i];
    };
    // valori del passo corrente: da dove parte, dove arriva, se scivola, accento
    auto enterStep = [&]()
    {
        const bool rest = times.steps[(size_t) curTime].rest;
        if (rest)
        {
            stepFromLog2 = stepToLog2 = posLog2 (curNonRest - 1);
            stepGlide = false;
            stepAccent = Accent::normal;
        }
        else
        {
            stepToLog2 = posLog2 (curNonRest);
            stepFromLog2 = posLog2 (curNonRest - 1);
            stepGlide = glideOf (curNonRest);
            stepAccent = accentOf (curNonRest);
        }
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
    const double fastA = 1.0 - std::exp (-1.0 / (0.0005 * sr)), fastR = 1.0 - std::exp (-1.0 / (0.015 * sr));
    const double slowA = 1.0 - std::exp (-1.0 / (0.040 * sr)), slowR = 1.0 - std::exp (-1.0 / (0.250 * sr));
    const double onsetFloor = std::pow (10.0, -55.0 / 20.0);
    const double sensRatio = std::pow (10.0, clampD (p.sensitivityDb, 1.0, 40.0) / 20.0);
    const int holdoffLen = (int) std::lround (0.040 * sr);
    const double curveLen = std::max (1.0, p.curveMs * sr / 1000.0);
    const double freqSmooth = 1.0 - std::exp (-1.0 / (0.0015 * sr));
    const double qSmooth = 1.0 - std::exp (-1.0 / (0.003 * sr));
    const double wSmooth = 1.0 - std::exp (-1.0 / (0.010 * sr));
    const double pitchSmooth = 1.0 - std::exp (-1.0 / (0.008 * sr));
    const double maxLog2 = std::log2 (0.45 * sr), minLog2 = std::log2 (minHz);
    const double baseQ = resonanceToQ (p.resonance);
    const double ratioLog2 = std::log2 (clampD (p.ratio, 0.125, 16.0));
    const double pedalLog2 = std::log2 (levelToHz (p.pedal, p.closedHz, p.openHz));
    const double depth = clampD (p.curveDepthOct, 0.0, 6.0);
    const double glideFrac = clampD (p.glide, 0.01, 1.0);
    const int dec = std::max (1, (int) std::lround (sr / 24000.0));
    const double decC = 1.0 - std::exp (-2.0 * pi * std::min (0.4 * sr / dec, 6000.0) / sr);
    const bool follow = p.mode == PosMode::follow;
    activeLatency = follow ? followLatency : 0;
    if (freshStart) { latMix = follow ? 1.0 : 0.0; freshStart = false; }
    const int lookLen = (int) ch[0].look.size();
    const double mix = clampD (p.mix, 0.0, 1.0);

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
        const bool patternOn = running && p.usePattern && times.size > 0;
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

        // ---- ingresso, ritardo per "segue la nota", analisi della nota
        if (std::abs ((follow ? 1.0 : 0.0) - latMix) < 1e-7) latMix = follow ? 1.0 : 0.0;
        else latMix += ((follow ? 1.0 : 0.0) - latMix) * wSmooth;
        double xin[maxChannels] = {};
        double mono = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            auto& C = ch[(size_t) c];
            const double x = io[c][n];
            mono += x;
            C.lookPos = (C.lookPos + 1) % lookLen;
            C.look[(size_t) C.lookPos] = x;
            const double xd = C.look[(size_t) ((C.lookPos - followLatency + lookLen * 4) % lookLen)];
            xin[c] = x + latMix * (xd - x);
        }
        mono /= numChannels;

        if (follow)
        {
            decLp += (mono - decLp) * decC;
            if (++decPhase >= dec)
            {
                decPhase = 0;
                pBuf[(size_t) pPos] = decLp;
                pPos = (pPos + 1) % (int) pBuf.size();
                if (pFill < (int) pBuf.size()) ++pFill;
                if (++hopCount >= hopLen && pFill >= (int) pBuf.size())
                {
                    hopCount = 0;
                    const double f = analysePitch();
                    if (f > 0.0)
                    {
                        pitchTargetLog2 = std::log2 (f);
                        if (pitchHz <= 0.0) pitchLog2 = pitchTargetLog2;
                        pitchHz = f;
                    }
                }
            }
            if (pitchHz > 0.0) pitchLog2 += (pitchTargetLog2 - pitchLog2) * pitchSmooth;
        }

        // ---- attacchi (sul suono che passa nel filtro)
        double monoIn = 0.0;
        for (int c = 0; c < numChannels; ++c) monoIn += std::abs (xin[c]);
        monoIn /= numChannels;
        fastEnv += (monoIn - fastEnv) * (monoIn > fastEnv ? fastA : fastR);
        slowEnv += (monoIn - slowEnv) * (monoIn > slowEnv ? slowA : slowR);
        if (holdoff > 0) --holdoff;
        if (holdoff == 0 && fastEnv > onsetFloor && fastEnv > sensRatio * std::max (slowEnv, 1e-9))
        {
            sinceOnset = 0;
            holdoff = holdoffLen;
            if (onsets.size() < onsets.capacity()) onsets.push_back (n);
        }
        curveX = std::min (1.0, (double) sinceOnset / curveLen);
        if (sinceOnset < (1 << 30)) ++sinceOnset;

        // ---- posizione del pedale
        double target;
        Accent acc = Accent::normal;
        if (follow)
            target = pitchHz > 0.0 ? pitchLog2 + ratioLog2 : std::log2 (std::sqrt (std::max (minHz, p.closedHz) * std::max (minHz, p.openHz)));
        else if (! patternOn)
            target = pedalLog2;
        else
        {
            if (stepGlide)
            {
                const double frac = clampD ((q - stepStartQ) / (glideFrac * stepLenQ), 0.0, 1.0);
                target = stepFromLog2 + (stepToLog2 - stepFromLog2) * frac;
            }
            else target = stepToLog2;
        }
        if (patternOn) acc = stepAccent;
        if (p.curveOn) target += (curveValue (curve, curveX) - 1.0) * depth;
        target = clampD (target, minLog2, maxLog2);
        curLog2 += (target - curLog2) * freqSmooth;
        curQ += (baseQ * accentQFactor (acc, p.accent) - curQ) * qSmooth;
        curGain += (accentGain (acc, p.accent) - curGain) * qSmooth;

        // ---- filtro
        const double fc = std::exp2 (curLog2);
        const double g = std::tan (pi * fc / sr);
        const double k = 1.0 / std::max (0.3, curQ);
        const double a1 = 1.0 / (1.0 + g * (g + k));
        const double a2 = g * a1, a3 = g * a2;

        wetW += ((running ? 1.0 : 0.0) - wetW) * wSmooth;
        const double w = wetW * mix;
        for (int c = 0; c < numChannels; ++c)
        {
            auto& C = ch[(size_t) c];
            const double x = xin[c];
            const double v3 = x - C.ic2;
            const double v1 = a1 * C.ic1 + a2 * v3;
            const double v2 = C.ic2 + a2 * C.ic1 + a3 * v3;
            C.ic1 = 2.0 * v1 - C.ic1;
            C.ic2 = 2.0 * v2 - C.ic2;
            if (! std::isfinite (C.ic1) || ! std::isfinite (C.ic2)) { C.ic1 = C.ic2 = 0.0; }
            const double wet = k * v1 * curGain * p.outGain;
            io[c][n] = (float) (x + w * (wet - x));
        }
    }

    clockQ += numSamples * dq;
    viewStepIdx.store (running && p.usePattern && times.size > 0 ? curTime : -1, std::memory_order_relaxed);
    const bool restNow = times.size > 0 && times.steps[(size_t) curTime].rest;
    const int64_t kPos = restNow ? curNonRest - 1 : curNonRest;
    if (running && p.usePattern && times.size > 0 && line.size > 0 && ! follow)
    {
        int64_t i = kPos % line.size; if (i < 0) i += line.size;
        viewPosIdx.store ((int) i, std::memory_order_relaxed);
    }
    else viewPosIdx.store (-1, std::memory_order_relaxed);
    if (running && p.usePattern && times.size > 0 && accents.size > 0 && ! restNow)
    {
        int64_t i = curNonRest % accents.size; if (i < 0) i += accents.size;
        viewAccIdx.store ((int) i, std::memory_order_relaxed);
    }
    else viewAccIdx.store (-1, std::memory_order_relaxed);
    viewFreqVal.store (std::exp2 (curLog2), std::memory_order_relaxed);
    viewQVal.store (curQ, std::memory_order_relaxed);
    viewPitchVal.store (follow ? pitchHz : 0.0, std::memory_order_relaxed);
    viewCurveX.store (p.curveOn ? curveX : -1.0, std::memory_order_relaxed);
}

} // namespace wah
