#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

// M_PI non c'e' in <cmath> con il compilatore di Windows (MSVC): stesso valore.
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace spettro
{

namespace
{
    constexpr double twoPi = 6.283185307179586476925286766559;

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }

    int64_t posMod (int64_t a, int64_t b)
    {
        const int64_t m = a % b;
        return m < 0 ? m + b : m;
    }

    double wrapPi (double x)
    {
        x = std::fmod (x + M_PI, twoPi);
        if (x < 0) x += twoPi;
        return x - M_PI;
    }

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

    std::string quoted (const std::string& t) { return "'" + t + "'"; }

    std::string fmt16 (double v) { return formatSixteenths (v) + "/16"; }

    // ---------------------------------------------------------------- note

    struct NoteName { const char* word; int pc; };
    const NoteName noteNames[] = {
        { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "sol", 7 }, { "la", 9 }, { "si", 11 },
        { "c", 0 },  { "d", 2 },  { "e", 4 },  { "f", 5 },  { "g", 7 },   { "a", 9 },  { "b", 11 },
    };

    bool baseNote (const std::string& s, int& pc)
    {
        for (const auto& n : noteNames)
            if (s == n.word) { pc = n.pc; return true; }
        return false;
    }

    // 0 = valida; 1 = nome sconosciuto; 2 = alterazione ripetuta o strana.
    // octaveIgnored: c'era un numero d'ottava in coda.
    int parseNote (std::string s, int& pc, bool& octaveIgnored)
    {
        octaveIgnored = false;
        while (! s.empty() && (std::isdigit ((unsigned char) s.back()) || s.back() == '-'))
        {
            s.pop_back();
            octaveIgnored = true;
        }
        if (s.empty()) return 1;
        if (baseNote (s, pc)) return 0;
        int shift = 0;
        int accidentals = 0;
        while (s.size() > 1 && (s.back() == '#' || s.back() == 'b'))
        {
            // "b" finale: prova prima a leggerlo come nome (es. "b" = Si)
            int tmp;
            if (baseNote (s, tmp)) break;
            shift += s.back() == '#' ? 1 : -1;
            s.pop_back();
            ++accidentals;
        }
        if (accidentals > 1) return 2;
        if (! baseNote (s, pc)) return 1;
        pc = (pc + shift + 12) % 12;
        return 0;
    }
}

const char* noteName (int pc)
{
    static const char* names[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    return names[(pc % 12 + 12) % 12];
}

// ---------------------------------------------------------------- testo

bool parseTimes (const std::string& text, TimeLine& out)
{
    TimeLine t;
    double sum = 0.0;
    bool full = false;
    forEachToken (text, true, [&] (const std::string& token)
    {
        if (full || t.size >= maxSteps) return;
        std::string s = token;
        bool triplet = false, rest = false;
        while (! s.empty() && (s.back() == 't' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : rest;
            if (flag) return;
            flag = true;
            s.pop_back();
        }
        double v = 0.0;
        if (! parseNumber (s, v) || ! std::isfinite (v) || v <= 0.0) return;
        if (triplet) v *= 2.0 / 3.0;
        v = clampD (v, minValue16, maxValue16);
        if (sum + v > maxSum16 + 1e-9) { full = true; return; }
        t.steps[(size_t) t.size++] = { v, rest };
        sum += v;
    });
    if (t.size == 0) return false;
    out = t;
    return true;
}

bool parseChord (const std::string& text, Chord& out)
{
    Chord c;
    forEachToken (text, true, [&] (const std::string& token)
    {
        if (c.size >= maxChord) return;
        int pc; bool oct;
        if (parseNote (token, pc, oct) != 0) return;
        for (int i = 0; i < c.size; ++i) if (c.pcs[(size_t) i] == pc) return;   // doppione
        c.pcs[(size_t) c.size++] = pc;
    });
    if (c.size == 0) return false;
    out = c;
    return true;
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
        bool triplet = false, rest = false, repeated = false;
        char repeatedChar = 0;
        while (! s.empty() && (s.back() == 't' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : rest;
            if (flag) { repeated = true; repeatedChar = s.back(); break; }
            flag = true;
            s.pop_back();
        }
        double v = 0.0;
        if (repeated)
            info.what = quoted (token) + ": suffix " + std::string (1, repeatedChar) + " repeated";
        else if (! s.empty() && s.back() == 'r')
            info.what = quoted (token) + ": r is not used in Spectrum (a snapshot does not go in reverse)";
        else if (s.find ('~') != std::string::npos)
            info.what = quoted (token) + ": ~ (glide) is not used here, the transition is set with Transition";
        else if (s.empty())
            info.what = quoted (token) + ": number missing";
        else if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            char bad = 0;
            for (char c : s)
                if (! (std::isdigit ((unsigned char) c) || c == '.' || c == '/')) { bad = c; break; }
            if (bad != 0)
                info.what = quoted (token) + ": letter '" + std::string (1, bad) + "' not recognised, here t and s apply";
            else if (s.find ('/') != std::string::npos)
                info.what = quoted (token) + ": fraction not valid";
            else
                info.what = quoted (token) + ": not a number";
        }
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
                info.what = rest ? "skip " + fmt16 (c) : "snapshot, holds " + fmt16 (c);
                if (c > v + 1e-12) info.what += " (minimum)";
                if (c < v - 1e-12) info.what += " (maximum)";
            }
        }
        out.push_back (info);
    });
    return out;
}

std::vector<TokenInfo> describeChord (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    std::array<bool, 12> seen {};
    forEachToken (text, true, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        int pc; bool oct;
        const int r = parseNote (token, pc, oct);
        if (r == 0)
        {
            if (seen[(size_t) pc])
                info.what = quoted (token) + std::string (": ") + noteName (pc) + " is already in the chord";
            else if (count >= maxChord)
                info.what = quoted (token) + ": beyond 12 notes, ignored";
            else
            {
                seen[(size_t) pc] = true;
                ++count;
                info.ok = true;
                info.what = noteName (pc);
                // Nome scritto diverso da quello mostrato (Mi# = Fa, Reb = Do#): lo si dice.
                static const int naturalOf[12] = { 0, 0, 2, 4, 4, 5, 5, 7, 9, 9, 11, 11 };
                std::string base = token;
                while (! base.empty() && (std::isdigit ((unsigned char) base.back()) || base.back() == '-')) base.pop_back();
                int basePc = -1;
                while (! base.empty() && ! baseNote (base, basePc) && (base.back() == '#' || base.back() == 'b')) base.pop_back();
                if (baseNote (base, basePc) && basePc != naturalOf[pc])
                    info.what += " (written " + token + ")";
                if (oct) info.what += " (the octave does not count)";
            }
        }
        else if (r == 2)
            info.what = quoted (token) + ": only one accidental per note (# or b)";
        else if (! token.empty() && std::isdigit ((unsigned char) token[0]))
            info.what = quoted (token) + ": note names go here (C D E... or Do Re Mi...)";
        else if (token == "s" || token == "t" || token == "r" || token.find ('~') != std::string::npos)
            info.what = quoted (token) + ": t, r, s and ~ are not used in the chord";
        else
            info.what = quoted (token) + ": note not recognised, use C D E F G A B (or Do Re Mi Fa Sol La Si) with # or b";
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

std::string formatSixteenths (double v)
{
    // Numero intero o misto, con le frazioni scritte come simboli: 8, 6½, 5⅓, ⅔.
    // Solo se non c'e' un simbolo: "6 1/12".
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
            char b[64];
            std::snprintf (b, sizeof b, "%lld/%lld", rn, rd);
            return w.empty() ? std::string (b) : w + " " + b;
        }
    }
    char b[64];
    std::snprintf (b, sizeof b, "%.2f", v);
    for (char* c = b; *c; ++c) if (*c == ',') *c = '.';
    return b;
}

double nearestChordFrequency (double f, const Chord& c)
{
    if (c.size <= 0 || f <= 0.0) return f;
    const double m = 69.0 + 12.0 * std::log2 (f / 440.0);
    const double base = std::floor (m);
    double best = m, bestD = 1e9;
    for (int d = -7; d <= 7; ++d)
    {
        const double cand = base + d;
        const int pc = (int) posMod ((int64_t) cand, 12);
        bool in = false;
        for (int i = 0; i < c.size; ++i) if (c.pcs[(size_t) i] == pc) { in = true; break; }
        if (in && std::abs (cand - m) < bestD) { bestD = std::abs (cand - m); best = cand; }
    }
    return 440.0 * std::pow (2.0, (best - 69.0) / 12.0);
}

// ---------------------------------------------------------------- FFT

void FFT::prepare (int size)
{
    n = size;
    int bits = 0;
    while ((1 << bits) < n) ++bits;
    rev.assign ((size_t) n, 0);
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev[(size_t) i] = r;
    }
    cosT.resize ((size_t) n / 2);
    sinT.resize ((size_t) n / 2);
    for (int k = 0; k < n / 2; ++k)
    {
        cosT[(size_t) k] = (float) std::cos (twoPi * k / n);
        sinT[(size_t) k] = (float) std::sin (twoPi * k / n);
    }
}

void FFT::transform (float* re, float* im, bool inverse) const
{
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
                const float c = cosT[(size_t) (j * step)];
                const float s = inverse ? sinT[(size_t) (j * step)] : -sinT[(size_t) (j * step)];
                const int a = i + j, b = a + half;
                const float vr = re[b] * c - im[b] * s;
                const float vi = re[b] * s + im[b] * c;
                re[b] = re[a] - vr; im[b] = im[a] - vi;
                re[a] += vr;        im[a] += vi;
            }
    }
}

// ---------------------------------------------------------------- Core

void Core::prepare (int fftSize, double sampleRate, int numChannels)
{
    N = fftSize;
    H = N / 4;
    bins = N / 2 + 1;
    sr = sampleRate;
    channels = std::min (maxChannels, std::max (1, numChannels));
    ringSize = 4 * N;
    fft.prepare (N);
    window.resize ((size_t) N);
    for (int i = 0; i < N; ++i)
        window[(size_t) i] = (float) std::sin (M_PI * i / N);   // radice della Hann periodica

    for (auto& c : chans)
    {
        c.inRing.assign ((size_t) ringSize, 0.0f);
        c.dryRing.assign ((size_t) ringSize, 0.0f);
        c.liveAcc.assign ((size_t) (2 * N), 0.0f);
        c.prevPhase.assign ((size_t) bins, 0.0f);
        c.track.bins.assign ((size_t) bins, 0);
        c.track.theta.assign ((size_t) bins, 0.0f);
        for (auto& v : c.voices)
        {
            v.mag.assign ((size_t) bins, 0.0f);
            v.freq.assign ((size_t) bins, 0.0f);
            v.rel.assign ((size_t) bins, 0.0f);
            v.peakOf.assign ((size_t) bins, 0);
            v.peakPhase.assign ((size_t) bins, 0.0f);
            v.peakFreq.assign ((size_t) bins, 0.0f);
            v.peakBins.assign ((size_t) bins, 0);
            v.acc.assign ((size_t) (2 * N), 0.0f);
            v.track.bins.assign ((size_t) bins, 0);
            v.track.theta.assign ((size_t) bins, 0.0f);
        }
    }
    for (auto* w : { &wRe, &wIm, &wRe2, &wIm2 }) w->assign ((size_t) N, 0.0f);
    for (auto* w : { &wMag, &wPhase, &wFreq, &oRe, &oIm, &wTarget }) w->assign ((size_t) bins, 0.0f);
    for (auto* w : { &wPeaks, &wOrder, &wRegionLo, &wRegionHi, &wPeakIdx }) w->assign ((size_t) bins, 0);
    wKeep.assign ((size_t) bins, 0);
    captures.reserve (64);

    // Punti del disegno, in scala logaritmica fra 30 Hz e 16 kHz.
    viewLo.resize (viewPoints);
    viewHi.resize (viewPoints);
    const double fHi = std::min (16000.0, sr * 0.45), fLo = 30.0;
    for (int i = 0; i < viewPoints; ++i)
    {
        const double a = fLo * std::pow (fHi / fLo, (double) i / viewPoints);
        const double b = fLo * std::pow (fHi / fLo, (double) (i + 1) / viewPoints);
        viewLo[(size_t) i] = (float) (a * N / sr);
        viewHi[(size_t) i] = (float) (b * N / sr);
    }
    reset();
}

void Core::reset()
{
    for (auto& c : chans)
    {
        std::fill (c.inRing.begin(), c.inRing.end(), 0.0f);
        std::fill (c.dryRing.begin(), c.dryRing.end(), 0.0f);
        std::fill (c.liveAcc.begin(), c.liveAcc.end(), 0.0f);
        std::fill (c.prevPhase.begin(), c.prevPhase.end(), 0.0f);
        c.track.count = 0;
        for (auto& v : c.voices) { v.active = false; v.track.count = 0; }
    }
    count = 0;
    pendingCount = 0;
    captures.clear();
    for (auto& v : liveView) v.store (-120.0f, std::memory_order_relaxed);
    for (auto& v : holdView) v.store (-120.0f, std::memory_order_relaxed);
}

double Core::Voice::envelope (int64_t s) const
{
    double e = 1.0;
    const int64_t a = s - t0;
    if (a < 0) return 0.0;
    if (a < fadeIn) e *= std::sin (0.5 * M_PI * (a + 0.5) / fadeIn);
    if (releasing)
    {
        const int64_t r = s - relStart;
        if (r >= relLen) return 0.0;
        if (r >= 0) e *= std::cos (0.5 * M_PI * (r + 0.5) / relLen);
    }
    return e;
}

void Core::pushGridPoint (int64_t inputSample, int step, int glideSamples)
{
    if (pendingCount >= maxPending) return;
    pendG[(size_t) pendingCount] = inputSample;
    pendStep[(size_t) pendingCount] = step;
    pendGlide[(size_t) pendingCount] = std::max (1, glideSamples);
    ++pendingCount;
}

void Core::releaseVoices (int fadeSamples)
{
    for (auto& c : chans)
        for (auto& v : c.voices)
            if (v.active && ! v.releasing)
            {
                v.releasing = true;
                v.relStart = count;
                v.relLen = std::max (1, fadeSamples);
            }
}

void Core::analyse (const std::vector<float>& ring, int64_t last, float* re, float* im) const
{
    const int64_t first = last - N + 1;
    for (int i = 0; i < N; ++i)
    {
        const int64_t s = first + i;
        const float v = s >= 0 && s > count - ringSize ? ring[(size_t) posMod (s, ringSize)] : 0.0f;
        re[i] = v * window[(size_t) i];
        im[i] = 0.0f;
    }
    fft.transform (re, im, false);
}

void Core::synthesize (float* re, float* im, float* acc, int64_t base)
{
    float* fr = wRe2.data();
    float* fi = wIm2.data();
    for (int k = 0; k < bins; ++k) { fr[k] = re[k]; fi[k] = im[k]; }
    for (int k = 1; k < N / 2; ++k) { fr[N - k] = re[k]; fi[N - k] = -im[k]; }
    fft.transform (fr, fi, true);
    const float scale = 0.5f / (float) N;
    const int64_t size2 = 2 * N;
    for (int i = 0; i < N; ++i)
        acc[(size_t) posMod (base + i, size2)] += fr[i] * window[(size_t) i] * scale;
}

void Core::updateView (std::array<std::atomic<float>, viewPoints>& view, const float* mag)
{
    // Normalizzazione: un seno di ampiezza 1 da' circa N/4 nel bin del picco.
    const float norm = 4.0f / (float) N;
    for (int i = 0; i < viewPoints; ++i)
    {
        const int a = std::max (1, (int) std::floor (viewLo[(size_t) i]));
        const int b = std::min (bins - 1, std::max (a, (int) std::ceil (viewHi[(size_t) i])));
        float m = 0.0f;
        for (int k = a; k <= b; ++k) m = std::max (m, mag[k]);
        const float db = m * norm > 1e-6f ? 20.0f * std::log10 (m * norm) : -120.0f;
        view[(size_t) i].store (db, std::memory_order_relaxed);
    }
}

void Core::transformFrame (const float* inRe, const float* inIm, const float* mag, const float* freq,
                           float* outRe, float* outIm, PeakTrack& track, const FrameParams& fp)
{
    const bool shift = (fp.chordOn && fp.chord.size > 0) || fp.stretchOn;
    if (! fp.strongOn && ! shift)
    {
        for (int k = 0; k < bins; ++k) { outRe[k] = inRe[k]; outIm[k] = inIm[k]; }
        track.count = 0;
        return;
    }
    for (int k = 0; k < bins; ++k) { outRe[k] = 0.0f; outIm[k] = 0.0f; }

    float maxMag = 0.0f;
    for (int k = 0; k < bins; ++k) maxMag = std::max (maxMag, mag[k]);
    if (maxMag <= 1e-9f) { track.count = 0; return; }
    const float thr = maxMag * 1e-5f;

    // 1. picchi
    int np = 0;
    for (int k = 1; k < bins - 1; ++k)
        if (mag[k] > thr && mag[k] > mag[k - 1] && mag[k] >= mag[k + 1])
            wPeaks[(size_t) np++] = k;
    if (np == 0) { track.count = 0; return; }

    // 2. regioni: fra due picchi il confine e' il minimo
    wRegionLo[0] = 0;
    for (int i = 0; i + 1 < np; ++i)
    {
        int b = wPeaks[(size_t) i];
        for (int k = wPeaks[(size_t) i] + 1; k <= wPeaks[(size_t) i + 1]; ++k)
            if (mag[k] < mag[b]) b = k;
        wRegionHi[(size_t) i] = b;
        wRegionLo[(size_t) i + 1] = b + 1;
    }
    wRegionHi[(size_t) np - 1] = bins - 1;

    // 3. quali picchi restano
    for (int i = 0; i < np; ++i) wKeep[(size_t) i] = 1;
    if (fp.strongOn && np > fp.strongN)
    {
        for (int i = 0; i < np; ++i) wOrder[(size_t) i] = i;
        const int keepN = std::max (1, fp.strongN);
        std::nth_element (wOrder.begin(), wOrder.begin() + (keepN - 1), wOrder.begin() + np,
                          [&] (int a, int b) { return mag[wPeaks[(size_t) a]] > mag[wPeaks[(size_t) b]]; });
        for (int i = 0; i < np; ++i) wKeep[(size_t) i] = 0;
        for (int i = 0; i < keepN; ++i) wKeep[(size_t) wOrder[(size_t) i]] = 1;
    }
    if (fp.strongOn)   // solo il lobo della componente, niente rumore intorno
        for (int i = 0; i < np; ++i)
        {
            wRegionLo[(size_t) i] = std::max (wRegionLo[(size_t) i], wPeaks[(size_t) i] - 3);
            wRegionHi[(size_t) i] = std::min (wRegionHi[(size_t) i], wPeaks[(size_t) i] + 3);
        }

    if (! shift)
    {
        for (int i = 0; i < np; ++i)
            if (wKeep[(size_t) i])
                for (int k = wRegionLo[(size_t) i]; k <= wRegionHi[(size_t) i]; ++k) { outRe[k] = inRe[k]; outIm[k] = inIm[k]; }
        track.count = 0;
        return;
    }

    // 4. frequenze d'arrivo
    const double binHz = sr / N;
    float maxKept = 0.0f;
    for (int i = 0; i < np; ++i)
        if (wKeep[(size_t) i]) maxKept = std::max (maxKept, mag[wPeaks[(size_t) i]]);
    for (int i = 0; i < np; ++i)
    {
        const int k = wPeaks[(size_t) i];
        double f = freq[k];
        if (! (f > 0.0 && f < sr * 0.5)) f = k * binHz;
        double t = f;
        if (fp.chordOn && fp.chord.size > 0)
            t = f * std::pow (nearestChordFrequency (f, fp.chord) / f, clampD (fp.chordAmount, 0.0, 1.0));
        wTarget[(size_t) i] = (float) t;
    }
    if (fp.stretchOn && std::abs (fp.stretch) > 1e-9)
    {
        double fref = 0.0;
        for (int i = 0; i < np; ++i)
            if (wKeep[(size_t) i] && mag[wPeaks[(size_t) i]] >= 0.1f * maxKept) { fref = wTarget[(size_t) i]; break; }
        if (fref > 0.0)
        {
            const double e = 1.0 + 0.5 * clampD (fp.stretch, -1.0, 1.0);
            for (int i = 0; i < np; ++i)
                wTarget[(size_t) i] = (float) (fref * std::pow (wTarget[(size_t) i] / fref, e));
        }
    }

    // 5. spostamento delle regioni, con la fase che segue la frequenza nuova
    int prev = 0;
    int nNew = 0;
    for (int i = 0; i < np; ++i)
    {
        if (! wKeep[(size_t) i]) continue;
        const int k = wPeaks[(size_t) i];
        double f = freq[k];
        if (! (f > 0.0 && f < sr * 0.5)) f = k * binHz;
        const double t = wTarget[(size_t) i];
        if (! (t > 0.0 && t < sr * 0.5)) continue;

        while (prev + 1 < track.count && std::abs (track.bins[(size_t) prev + 1] - k) <= std::abs (track.bins[(size_t) prev] - k))
            ++prev;
        double theta = 0.0;
        if (track.count > 0 && std::abs (track.bins[(size_t) prev] - k) <= 2)
            theta = track.theta[(size_t) prev];
        theta = wrapPi (theta + twoPi * (t - f) * H / sr);

        wPeakIdx[(size_t) nNew] = k;
        wFreq[(size_t) nNew] = (float) theta;   // spazio di lavoro per il nuovo tracciamento
        ++nNew;

        const int delta = (int) std::lround ((t - f) / binHz);
        const float c = (float) std::cos (theta), s = (float) std::sin (theta);
        for (int j = wRegionLo[(size_t) i]; j <= wRegionHi[(size_t) i]; ++j)
        {
            const int d = j + delta;
            if (d < 0 || d >= bins) continue;
            outRe[d] += inRe[j] * c - inIm[j] * s;
            outIm[d] += inRe[j] * s + inIm[j] * c;
        }
    }
    for (int i = 0; i < nNew; ++i)
    {
        track.bins[(size_t) i] = wPeakIdx[(size_t) i];
        track.theta[(size_t) i] = wFreq[(size_t) i];
    }
    track.count = nNew;
}

void Core::liveFrame (Chan& c, const FrameParams& fp)
{
    analyse (c.inRing, count, wRe.data(), wIm.data());
    const double binHz = sr / N;
    for (int k = 0; k < bins; ++k)
    {
        const float re = wRe[(size_t) k], im = wIm[(size_t) k];
        wMag[(size_t) k] = std::sqrt (re * re + im * im);
        const float ph = std::atan2 (im, re);
        const double dev = wrapPi ((double) ph - c.prevPhase[(size_t) k] - twoPi * k * H / N);
        c.prevPhase[(size_t) k] = ph;
        wPhase[(size_t) k] = (float) ((k + dev * N / (twoPi * H)) * binHz);   // frequenza istantanea
    }
    if (&c == &chans[0]) updateView (liveView, wMag.data());
    // wPhase qui contiene le frequenze istantanee; transformFrame usa wFreq come spazio suo.
    transformFrame (wRe.data(), wIm.data(), wMag.data(), wPhase.data(), oRe.data(), oIm.data(), c.track, fp);
    synthesize (oRe.data(), oIm.data(), c.liveAcc.data(), count + 1);
}

void Core::voiceFrame (Voice& v, int64_t base, const FrameParams& fp)
{
    const double dt = (double) (base - v.t0) / sr;
    for (int i = 0; i < v.numPeaks; ++i)
        wTarget[(size_t) i] = (float) wrapPi (v.peakPhase[(size_t) i] + twoPi * v.peakFreq[(size_t) i] * dt);
    for (int k = 0; k < bins; ++k)
    {
        if (v.numPeaks == 0) { wRe[(size_t) k] = wIm[(size_t) k] = 0.0f; continue; }
        const double ph = wTarget[(size_t) v.peakOf[(size_t) k]] + v.rel[(size_t) k];
        wRe[(size_t) k] = v.mag[(size_t) k] * (float) std::cos (ph);
        wIm[(size_t) k] = v.mag[(size_t) k] * (float) std::sin (ph);
    }
    transformFrame (wRe.data(), wIm.data(), v.mag.data(), v.freq.data(), oRe.data(), oIm.data(), v.track, fp);
    synthesize (oRe.data(), oIm.data(), v.acc.data(), base);
}

void Core::startVoice (Chan& c, int ch, int64_t g, int glide, const FrameParams& fp)
{
    const int64_t t0 = count + 1;   // = g + N: il punto della griglia nell'uscita

    Voice* target = nullptr;
    for (auto& v : c.voices) if (! v.active) { target = &v; break; }
    if (target == nullptr)
    {
        target = &c.voices[0];
        for (auto& v : c.voices) if (v.t0 < target->t0) target = &v;
    }
    for (auto& v : c.voices)
        if (&v != target && v.active && ! v.releasing)
        {
            v.releasing = true;
            v.relStart = t0;
            v.relLen = glide;
        }

    // Finestra che comincia sul punto della griglia, e la stessa spostata indietro di un
    // campione: dalla differenza di fase la frequenza vera di ogni componente. Lo
    // spostamento di un solo campione non esce dalla finestra (che vale zero ai bordi),
    // quindi la stima regge anche quando il suono comincia proprio sul punto della griglia.
    // Se il suono c'era gia' un salto prima, la stima viene poi raffinata con la
    // differenza di fase su un salto intero (molto piu' precisa).
    analyse (c.inRing, g + N - 1, wRe.data(), wIm.data());
    analyse (c.inRing, g + N - 2, wRe2.data(), wIm2.data());
    const double binHz = sr / N;
    Voice& v = *target;
    double e0 = 0.0;
    for (int k = 0; k < bins; ++k)
    {
        const float re = wRe[(size_t) k], im = wIm[(size_t) k];
        v.mag[(size_t) k] = std::sqrt (re * re + im * im);
        e0 += (double) re * re + (double) im * im;
        const double ph = std::atan2 (im, re);
        const double ph0 = std::atan2 (wIm2[(size_t) k], wRe2[(size_t) k]);
        const double dev = wrapPi (ph - ph0 - twoPi * k / N);
        wFreq[(size_t) k] = (float) ((k + dev * N / twoPi) * binHz);
        wPhase[(size_t) k] = (float) ph;
    }
    analyse (c.inRing, g + N - 1 - H, wRe2.data(), wIm2.data());
    double eH = 0.0;
    for (int k = 0; k < bins; ++k) eH += (double) wRe2[(size_t) k] * wRe2[(size_t) k] + (double) wIm2[(size_t) k] * wIm2[(size_t) k];
    // Il raffinamento vale solo per un suono stazionario: energia quasi uguale nelle due
    // finestre e correzione piccola rispetto all'incertezza della prima stima (3 Hz).
    if (e0 > 0.0 && std::abs (eH / e0 - 1.0) < 0.02)
    {
        const double tol = twoPi * 3.0 * H / sr;
        for (int k = 0; k < bins; ++k)
        {
            const double predicted = twoPi * wFreq[(size_t) k] * H / sr;
            const double measured = (double) wPhase[(size_t) k] - std::atan2 (wIm2[(size_t) k], wRe2[(size_t) k]);
            const double corr = wrapPi (measured - predicted);
            if (std::abs (corr) < tol)
                wFreq[(size_t) k] = (float) ((predicted + corr) * sr / (twoPi * H));
        }
    }

    // Componenti: picchi e regioni, con le fasi dei bin agganciate al loro picco.
    float maxMag = 0.0f;
    for (int k = 0; k < bins; ++k) maxMag = std::max (maxMag, v.mag[(size_t) k]);
    int np = 0;
    if (maxMag > 1e-9f)
    {
        const float thr = maxMag * 1e-5f;
        for (int k = 1; k < bins - 1; ++k)
            if (v.mag[(size_t) k] > thr && v.mag[(size_t) k] > v.mag[(size_t) k - 1] && v.mag[(size_t) k] >= v.mag[(size_t) k + 1])
                v.peakBins[(size_t) np++] = k;
    }
    v.numPeaks = np;
    if (np > 0)
    {
        int lo = 0;
        for (int i = 0; i < np; ++i)
        {
            int hi = bins - 1;
            if (i + 1 < np)
            {
                hi = v.peakBins[(size_t) i];
                for (int k = v.peakBins[(size_t) i] + 1; k <= v.peakBins[(size_t) i + 1]; ++k)
                    if (v.mag[(size_t) k] < v.mag[(size_t) hi]) hi = k;
            }
            const int pk = v.peakBins[(size_t) i];
            double f = wFreq[(size_t) pk];
            if (! (f > 0.0 && f < sr * 0.5)) f = pk * binHz;
            v.peakPhase[(size_t) i] = wPhase[(size_t) pk];
            v.peakFreq[(size_t) i] = (float) f;
            for (int k = lo; k <= hi; ++k)
            {
                v.peakOf[(size_t) k] = i;
                v.rel[(size_t) k] = (float) wrapPi ((double) wPhase[(size_t) k] - wPhase[(size_t) pk]);
                v.freq[(size_t) k] = (float) f;
            }
            lo = hi + 1;
        }
    }
    if (ch == 0) updateView (holdView, v.mag.data());

    v.active = true;
    v.releasing = false;
    v.t0 = t0;
    v.fadeIn = glide;
    v.track.count = 0;
    std::fill (v.acc.begin(), v.acc.end(), 0.0f);
    for (int j = 3; j >= 0; --j)
        voiceFrame (v, t0 - (int64_t) j * H, fp);
    for (int64_t s = t0 - 3 * H; s < t0; ++s)
        v.acc[(size_t) posMod (s, 2 * N)] = 0.0f;
    v.nextFrameAt = t0 + H;
}

void Core::processSample (const float* x, float* live, float* held, float* dry, float& holdPresence,
                          const FrameParams& fp, bool photoOn)
{
    const int64_t p = count;
    for (int ch = 0; ch < channels; ++ch)
    {
        auto& c = chans[(size_t) ch];
        const size_t w = (size_t) posMod (p, ringSize);
        c.inRing[w] = x[ch];
        c.dryRing[w] = x[ch];
    }

    if ((p + 1) % H == 0)
        for (int ch = 0; ch < channels; ++ch)
            liveFrame (chans[(size_t) ch], fp);

    while (pendingCount > 0 && pendG[0] + N - 1 <= p)
    {
        if (photoOn && pendG[0] + N - 1 == p)
        {
            for (int ch = 0; ch < channels; ++ch)
                startVoice (chans[(size_t) ch], ch, pendG[0], pendGlide[0], fp);
            if (captures.size() < captures.capacity())
                captures.push_back ({ quality, pendG[0], pendG[0] + N, pendStep[0] });
        }
        for (int i = 1; i < pendingCount; ++i)
        {
            pendG[(size_t) i - 1] = pendG[(size_t) i];
            pendStep[(size_t) i - 1] = pendStep[(size_t) i];
            pendGlide[(size_t) i - 1] = pendGlide[(size_t) i];
        }
        --pendingCount;
    }

    double presence = 0.0;
    const int64_t size2 = 2 * N;
    for (int ch = 0; ch < channels; ++ch)
    {
        auto& c = chans[(size_t) ch];
        const size_t r = (size_t) posMod (p, size2);
        live[ch] = c.liveAcc[r];
        c.liveAcc[r] = 0.0f;
        dry[ch] = p >= N ? c.dryRing[(size_t) posMod (p - N, ringSize)] : 0.0f;

        double h = 0.0;
        for (auto& v : c.voices)
        {
            if (! v.active || v.t0 > p) continue;
            while (p >= v.nextFrameAt)
            {
                voiceFrame (v, v.nextFrameAt, fp);
                v.nextFrameAt += H;
            }
            const double e = v.envelope (p);
            h += e * v.acc[r];
            v.acc[r] = 0.0f;
            if (ch == 0) presence += e;
            if (v.releasing && p - v.relStart >= v.relLen - 1) v.active = false;
        }
        held[ch] = (float) h;
    }
    holdPresence = (float) std::min (1.0, presence);
    ++count;
}

// ---------------------------------------------------------------- Engine

namespace
{
    int fineSize (double sr)
    {
        const double ideal = 2048.0 * sr / 48000.0;
        int n = 256;
        while (n * 2 <= ideal * std::sqrt (2.0)) n *= 2;
        return n;
    }
}

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    channels = std::min (maxChannels, std::max (1, numChannels));
    if (! fine) fine = std::make_unique<Core>();
    if (! fast) fast = std::make_unique<Core>();
    const int nf = fineSize (sr);
    fine->quality = Quality::fine;
    fast->quality = Quality::fast;
    fine->prepare (nf, sr, channels);
    fast->prepare (std::max (128, nf / 4), sr, channels);
    captures.reserve (128);
    reset();
}

void Engine::reset()
{
    if (fine) fine->reset();
    if (fast) fast->reset();
    clockQ = 0.0;
    clockValid = false;
    wasPlaying = false;
    stepsValid = false;
    running = true;
    pendingStart = false;
    originByStart = false;
    originQ = 0.0;
    sampleCount = 0;
    runEnv = 1.0;
    qualityInit = false;
    captures.clear();
    currentStep.store (-1, std::memory_order_relaxed);
}

int Engine::latencySamples (Quality q) const
{
    const Core* c = q == Quality::fine ? fine.get() : fast.get();
    return c != nullptr ? c->latency() : 0;
}

void Engine::process (float* const* io, int numChannels, int numSamples,
                      const Params& p, const Transport& t)
{
    captures.clear();
    fine->captures.clear();
    fast->captures.clear();
    numChannels = std::min (numChannels, channels);

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double spq = sr * 60.0 / bpm;
    const double dq = 1.0 / spq;
    const int fade10 = std::max (1, (int) std::lround (0.010 * sr));

    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25
                       : p.startQuant == StartQuant::bar ? std::max (0.25, t.barQ) : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    auto stopAll = [&]
    {
        fine->releaseVoices (fade10); fast->releaseVoices (fade10);
        fine->clearPending(); fast->clearPending();
    };
    auto restart = [&] (double fromQ)
    {
        running = false;
        pendingStart = true;
        startAtQ = quantized (fromQ);
    };

    const bool transportStarted = t.playing && ! wasPlaying;
    if (transportStarted) stepsValid = false;
    wasPlaying = t.playing;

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
    if (seenVersion != timesVersion) { seenVersion = timesVersion; stepsValid = false; }

    if (! p.run)
    {
        if (running || pendingStart) stopAll();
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
    if (p.refStart != originByStart) stepsValid = false;
    originByStart = p.refStart;

    // Fotografie spente: quelle in corso si spengono.
    if (! p.photoOn) stopAll();

    const int K = times.size;
    std::array<double, maxSteps> bounds {};
    double cycleQ = 0.0;
    for (int i = 0; i < K; ++i) { bounds[(size_t) i] = cycleQ; cycleQ += times.steps[(size_t) i].len16 / 4.0; }
    const bool gridOk = K > 0 && cycleQ > 0.0;

    auto stepCount = [&] (double qAbs) -> int64_t
    {
        const double q = p.refStart ? qAbs - originQ : qAbs;
        const double c = std::floor (q / cycleQ + 1e-9);
        const double r = q - c * cycleQ;
        int k = 0;
        while (k < K && bounds[(size_t) k] <= r + 1e-9) ++k;
        return (int64_t) c * K + k;   // k = 1..K: indice del passo + 1
    };
    if (! gridOk) stepsValid = false;
    else if (! stepsValid) { prevStep = stepCount (clockQ - dq); stepsValid = true; }

    FrameParams fp;
    fp.strongOn = p.strongOn;
    fp.strongN = std::max (1, std::min (32, p.strongN));
    fp.chordOn = p.chordOn;
    fp.chordAmount = p.chordAmount;
    fp.chord = chord;
    fp.stretchOn = p.stretchOn;
    fp.stretch = p.stretch;

    const double qTarget = p.quality == Quality::fast ? 1.0 : 0.0;
    if (! qualityInit) { qualityMix = qTarget; qualityInit = true; }
    activeQuality = p.quality;
    const double qStep = 1.0 / std::max (1.0, 0.020 * sr);
    const double rStep = 1.0 / (double) fade10;
    const double mix = clampD (p.photoMix, 0.0, 1.0);

    for (int n = 0; n < numSamples; ++n)
    {
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart)
                originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            if (gridOk) { prevStep = stepCount (q - dq); stepsValid = true; }
        }

        if (gridOk && stepsValid)
        {
            const int64_t s = stepCount (q);
            if (running && p.photoOn)
                for (int64_t k = prevStep + 1, fired = 0; k <= s && fired < 4; ++k, ++fired)
                {
                    const int idx = (int) posMod (k - 1, K);
                    currentStep.store (idx, std::memory_order_relaxed);
                    const auto& st = times.steps[(size_t) idx];
                    if (st.rest) continue;
                    const int glide = std::max ((int) std::lround (0.001 * sr),
                                                (int) std::lround (clampD (p.photoGlide, 0.0, 1.0) * st.len16 / 4.0 * spq));
                    fine->pushGridPoint (sampleCount, idx, glide);
                    fast->pushGridPoint (sampleCount, idx, glide);
                }
            prevStep = s;
        }

        float x[maxChannels] = {};
        for (int ch = 0; ch < channels; ++ch) x[ch] = io[std::min (ch, numChannels - 1)][n];

        float lf[maxChannels], hf[maxChannels], df[maxChannels], ls[maxChannels], hs[maxChannels], ds[maxChannels];
        float pf = 0.0f, ps = 0.0f;
        fine->processSample (x, lf, hf, df, pf, fp, p.photoOn);
        fast->processSample (x, ls, hs, ds, ps, fp, p.photoOn);

        runEnv = p.run ? std::min (1.0, runEnv + rStep) : std::max (0.0, runEnv - rStep);
        qualityMix = qualityMix < qTarget ? std::min (qTarget, qualityMix + qStep) : std::max (qTarget, qualityMix - qStep);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto out = [&] (float live, float held, float dryv, float pres)
            {
                const double eff = p.photoOn ? live * (1.0 - mix * pres) + mix * held : live;
                const double wet = p.dryGain * dryv + p.wetGain * eff;
                return runEnv * wet + (1.0 - runEnv) * dryv;
            };
            const double a = qualityMix < 1.0 ? out (lf[ch], hf[ch], df[ch], pf) : 0.0;
            const double b = qualityMix > 0.0 ? out (ls[ch], hs[ch], ds[ch], ps) : 0.0;
            io[ch][n] = (float) ((1.0 - qualityMix) * a + qualityMix * b);
        }
        ++sampleCount;
    }
    clockQ += numSamples * dq;
    if (! running) currentStep.store (-1, std::memory_order_relaxed);

    for (const auto& c : fine->captures) if (captures.size() < captures.capacity()) captures.push_back (c);
    for (const auto& c : fast->captures) if (captures.size() < captures.capacity()) captures.push_back (c);
}

} // namespace spettro
