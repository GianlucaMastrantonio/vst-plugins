#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace frammenti
{

namespace
{
    bool isZero (double x) { return ! (x < 0.0) && ! (x > 0.0); }
    bool isWhole (double x) { return isZero (x - std::floor (x)); }
}


// =================================================================== utilita'

namespace
{
    std::string lower (std::string s)
    {
        for (auto& c : s) c = (char) std::tolower ((unsigned char) c);
        return s;
    }

    std::string trim (const std::string& s)
    {
        size_t a = 0, b = s.size();
        while (a < b && std::isspace ((unsigned char) s[a])) ++a;
        while (b > a && std::isspace ((unsigned char) s[b - 1])) --b;
        return s.substr (a, b - a);
    }

    std::string quoted (const std::string& t) { return "'" + t + "'"; }

    long long gcdll (long long a, long long b)
    {
        a = std::llabs (a); b = std::llabs (b);
        while (b != 0) { const long long t = a % b; a = b; b = t; }
        return a;
    }

    std::string fmtNum (double v, int decimals)
    {
        char buf[64];
        std::snprintf (buf, sizeof buf, "%.*f", decimals, v);
        std::string s (buf);
        if (s.find ('.') != std::string::npos)
        {
            while (! s.empty() && s.back() == '0') s.pop_back();
            if (! s.empty() && s.back() == '.') s.pop_back();
        }
        for (auto& c : s) if (c == ',') c = '.';
        return s;
    }

    double monoAt (const SampleData& s, int64_t i)
    {
        if (i < 0 || i >= s.length()) return 0.0;
        double v = 0.0;
        for (const auto& c : s.ch) v += c[(size_t) i];
        return v / (double) std::max (1, s.channels());
    }

    std::vector<float> monoOf (const SampleData& s, int64_t a, int64_t b)
    {
        a = std::max<int64_t> (0, a); b = std::min (s.length(), b);
        std::vector<float> m ((size_t) std::max<int64_t> (0, b - a), 0.0f);
        const float k = 1.0f / (float) std::max (1, s.channels());
        for (const auto& c : s.ch)
            for (int64_t i = a; i < b; ++i) m[(size_t) (i - a)] += c[(size_t) i] * k;
        return m;
    }

    // Interpolazione di Hermite a 4 punti; fuori dai bordi vale zero.
    inline float hermite (const float* d, int64_t len, double pos)
    {
        const int64_t i = (int64_t) std::floor (pos);
        const float t = (float) (pos - (double) i);
        auto at = [&] (int64_t k) { return (k >= 0 && k < len) ? d[k] : 0.0f; };
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        if (t <= 0.0f) return y1;
        const float c0 = y1;
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }
}

bool parseNumber (const std::string& text, double& out)
{
    std::string s = trim (text);
    for (auto& c : s) if (c == ',') c = '.';
    if (s.empty()) return false;
    char* end = nullptr;
    const double v = std::strtod (s.c_str(), &end);
    if (end == s.c_str() || *end != '\0' || ! std::isfinite (v)) return false;
    out = v;
    return true;
}

bool parseDuration16 (const std::string& text, double& out, std::string& why)
{
    std::string s = lower (trim (text));
    const std::string orig = trim (text);
    if (s.empty()) { why = "length missing"; return false; }
    bool triplet = false;
    if (s.back() == 't') { triplet = true; s.pop_back(); }
    if (! s.empty() && s.back() == 't') { why = quoted (orig) + ": t repeated"; return false; }
    double v = 0.0;
    const auto slash = s.find ('/');
    if (slash != std::string::npos)
    {
        double a = 0.0, b = 0.0;
        if (! parseNumber (s.substr (0, slash), a) || ! parseNumber (s.substr (slash + 1), b) || isZero (b))
        { why = quoted (orig) + ": fraction not valid, write for example 1/2"; return false; }
        v = a / b;
    }
    else if (! parseNumber (s, v))
    {
        for (char c : s)
        {
            if (c == 'r') { why = quoted (orig) + ": r (reverse) is not used here, choose the direction in the 'repeats' column"; return false; }
            if (c == 's') { why = quoted (orig) + ": s (silence) is not used here"; return false; }
            if (c == '~') { why = quoted (orig) + ": ~ (glide) is not used here"; return false; }
            if (std::isalpha ((unsigned char) c)) { why = quoted (orig) + ": letter '" + std::string (1, c) + "' not recognised, use only t for the triplet"; return false; }
        }
        why = quoted (orig) + ": not a number";
        return false;
    }
    if (triplet) v *= 2.0 / 3.0;
    if (v <= 0.0) { why = quoted (orig) + ": must be greater than zero"; return false; }
    if (v < minDur16 || v > maxDur16) { why = quoted (orig) + ": out of range (from 1/16 to 256 sixteenths)"; return false; }
    out = v;
    return true;
}

std::string formatSixteenths (double v)
{
    struct Glyph { int n, d; const char* s; };
    static const Glyph glyphs[] = {
        { 1, 2, "\xC2\xBD" }, { 1, 3, "\xE2\x85\x93" }, { 2, 3, "\xE2\x85\x94" }, { 1, 4, "\xC2\xBC" }, { 3, 4, "\xC2\xBE" },
        { 1, 5, "\xE2\x85\x95" }, { 2, 5, "\xE2\x85\x96" }, { 3, 5, "\xE2\x85\x97" }, { 4, 5, "\xE2\x85\x98" },
        { 1, 6, "\xE2\x85\x99" }, { 5, 6, "\xE2\x85\x9A" },
        { 1, 8, "\xE2\x85\x9B" }, { 3, 8, "\xE2\x85\x9C" }, { 5, 8, "\xE2\x85\x9D" }, { 7, 8, "\xE2\x85\x9E" } };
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

bool parseKey (const std::string& text, int& out, std::string& why)
{
    const std::string orig = trim (text);
    std::string s = lower (orig);
    if (s.empty()) { why = "note missing"; return false; }
    double num = 0.0;
    if (parseNumber (s, num))
    {
        if (! isWhole (num) || num < 0 || num > 127) { why = quoted (orig) + ": MIDI number between 0 and 127"; return false; }
        out = (int) num;
        return true;
    }
    struct Name { const char* n; int pc; };
    static const Name names[] = { { "sol", 7 }, { "do", 0 }, { "re", 2 }, { "mi", 4 }, { "fa", 5 }, { "la", 9 }, { "si", 11 },
                                  { "c", 0 }, { "d", 2 }, { "e", 4 }, { "f", 5 }, { "g", 7 }, { "a", 9 }, { "b", 11 } };
    int pc = -1; size_t used = 0;
    for (const auto& nm : names)
    {
        const size_t L = std::string (nm.n).size();
        if (s.compare (0, L, nm.n) == 0) { pc = nm.pc; used = L; break; }
    }
    if (pc < 0) { why = quoted (orig) + ": note not recognised, write for example C3, F#2, Bb1 or a MIDI number"; return false; }
    std::string rest = s.substr (used);
    while (! rest.empty() && (rest[0] == '#' || rest[0] == 'b'))
    {
        // 'b' come bemolle solo se seguita da un'altra cifra o segno (sib1, bb2)
        pc += rest[0] == '#' ? 1 : -1;
        rest.erase (0, 1);
    }
    double oct = 0.0;
    if (rest.empty() || ! parseNumber (rest, oct) || ! isWhole (oct))
    { why = quoted (orig) + ": octave missing, for example C3 (60 in Ableton)"; return false; }
    const int midi = ((int) oct + 2) * 12 + pc;
    if (midi < 0 || midi > 127) { why = quoted (orig) + ": note outside the MIDI keyboard"; return false; }
    out = midi;
    return true;
}

std::string keyName (int key)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return std::string (names[((key % 12) + 12) % 12]) + std::to_string (key / 12 - 2);
}

// ===================================================================== suono

void quantize24 (SampleData& s)
{
    for (auto& c : s.ch)
        for (auto& v : c)
        {
            const double x = std::isfinite (v) ? (double) v : 0.0;
            const double q = std::max (-8388608.0, std::min (8388607.0, std::round (x * 8388608.0)));
            v = (float) (q / 8388608.0);   // esatto in float
        }
}

int64_t snapToZero (const SampleData& s, int64_t frame, double searchMs)
{
    const int64_t len = s.length();
    if (len < 2) return std::max<int64_t> (0, std::min (frame, len));
    frame = std::max<int64_t> (0, std::min (frame, len));
    const int64_t w = (int64_t) std::llround (searchMs * s.sampleRate / 1000.0);
    int64_t best = -1; double bestD = 1e300;
    for (int64_t i = std::max<int64_t> (1, frame - w); i <= std::min (len - 1, frame + w); ++i)
    {
        const double a = monoAt (s, i - 1), b = monoAt (s, i);
        if ((a <= 0.0 && b > 0.0) || (a >= 0.0 && b < 0.0) || isZero (a))
        {
            const int64_t cand = std::abs (a) <= std::abs (b) ? i - 1 : i;
            const double d = (double) std::llabs (cand - frame);
            if (d < bestD) { bestD = d; best = cand; }
        }
    }
    if (frame == len) return best >= 0 && best >= len - 1 ? len : (best >= 0 ? best : len);
    return best >= 0 ? best : frame;
}

// ================================================================ altezza

double estimatePitch (const std::vector<float>& x, double sr, int64_t center, int window)
{
    const int W = window / 2;                       // finestra d'integrazione
    const int tauMin = (int) (sr / 1000.0), tauMax = std::min (W, (int) (sr / 70.0));
    const int64_t a = center - W;
    if (a < 0 || a + W + tauMax >= (int64_t) x.size()) return 0.0;
    double energy = 0.0;
    for (int j = 0; j < W; ++j) energy += (double) x[(size_t) (a + j)] * x[(size_t) (a + j)];
    if (energy / W < 1e-7) return 0.0;
    std::vector<double> d ((size_t) tauMax + 1, 0.0);
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double sum = 0.0;
        const float* p = x.data() + a;
        for (int j = 0; j < W; ++j) { const double df = (double) p[j] - p[j + tau]; sum += df * df; }
        d[(size_t) tau] = sum;
    }
    // differenza cumulata normalizzata
    std::vector<double> dn (d.size(), 1.0);
    double run = 0.0;
    for (int tau = 1; tau <= tauMax; ++tau) { run += d[(size_t) tau]; dn[(size_t) tau] = run > 0 ? d[(size_t) tau] * tau / run : 1.0; }
    int best = -1;
    for (int tau = std::max (2, tauMin); tau < tauMax; ++tau)
        if (dn[(size_t) tau] < 0.15)
        {
            while (tau + 1 < tauMax && dn[(size_t) tau + 1] < dn[(size_t) tau]) ++tau;
            best = tau; break;
        }
    if (best < 0)
    {
        double m = 1e9;
        for (int tau = std::max (2, tauMin); tau < tauMax; ++tau) if (dn[(size_t) tau] < m) { m = dn[(size_t) tau]; best = tau; }
        if (m > 0.3) return 0.0;
    }
    double t = best;
    if (best > 1 && best < tauMax)
    {
        const double y0 = dn[(size_t) best - 1], y1 = dn[(size_t) best], y2 = dn[(size_t) best + 1];
        const double den = y0 - 2 * y1 + y2;
        if (std::abs (den) > 1e-12) t = best + 0.5 * (y0 - y2) / den;
    }
    return sr / t;
}

namespace
{
    int yinWindow (double sr) { int w = 1024; while (w < sr / 70.0 * 2.0) w *= 2; return w; }
}

// ================================================================== PSOLA

std::shared_ptr<Rendered> renderKeepVoice (const SampleData& s, int64_t s0, int64_t s1, double ratio, int64_t margin)
{
    auto r = std::make_shared<Rendered>();
    const int64_t a = std::max<int64_t> (0, s0 - margin), b = std::min (s.length(), s1 + margin);
    r->offset = a;
    const int64_t n = std::max<int64_t> (0, b - a);
    r->ch.assign ((size_t) s.channels(), std::vector<float> ((size_t) n, 0.0f));
    if (n < 4) return r;

    const double sr = s.sampleRate;
    const int W = yinWindow (sr);
    // la traccia d'altezza usa anche un po' di contesto fuori dalla regione
    const int64_t ca = std::max<int64_t> (0, a - W), cb = std::min (s.length(), b + W);
    const auto mono = monoOf (s, ca, cb);
    const int hop = 256;
    std::vector<double> track;
    for (int64_t c = 0; c < (int64_t) mono.size(); c += hop) track.push_back (estimatePitch (mono, sr, c, W));
    auto f0At = [&] (int64_t t) -> double
    {
        const int64_t k = (t - ca) / hop;
        if (k < 0 || k >= (int64_t) track.size()) return 0.0;
        return track[(size_t) k];
    };
    auto xm = [&] (int64_t t) -> double { return (t >= ca && t < cb) ? mono[(size_t) (t - ca)] : 0.0; };

    // marche d'analisi
    struct Mark { int64_t t; double T; bool voiced; };
    std::vector<Mark> marks;
    int64_t m = a;
    {
        const double f = f0At (a);
        if (f > 0)
        {
            const int64_t T = (int64_t) std::llround (sr / f);
            int64_t best = a; double bv = -1e9;
            for (int64_t t = a; t < a + T; ++t) if (xm (t) > bv) { bv = xm (t); best = t; }
            m = best;
        }
    }
    while (m < b)
    {
        const double f = f0At (m);
        const bool voiced = f > 0;
        const double T = voiced ? sr / f : sr * 0.005;
        marks.push_back ({ m, T, voiced });
        int64_t next = m + (int64_t) std::llround (T);
        if (voiced)
        {
            const int64_t lo = m + (int64_t) std::llround (0.8 * T), hi = m + (int64_t) std::llround (1.2 * T);
            double bv = -1e9; int64_t best = next;
            for (int64_t t = lo; t <= hi; ++t) if (xm (t) > bv) { bv = xm (t); best = t; }
            next = best;
        }
        if (next <= m) next = m + 1;
        m = next;
    }
    if (marks.empty()) return r;

    // sintesi: grani di due periodi, nella posizione che corrisponde al tempo d'uscita
    size_t k = 0;
    double ts = (double) marks[0].t;
    while (ts < (double) b)
    {
        while (k + 1 < marks.size() && std::abs ((double) marks[k + 1].t - ts) <= std::abs ((double) marks[k].t - ts)) ++k;
        const Mark& mk = marks[k];
        const double T = (k + 1 < marks.size() && mk.voiced) ? (double) (marks[k + 1].t - mk.t) : mk.T;
        const int L = std::max (2, (int) std::llround (T));
        const int64_t centre = (int64_t) std::llround (ts);
        for (int j = -L; j <= L; ++j)
        {
            const int64_t o = centre + j - a, src = mk.t + j;
            if (o < 0 || o >= n || src < 0 || src >= s.length()) continue;
            const float w = (float) (0.5 * (1.0 + std::cos (3.14159265358979323846 * j / L)));
            for (int c = 0; c < s.channels(); ++c) r->ch[(size_t) c][(size_t) o] += w * s.ch[(size_t) c][(size_t) src];
        }
        ts += mk.voiced ? T / ratio : T;
    }

    // stesso volume efficace dell'originale sullo slice
    double ein = 0.0, eout = 0.0;
    for (int c = 0; c < s.channels(); ++c)
        for (int64_t i = s0; i < s1; ++i)
        {
            ein  += (double) s.ch[(size_t) c][(size_t) i] * s.ch[(size_t) c][(size_t) i];
            const double o = r->ch[(size_t) c][(size_t) (i - a)];
            eout += o * o;
        }
    if (eout > 1e-20)
    {
        const float g = (float) std::sqrt (ein / eout);
        for (auto& c : r->ch) for (auto& v : c) v *= g;
    }
    return r;
}

// ============================================================== programma

std::unique_ptr<Program> buildProgram (std::shared_ptr<const SampleData> sample, const std::vector<SliceDef>& defs,
                                       uint64_t gen, RenderCache* cache)
{
    auto p = std::make_unique<Program>();
    p->gen = gen;
    p->sample = sample;
    if (sample == nullptr || sample->length() < 2) return p;
    const double sr = sample->sampleRate;
    const int64_t len = sample->length();
    auto fr = [&] (double ms) { return (int64_t) std::llround (ms * sr / 1000.0); };
    RenderCache next;

    for (size_t i = 0; i < defs.size() && p->slices.size() < (size_t) maxSlices; ++i)
    {
        const auto& d = defs[i];
        ResolvedSlice r;
        r.row = (int) i;
        r.key = std::max (0, std::min (127, d.key));
        r.s0 = std::max<int64_t> (0, std::min (len - 1, fr (d.startMs)));
        r.s1 = std::max<int64_t> (r.s0 + 1, std::min (len, fr (d.endMs)));
        if (r.s1 - r.s0 < 2) continue;
        r.reverse = d.reverse;
        r.l0 = std::max (r.s0, std::min (r.s1, fr (d.loopStartMs)));
        r.l1 = std::max (r.s0, std::min (r.s1, fr (d.loopEndMs)));
        r.loopMode = d.loopMode;
        r.loopDurQ = std::max (0.0, d.loopDur16) / 4.0;
        r.loop = d.loopMode != LoopMode::none && r.l1 - r.l0 >= 2 && r.loopDurQ > 0.0;
        r.loopFadeMs = std::max (0.0, std::min (maxFadeMs, d.loopFadeMs));
        r.retrigger = d.retrigger;
        r.followNote = d.endMode == EndMode::followNote;
        r.gain = std::pow (10.0, std::max (minGainDb, std::min (maxGainDb, d.gainDb)) / 20.0);
        r.attackMs = std::max (0.0, std::min (maxAttackMs, d.attackMs));
        r.releaseMs = std::max (0.0, std::min (maxReleaseMs, d.releaseMs));
        const double ratio = std::pow (2.0, std::max (-maxSemis, std::min (maxSemis, d.semis)) / 12.0);
        if (d.keepVoice && std::abs (ratio - 1.0) > 1e-9)
        {
            std::shared_ptr<const Rendered> rend;
            if (cache != nullptr)
                for (const auto& e : cache->entries)
                    if (e.s0 == r.s0 && e.s1 == r.s1 && std::abs (e.ratio - ratio) < 1e-12) { rend = e.r; break; }
            if (rend == nullptr) rend = renderKeepVoice (*sample, r.s0, r.s1, ratio, (int64_t) (0.25 * sr));
            next.entries.push_back ({ r.s0, r.s1, ratio, rend });
            r.rendered = (int) p->rendered.size();
            p->rendered.push_back (rend);
            r.speed = 1.0;
        }
        else
            r.speed = ratio;
        p->slices.push_back (r);
    }
    if (cache != nullptr) *cache = std::move (next);
    return p;
}

// ============================================================ proposta automatica

std::vector<Proposal> proposeSlices (const SampleData& s, double sens)
{
    std::vector<Proposal> out;
    const int64_t len = s.length();
    if (len < 1024) return out;
    sens = std::max (0.0, std::min (1.0, sens));
    const double sr = s.sampleRate;
    const auto mono = monoOf (s, 0, len);
    const int hop = (int) std::llround (sr * 0.005);       // 5 ms
    const int win = hop * 4;                                 // 20 ms
    const int64_t nf = len / hop;
    std::vector<double> e ((size_t) nf);
    double maxDb = -200;
    for (int64_t k = 0; k < nf; ++k)
    {
        double sum = 0.0; int cnt = 0;
        for (int64_t i = k * hop - win / 2; i < k * hop + win / 2; ++i)
            if (i >= 0 && i < len) { sum += (double) mono[(size_t) i] * mono[(size_t) i]; ++cnt; }
        e[(size_t) k] = 10.0 * std::log10 (std::max (1e-14, sum / std::max (1, cnt)));
        maxDb = std::max (maxDb, e[(size_t) k]);
    }
    const double silence = std::max (-75.0, maxDb - (35.0 + 15.0 * sens));
    const double riseDb = 12.0 - 8.0 * sens;                 // salita minima per un attacco
    const double pitchSt = 3.0 - 2.3 * sens;                 // cambio d'altezza minimo, semitoni
    const int minLen = (int) std::llround (0.08 / 0.005);   // 80 ms in frame
    const int W = yinWindow (sr);

    // altezza ogni 10 ms
    const int pstep = 2;
    std::vector<double> f0 ((size_t) nf, 0.0);
    for (int64_t k = 0; k < nf; k += pstep)
    {
        const double f = e[(size_t) k] > silence + 6.0 ? estimatePitch (mono, sr, k * hop, W) : 0.0;
        for (int j = 0; j < pstep && k + j < nf; ++j) f0[(size_t) (k + j)] = f;
    }

    std::vector<int64_t> starts;   // in frame
    std::vector<int64_t> ends;
    // tratti attivi (sopra il silenzio)
    int64_t k = 0;
    while (k < nf)
    {
        while (k < nf && e[(size_t) k] <= silence) ++k;
        if (k >= nf) break;
        const int64_t a = k;
        while (k < nf && ! (e[(size_t) k] <= silence && [&] { int64_t q = k; while (q < nf && q < k + 8 && e[(size_t) q] <= silence) ++q; return q - k >= 8 || q >= nf; }())) ++k;
        const int64_t b = k;
        if (b - a < 8) continue;
        std::vector<int64_t> cuts { a };
        // attacchi interni: salita rapida dopo una valle
        for (int64_t q = a + 6; q < b - 6; ++q)
        {
            double valley = 1e9;
            for (int64_t j = q - 6; j <= q; ++j) valley = std::min (valley, e[(size_t) j]);
            double peak = -1e9;
            for (int64_t j = q; j <= std::min (b - 1, q + 6); ++j) peak = std::max (peak, e[(size_t) j]);
            // la valle deve essere un vero calo dopo un tratto piu' forte: una consonante
            // sonora (l, m, n) che entra piano e poi apre la vocale non e' un attacco nuovo
            double before = -1e9;
            for (int64_t j = cuts.back(); j < q - 6; ++j) before = std::max (before, e[(size_t) j]);
            if (peak - valley > riseDb && before - valley > riseDb / 2.0
                && e[(size_t) q] - e[(size_t) (q - 1)] > riseDb / 4.0 && q - cuts.back() >= minLen)
                cuts.push_back (q - 2);
        }
        // cambi d'altezza: tratti stabili di 40 ms prima e dopo, differenza sopra la soglia
        const int st = 8;
        for (int64_t q = a + st; q < b - st; ++q)
        {
            auto med = [&] (int64_t from, int64_t to) -> double
            {
                std::vector<double> v;
                for (int64_t j = from; j < to; ++j) if (f0[(size_t) j] > 0) v.push_back (f0[(size_t) j]);
                if ((int) v.size() < (to - from) * 3 / 4) return 0.0;
                std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
                return v[v.size() / 2];
            };
            const double fa = med (q - st, q), fb = med (q, q + st);
            if (fa <= 0 || fb <= 0) continue;
            const double d = std::abs (12.0 * std::log2 (fb / fa));
            if (d > pitchSt && q - cuts.back() >= minLen && b - q >= minLen)
            {
                // il punto esatto: il primo frame in cui l'altezza e' gia' vicina a quella nuova
                int64_t c = q - st;
                while (c < q + st && ! (f0[(size_t) c] > 0 && std::abs (12.0 * std::log2 (f0[(size_t) c] / fb)) < d / 2)) ++c;
                cuts.push_back (c);
                q = c + minLen;
            }
        }
        std::sort (cuts.begin(), cuts.end());
        for (size_t i = 0; i < cuts.size(); ++i)
        {
            starts.push_back (cuts[i]);
            ends.push_back (i + 1 < cuts.size() ? cuts[i + 1] : b);
        }
    }
    for (size_t i = 0; i < starts.size(); ++i)
    {
        int64_t a = std::max<int64_t> (0, starts[i] * hop - (int64_t) (0.005 * sr));
        int64_t b = std::min (len, ends[i] * hop + (i + 1 < starts.size() ? 0 : (int64_t) (0.01 * sr)));
        a = snapToZero (s, a);
        b = snapToZero (s, b);
        if (b - a > (int64_t) (0.02 * sr)) out.push_back ({ a, b });
    }
    return out;
}

// ================================================================== motore

void Engine::prepare (double hostSampleRate)
{
    sr = hostSampleRate > 0 ? hostSampleRate : 48000.0;
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) v = Voice();
    for (auto& c : view) c.slice.store (-1);
    numActive.store (0);
    pedalDown = false;
    wasPlaying = false;
}

// ------------------------------------------------- fine "con la nota" e pedale

void Engine::releaseFollow (Voice& v)
{
    v.held = false;
    v.pedalHeld = false;
    if (v.releasing) return;
    const auto& s = v.prog->slices[(size_t) v.slice];
    beginRelease (v, std::max (s.releaseMs, minNoteOffReleaseMs) * sr / 1000.0);
}

void Engine::noteOff (int note)
{
    for (auto& v : voices)
        if (v.active && v.follow && v.held && v.key == note)
        {
            if (pedalDown) { v.held = false; v.pedalHeld = true; }
            else releaseFollow (v);
        }
}

void Engine::setPedal (bool down)
{
    if (down == pedalDown) return;
    pedalDown = down;
    if (down) return;
    for (auto& v : voices)
        if (v.active && v.follow && v.pedalHeld && ! v.held) releaseFollow (v);
}

void Engine::allFollowOff()
{
    pedalDown = false;
    for (auto& v : voices)
        if (v.active && v.follow && (v.held || v.pedalHeld)) releaseFollow (v);
}

double Engine::read (const Program* p, const ResolvedSlice& s, int ch, double pos) const
{
    if (s.rendered >= 0)
    {
        const auto& r = *p->rendered[(size_t) s.rendered];
        const auto& d = r.ch[(size_t) std::min (ch, (int) r.ch.size() - 1)];
        return hermite (d.data(), (int64_t) d.size(), pos - (double) r.offset);
    }
    const auto& d = p->sample->ch[(size_t) std::min (ch, p->sample->channels() - 1)];
    return hermite (d.data(), (int64_t) d.size(), pos);
}

void Engine::beginRelease (Voice& v, double len)
{
    len = std::max (1.0, len);
    if (v.releasing)
    {
        const double left = v.relLen - v.relPos;
        if (left <= len) return;
        // accorcia mantenendo il livello attuale
        const double level = 1.0 - v.relPos / v.relLen;
        v.relLen = len / std::max (1e-9, level);
        v.relPos = v.relLen - len;
        return;
    }
    v.releasing = true;
    v.relLen = len;
    v.relPos = 0.0;
}

void Engine::startVoice (const Program* p, int si, float velocity, int note)
{
    const auto& s = p->slices[(size_t) si];
    const double cutLen = 0.005 * sr;
    int active = 0;
    for (auto& v : voices)
        if (v.active)
        {
            if (! v.cutting) ++active;
            if (s.retrigger == Retrigger::cut && v.prog != nullptr && v.slice >= 0
                && v.prog->slices[(size_t) v.slice].row == s.row && ! v.cutting)
            {
                v.cutting = true; beginRelease (v, cutLen); --active;
            }
        }
    if (active >= maxVoices)
    {
        Voice* oldest = nullptr;
        for (auto& v : voices) if (v.active && ! v.cutting && (oldest == nullptr || v.age < oldest->age)) oldest = &v;
        if (oldest != nullptr) { oldest->cutting = true; beginRelease (*oldest, cutLen); }
    }
    Voice* slot = nullptr;
    for (auto& v : voices) if (! v.active) { slot = &v; break; }
    if (slot == nullptr)
        for (auto& v : voices) if (v.cutting && (slot == nullptr || v.age < slot->age)) slot = &v;
    if (slot == nullptr) return;

    Voice v;
    v.active = true;
    v.prog = p;
    v.slice = si;
    v.head.dir = s.reverse ? -1 : 1;
    v.head.pos = s.reverse ? (double) (s.s1 - 1) : (double) s.s0;
    v.phase = 0;
    v.gain = s.gain * std::max (0.0f, std::min (1.0f, velocity));
    v.attackLen = s.attackMs * sr / 1000.0;
    v.attackPos = 0.0;
    v.follow = s.followNote;
    v.key = note;
    v.held = s.followNote;
    v.age = ++ageCounter;
    *slot = v;
}

void Engine::process (float* const* out, int numChannels, int numSamples, const Transport& t,
                      const MidiNote* notes, int numNotes)
{
    if (const Program* p = pending.load (std::memory_order_acquire)) current = p;
    for (int c = 0; c < numChannels; ++c)
        for (int n = 0; n < numSamples; ++n) out[c][n] = 0.0f;

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);
    int ni = 0;

    // Trasporto fermato: gli slice "con la nota" ancora tenuti si rilasciano (nel caso
    // l'host non mandi la fine delle note). Gli slice "a colpo" non cambiano.
    if (wasPlaying && ! t.playing) allFollowOff();
    wasPlaying = t.playing;

    for (int n = 0; n < numSamples; ++n)
    {
        while (ni < numNotes && notes[ni].offset <= n)
        {
            const auto& m = notes[ni++];
            if (m.kind == MidiNote::noteOff) { noteOff (m.note); continue; }
            if (m.kind == MidiNote::pedal) { setPedal (m.velocity >= 0.5f); continue; }
            if (m.kind == MidiNote::allNotesOff) { allFollowOff(); continue; }
            if (m.velocity <= 0.0f || current == nullptr) continue;
            for (int si = 0; si < (int) current->slices.size(); ++si)
                if (current->slices[(size_t) si].key == m.note) startVoice (current, si, m.velocity, m.note);
        }

        double acc[2] = { 0.0, 0.0 };
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const Program* p = v.prog;
            const auto& s = p->slices[(size_t) v.slice];
            const double step = s.speed * p->sample->sampleRate / sr;   // campioni del suono per campione d'uscita

            // inviluppo
            double env = 1.0;
            if (v.attackLen > 0.0 && v.attackPos < v.attackLen) env *= (v.attackPos + 0.5) / v.attackLen;
            if (v.releasing) env *= std::max (0.0, 1.0 - (v.relPos + 0.5) / v.relLen);

            const int nch = numChannels > 1 ? 2 : 1;
            for (int c = 0; c < nch; ++c)
            {
                double x = read (p, s, c, v.head.pos);
                if (v.xf)
                {
                    const double a = 0.5 - 0.5 * std::cos (3.14159265358979323846 * (v.xfPos + 0.5) / v.xfLen);   // coseno rialzato
                    x = x * a + read (p, s, c, v.xfHead.pos) * (1.0 - a);
                }
                acc[c] += x * env * v.gain;
            }

            // avanzamento
            v.attackPos += 1.0;
            if (v.releasing)
            {
                v.relPos += 1.0;
                if (v.relPos >= v.relLen) { v.active = false; continue; }
            }
            if (v.xf)
            {
                v.xfHead.pos += step * v.xfHead.dir;
                v.xfPos += 1.0;
                if (v.xfPos >= v.xfLen) v.xf = false;
            }
            v.head.pos += step * v.head.dir;

            const double loopLen = (double) (s.l1 - s.l0);
            auto startXf = [&] (const Head& old)
            {
                const double len = std::min (s.loopFadeMs * sr / 1000.0, 0.5 * loopLen / step);
                if (len >= 1.0) { v.xf = true; v.xfHead = old; v.xfHead.pos += step * old.dir; v.xfPos = 0.0; v.xfLen = len; }
            };

            if (v.phase == 0)
            {
                if (s.loop)
                {
                    const bool reached = s.reverse ? v.head.pos < (double) s.l0 : v.head.pos >= (double) s.l1;
                    if (reached)
                    {
                        v.phase = 1;
                        v.loopRemainQ = s.loopDurQ;
                        if (! s.reverse)
                        {
                            if (s.loopMode == LoopMode::forward)
                            { Head old = v.head; old.pos -= step * old.dir; v.head.pos -= loopLen; startXf (old); }
                            else { Head old = v.head; old.pos -= step * old.dir; v.head.pos = 2.0 * (double) (s.l1 - 1) - v.head.pos; v.head.dir = -1; startXf (old); }
                        }
                        else
                        {
                            if (s.loopMode == LoopMode::backward)
                            { Head old = v.head; old.pos -= step * old.dir; v.head.pos += loopLen; startXf (old); }
                            else { Head old = v.head; old.pos -= step * old.dir; v.head.pos = 2.0 * (double) s.l0 - v.head.pos; v.head.dir = 1; startXf (old); }
                        }
                    }
                }
                else
                {
                    const double left = s.reverse ? (v.head.pos - ((double) s.s0 - 1.0)) / step
                                                  : ((double) s.s1 - v.head.pos) / step;
                    if (left <= 0.0) { v.active = false; continue; }
                    if (s.releaseMs > 0.0)
                    {
                        const double total = (double) (s.s1 - s.s0) / step;
                        const double rel = std::max (1.0, std::min (s.releaseMs * sr / 1000.0, 0.5 * total));
                        if (! v.releasing && left <= rel) beginRelease (v, left);
                    }
                }
            }
            else
            {
                if (s.loopMode == LoopMode::forward && v.head.pos >= (double) s.l1)
                { Head old = v.head; old.pos -= step * old.dir; v.head.pos -= loopLen; startXf (old); }
                else if (s.loopMode == LoopMode::backward && v.head.pos < (double) s.l0)
                { Head old = v.head; old.pos -= step * old.dir; v.head.pos += loopLen; startXf (old); }
                else if (s.loopMode == LoopMode::pingpong)
                {
                    // al cambio di verso la testina vecchia prosegue e si spegne (dissolvenza al giro)
                    if (v.head.pos > (double) (s.l1 - 1))
                    { Head old = v.head; old.pos -= step * old.dir; v.head.pos = 2.0 * (double) (s.l1 - 1) - v.head.pos; v.head.dir = -1; startXf (old); }
                    else if (v.head.pos < (double) s.l0)
                    { Head old = v.head; old.pos -= step * old.dir; v.head.pos = 2.0 * (double) s.l0 - v.head.pos; v.head.dir = 1; startXf (old); }
                }
                v.loopRemainQ -= dq;
                if (! s.followNote && ! v.releasing && v.loopRemainQ <= 1e-9)
                {
                    if (s.releaseMs <= 0.0) { v.active = false; continue; }
                    beginRelease (v, std::max (1.0, s.releaseMs * sr / 1000.0));
                }
            }
        }
        for (int c = 0; c < numChannels; ++c)
            out[c][n] = (float) acc[std::min (c, 1)];
    }

    // stato per l'interfaccia e per liberare i programmi vecchi
    uint64_t oldest = current != nullptr ? current->gen : 0;
    int act = 0, vi = 0;
    for (auto& v : voices)
        if (v.active)
        {
            ++act;
            oldest = std::min (oldest, v.prog->gen);
            if (vi < viewCursors)
            {
                view[(size_t) vi].slice.store (v.prog->slices[(size_t) v.slice].row);
                view[(size_t) vi].pos.store (v.head.pos);
                ++vi;
            }
        }
    for (; vi < viewCursors; ++vi) view[(size_t) vi].slice.store (-1);
    numActive.store (act);
    oldestGen.store (oldest, std::memory_order_release);
}

} // namespace frammenti
