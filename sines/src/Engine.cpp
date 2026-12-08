#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace seni
{

namespace
{
    constexpr double twoPi = 6.283185307179586;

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

    // Seno da tabella con interpolazione lineare (errore sotto -140 dB), fase in [0, 1).
    struct SineTable
    {
        static constexpr int size = 8192;
        float v[size + 1];
        SineTable() { for (int i = 0; i <= size; ++i) v[i] = (float) std::sin (twoPi * i / size); }
    };
    const SineTable& sineTable() { static const SineTable t; return t; }
    inline double fastSin (double phase01)
    {
        const auto& t = sineTable();
        const double x = phase01 * SineTable::size;
        const int i = (int) x;
        const double fr = x - i;
        return t.v[i] + fr * (t.v[i + 1] - t.v[i]);
    }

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

    std::string intervalName (double st)
    {
        const double r = std::round (st);
        if (std::abs (st - r) > 1e-9) return {};
        const long long n = (long long) r;
        static const char* names[] = { "unison", "semitone", "major second", "minor third", "major third", "fourth",
                                       "tritone", "fifth", "minor sixth", "major sixth", "minor seventh", "major seventh" };
        const long long a = n < 0 ? -n : n;
        const long long oct = a / 12, rem = a % 12;
        std::string base;
        if (rem == 0)
            base = oct == 0 ? "the note" : (oct == 1 ? "octave" : (oct == 2 ? "two octaves" : std::to_string (oct) + " octaves"));
        else
            base = (oct == 0 ? std::string() : (oct == 1 ? std::string ("octave and ") : std::to_string (oct) + " octaves and ")) + names[rem];
        if (n < 0) base += " below";
        return base;
    }

    // Separa "2:-6" in "2" e "-6" (anche "2@-6" non e' accettato: solo ':').
    void splitGain (const std::string& t, std::string& value, std::string& gain, bool& hasGain)
    {
        const auto c = t.find (':');
        hasGain = c != std::string::npos;
        value = hasGain ? t.substr (0, c) : t;
        gain = hasGain ? t.substr (c + 1) : std::string();
        if (! gain.empty() && gain.front() == '+') gain.erase (0, 1);
    }

    // Esito comune di un token della riga dei seni.
    struct PartialToken { int status = 0; double ratio = 1.0, gainDb = 0.0, value = 0.0; bool clipped = false; std::string why; };

    PartialToken readPartial (const std::string& token, PartialMode mode)
    {
        PartialToken r;
        std::string value, gain; bool hasGain = false;
        splitGain (lower (token), value, gain, hasGain);
        auto letterWhy = [&] (const std::string& s) -> std::string
        {
            for (char c : s)
            {
                if (c == 't' || c == 'r' || c == 's' || c == '~')
                    return quoted (token) + ": " + std::string (1, c) + " is not used in this row, write only numbers (and :dB for the volume)";
                if (std::isalpha ((unsigned char) c) || c == '>' )
                    return quoted (token) + ": character '" + std::string (1, c) + "' not recognised, write a number";
            }
            return quoted (token) + ": not a number";
        };
        double v = 0.0;
        if (value.empty()) { r.status = 1; r.why = quoted (token) + ": number missing before the colon"; return r; }
        if (! parseNumber (value, v) || ! std::isfinite (v)) { r.status = 1; r.why = letterWhy (value); return r; }
        if (hasGain)
        {
            double g = 0.0;
            if (gain.empty()) { r.status = 1; r.why = quoted (token) + ": volume in dB missing after the colon"; return r; }
            if (! parseNumber (gain, g) || ! std::isfinite (g)) { r.status = 1; r.why = quoted (token) + ": the volume after the colon is not a number"; return r; }
            if (g < -60.0) { g = -60.0; r.clipped = true; }
            if (g > 6.0)   { g = 6.0;   r.clipped = true; }
            r.gainDb = g;
        }
        r.value = v;
        if (mode == PartialMode::harmonics)
        {
            if (v <= 0.0) { r.status = 1; r.why = quoted (token) + ": the harmonic must be greater than zero (1 = the note)"; return r; }
            if (v > 64.0) { v = 64.0; r.clipped = true; }
            r.value = v;
            r.ratio = v;
        }
        else
        {
            if (v < -48.0) { v = -48.0; r.clipped = true; }
            if (v > 60.0)  { v = 60.0;  r.clipped = true; }
            r.value = v;
            r.ratio = std::pow (2.0, v / 12.0);
        }
        return r;
    }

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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Sines"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) is not used in Sines"; break; }
                if (c == '>' || c == '.' || c == '-') { r.why = quoted (token) + ": accents go in the accents row"; break; }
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
}

// --------------------------------------------------------------- righe di testo

bool parsePartials (const std::string& text, PartialMode mode, PartialList& out)
{
    PartialList l;
    forEachToken (text, [&] (const std::string& token)
    {
        if (l.size >= maxPartials) return;
        const auto r = readPartial (token, mode);
        if (r.status == 0)
            l.items[(size_t) l.size++] = { r.ratio, r.gainDb };
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describePartials (const std::string& text, PartialMode mode)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readPartial (token, mode);
        if (r.status != 0)
            info.what = r.why;
        else if (count >= maxPartials)
            info.what = quoted (token) + ": beyond 24 sines, ignored";
        else
        {
            ++count;
            info.ok = true;
            std::string w;
            if (mode == PartialMode::harmonics)
            {
                const double v = r.value;
                if (std::abs (v - 1.0) < 1e-12) w = "the note";
                else if (std::abs (v - std::round (v)) < 1e-12) w = "harmonic " + fmtNum (v);
                else w = "note x " + fmtNum (v, 4);
            }
            else
            {
                const double v = r.value;
                const std::string n = intervalName (v);
                if (std::abs (v) < 1e-12) w = "the note";
                else w = (v > 0 ? "+" : "") + fmtNum (v, 3) + " semitones" + (n.empty() ? std::string() : " (" + n + ")");
            }
            if (std::abs (r.gainDb) > 1e-12) w += " at " + fmtNum (r.gainDb, 1) + " dB";
            if (r.clipped) w += " (limited)";
            info.what = w;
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
        if (r.status == 0)
        {
            l.steps[(size_t) l.size].len16 = r.v16;
            l.steps[(size_t) l.size].rest = r.rest;
            ++l.size;
        }
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

double timesSum16 (const TimeLine& t)
{
    double s = 0.0;
    for (int i = 0; i < t.size; ++i) s += t.steps[(size_t) i].len16;
    return s;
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

std::vector<TokenInfo> describeTimes (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readTime (token);
        if (r.status != 0)
            info.what = r.why;
        else if (count >= maxSteps)
            info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = (r.rest ? std::string ("silent ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
            if (r.clipped) info.what += " (limited)";
        }
        out.push_back (info);
    });
    return out;
}

bool parseAccents (const std::string& text, AccentLine& out)
{
    AccentLine l;
    for (char c : text)
    {
        if (l.size >= maxSteps) break;
        if (c == '>') l.steps[(size_t) l.size++] = Accent::strong;
        else if (c == '.') l.steps[(size_t) l.size++] = Accent::weak;
        else if (c == '-') l.steps[(size_t) l.size++] = Accent::normal;
    }
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeAccents (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    for (char c : text)
    {
        if (std::isspace ((unsigned char) c) || c == ',' || c == ';') continue;
        TokenInfo info { std::string (1, c), false, {} };
        if (c == '>' || c == '.' || c == '-')
        {
            if (count >= maxSteps) info.what = "beyond 64 accents, ignored";
            else
            {
                ++count;
                info.ok = true;
                info.what = c == '>' ? "strong" : (c == '.' ? "weak" : "normal");
            }
        }
        else if (std::isdigit ((unsigned char) c))
            info.what = quoted (info.text) + ": numbers go in the times row, here only > . -";
        else
            info.what = quoted (info.text) + ": use > strong, . weak, - normal";
        out.push_back (info);
    }
    return out;
}

double stretchedRatio (double ratio, double x)
{
    const double B = 0.02 * clampD (x, 0.0, 1.0) * clampD (x, 0.0, 1.0);
    return ratio * std::sqrt (1.0 + B * ratio * ratio) / std::sqrt (1.0 + B);
}

void quasiLevels (double f, double quasi, double& h2, double& h3)
{
    double w;
    if (f <= 250.0) w = 1.0;
    else if (f >= 1000.0) w = 0.0;
    else w = 1.0 - std::log (f / 250.0) / std::log (4.0);
    const double q = clampD (quasi, 0.0, 1.0) * w;
    h2 = 0.25 * q;    // -12 dB al massimo
    h3 = 0.15 * q;    // circa -16,5 dB al massimo
}

// ------------------------------------------------------------------- Engine

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    pulseStarts.reserve (256);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) v.active = false;
    sustainPedal = false;
    lastMonoFreq = 0.0;
    monoCount = 0;
    clockQ = 0.0;
    clockValid = false;
    wasPlaying = false;
    running = true;
    pendingStart = false;
    originQ = 0.0;
    originByStart = false;
    stepValid = false;
    pulseGain = pulseSmooth = 1.0;
    pulseStarts.clear();
    viewStep.store (-1);
    viewAccent.store (-1);
    viewVoices.store (0);
}

void Engine::buildOscillators (Voice& v, const Params& p) const
{
    int n = 0;
    double sum = 0.0;
    for (int i = 0; i < partials.size && n < (int) v.osc.size() - 1; ++i)
    {
        const auto& pt = partials.items[(size_t) i];
        const double g = std::pow (10.0, pt.gainDb / 20.0);
        sum += g;
        Osc o;
        o.ratio = stretchedRatio (pt.ratio, p.inharmonicity);
        o.gain = g;
        o.timeScale = 1.0;
        v.osc[(size_t) n++] = o;

        double h2 = 0.0, h3 = 0.0;
        quasiLevels (v.targetFreq * o.ratio, p.quasi, h2, h3);
        if (h2 > 0.0 && n < (int) v.osc.size() - 1) { Osc a = o; a.ratio *= 2.0; a.gain = g * h2; a.detune = false; v.osc[(size_t) n++] = a; }
        if (h3 > 0.0 && n < (int) v.osc.size() - 1) { Osc a = o; a.ratio *= 3.0; a.gain = g * h3; a.detune = false; v.osc[(size_t) n++] = a; }
    }
    if (p.subOctaves > 0)
    {
        Osc o;
        o.ratio = std::ldexp (1.0, -p.subOctaves);
        o.gain = p.subGain;
        o.detune = false;
        v.osc[(size_t) n++] = o;
    }
    v.nOsc = n;
    v.norm = 1.0 / std::max (1.0, sum);
    for (int i = 0; i < n; ++i)
    {
        auto& o = v.osc[(size_t) i];
        o.phase[0] = o.phase[1] = 0.0;
        o.env = 0.0;
        o.timeScale = std::pow (std::max (1.0, o.ratio), -2.0 * clampD (p.tilt, 0.0, 1.0));
    }
}

void Engine::startVoice (const Params& p, int note, float vel)
{
    const double freq = 440.0 * std::pow (2.0, (note - 69) / 12.0);
    const double velGain = 1.0 - p.velSens + p.velSens * clampD (vel, 0.0, 1.0);
    viewLastNote.store (note, std::memory_order_relaxed);

    if (p.mono)
    {
        // pila delle note tenute (l'ultima suonata ha la precedenza)
        int k = 0;
        for (int i = 0; i < monoCount; ++i) if (monoStack[(size_t) i] != note) monoStack[(size_t) k++] = monoStack[(size_t) i];
        monoCount = k;
        if (monoCount < (int) monoStack.size()) monoStack[(size_t) monoCount++] = note;
        Voice& v = voices[0];
        for (size_t i = 1; i < voices.size(); ++i) voices[i].active = false;
        const bool legato = v.active && ! v.released;
        const int glide = (int) std::lround (std::max (0.0, p.glideMs) * sr / 1000.0);
        const double from = legato ? v.freq : (lastMonoFreq > 0.0 ? lastMonoFreq : freq);
        v.note = note;
        v.targetFreq = freq;
        v.held = true;
        v.sustained = false;
        if (glide > 0 && std::abs (from - freq) > 1e-9)
        {
            v.freq = from;
            v.glideLeft = glide;
            v.glideRate = std::exp (std::log (freq / from) / glide);
        }
        else
        {
            v.freq = freq;
            v.glideLeft = 0;
        }
        if (! legato)
        {
            v.active = true;
            v.velGain = velGain;
            v.released = false;
            v.stage = 0;
            v.age = 0;
            v.clickPos = 0;
            v.stealing = false;
            v.stealFade = 1.0;
            buildOscillators (v, p);
        }
        v.order = ++orderCounter;
        return;
    }

    // Stessa nota gia' in corso: la vecchia va in rilascio.
    for (auto& v : voices)
        if (v.active && ! v.released && v.note == note) { v.released = true; v.stage = 2; v.held = false; v.sustained = false; }

    // Voci che suonano (non rubate): oltre il massimo si ruba la piu' vecchia.
    int sounding = 0;
    for (auto& v : voices) if (v.active && ! v.stealing) ++sounding;
    if (sounding >= maxVoices)
    {
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.active && ! v.stealing && (oldest == nullptr || v.order < oldest->order)) oldest = &v;
        if (oldest != nullptr) { oldest->stealing = true; oldest->stealFade = 1.0; }
    }
    Voice* slot = nullptr;
    for (auto& v : voices) if (! v.active) { slot = &v; break; }
    if (slot == nullptr)
    {
        // Tutti gli spazi occupati: si prende la voce rubata piu' avanti nella dissolvenza.
        for (auto& v : voices)
            if (slot == nullptr || (v.stealing && v.stealFade < slot->stealFade)) slot = &v;
    }
    Voice& v = *slot;
    v.active = true;
    v.note = note;
    v.velGain = velGain;
    v.freq = v.targetFreq = freq;
    v.glideLeft = 0;
    v.held = true;
    v.sustained = false;
    v.released = false;
    v.stage = 0;
    v.age = 0;
    v.clickPos = 0;
    v.stealing = false;
    v.stealFade = 1.0;
    v.order = ++orderCounter;
    buildOscillators (v, p);
}

void Engine::releaseNote (int note)
{
    if (monoMode)
    {
        int k = 0;
        for (int i = 0; i < monoCount; ++i) if (monoStack[(size_t) i] != note) monoStack[(size_t) k++] = monoStack[(size_t) i];
        monoCount = k;
        Voice& v = voices[0];
        if (v.active && ! v.released && v.note == note && monoCount > 0 && ! sustainPedal)
        {
            // torna all'ultima nota ancora tenuta, legata
            const int back = monoStack[(size_t) monoCount - 1];
            const double freq = 440.0 * std::pow (2.0, (back - 69) / 12.0);
            const int glide = (int) std::lround (std::max (0.0, monoGlideMs) * sr / 1000.0);
            v.note = back;
            v.targetFreq = freq;
            if (glide > 0) { v.glideLeft = glide; v.glideRate = std::exp (std::log (freq / v.freq) / glide); }
            else { v.freq = freq; v.glideLeft = 0; }
            viewLastNote.store (back, std::memory_order_relaxed);
            return;
        }
    }
    for (auto& v : voices)
        if (v.active && ! v.released && v.note == note && v.held)
        {
            v.held = false;
            if (sustainPedal) v.sustained = true;
            else { v.released = true; v.stage = 2; }
        }
}

void Engine::process (float* const* out, int numChannels, int numSamples, const Params& p,
                      const Transport& t, const MidiEvent* events, int numEvents)
{
    pulseStarts.clear();
    numChannels = std::max (1, std::min (numChannels, maxChannels));

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double spq = sr * 60.0 / bpm;
    const double dq = 1.0 / spq;
    const double limitHz = std::min (maxFreqHz, 0.45 * sr);
    const double fadeFrom = 0.9 * limitHz;
    const double depth = clampD (p.pulseDepthDb, 0.0, 40.0);
    monoMode = p.mono;
    monoGlideMs = p.glideMs;
    if (! p.mono) monoCount = 0;

    // ---- orologio della pulsazione (come negli altri plugin)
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
    auto locate = [&] (double q, int64_t& global, int& index, double& startQ, double& lenQ)
    {
        const double rel = p.refStart ? q - originQ : q;
        const double cyc = std::floor (rel / cycleQ + 1e-12);
        double off = rel - cyc * cycleQ;
        double acc = 0.0;
        int i = 0;
        for (; i < times.size - 1; ++i)
        {
            const double l = times.steps[(size_t) i].len16 / 4.0;
            if (off + 1e-9 < acc + l) break;
            acc += l;
        }
        index = i;
        global = (int64_t) cyc * times.size + i;
        startQ = (p.refStart ? originQ : 0.0) + cyc * cycleQ + acc;
        lenQ = times.steps[(size_t) i].len16 / 4.0;
    };

    // coefficienti degli inviluppi (ricalcolati a ogni blocco: seguono i parametri)
    const double tauD = std::max (0.0005, p.decayMs / 1000.0) / 4.6;      // al 1% della distanza
    const double tauR = std::max (0.003, p.releaseMs / 1000.0) / 6.9;     // -60 dB
    const double sustain = clampD (p.sustain, 0.0, 1.0);
    const int attackS = (int) std::lround (std::max (0.0, p.attackMs) * sr / 1000.0);
    const int stealLen = std::max (1, (int) std::lround (0.002 * sr));
    const double smoothCoef = 1.0 - std::exp (-1.0 / (0.001 * sr));
    static const double clickShape[] = { 1.0, -0.62, 0.26, -0.08 };

    int ev = 0;
    for (int n = 0; n < numSamples; ++n)
    {
        // ---- eventi MIDI di questo campione
        while (ev < numEvents && events[ev].sample <= n)
        {
            const auto& e = events[ev++];
            switch (e.type)
            {
                case MidiEvent::noteOn:
                    if (e.velocity <= 0.0f) releaseNote (e.note);
                    else startVoice (p, e.note, e.velocity);
                    break;
                case MidiEvent::noteOff: releaseNote (e.note); break;
                case MidiEvent::sustainOn: sustainPedal = true; break;
                case MidiEvent::sustainOff:
                    sustainPedal = false;
                    for (auto& v : voices)
                        if (v.active && v.sustained && ! v.released) { v.sustained = false; v.released = true; v.stage = 2; }
                    break;
                case MidiEvent::allOff:
                    for (auto& v : voices)
                        if (v.active && ! v.released) { v.held = false; v.sustained = false; v.released = true; v.stage = 2; }
                    break;
            }
        }

        // ---- pulsazione
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            stepValid = false;
        }
        double target = 1.0;
        if (running && times.size > 0)
        {
            if (! stepValid)
            {
                locate (q, curGlobal, curTime, stepStartQ, stepLenQ);
                prevStepIndex = curGlobal;
                stepValid = true;
                if (q - stepStartQ < dq * 0.5 && pulseStarts.size() < pulseStarts.capacity()) pulseStarts.push_back (n);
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
                    if (pulseStarts.size() < pulseStarts.capacity()) pulseStarts.push_back (n);
                }
            }
            if (depth > 0.0)
            {
                const bool rest = times.steps[(size_t) curTime].rest;
                Accent a = Accent::normal;
                if (accents.size > 0)
                {
                    int64_t k = curGlobal % accents.size;
                    if (k < 0) k += accents.size;
                    a = accents.steps[(size_t) k];
                }
                const double peak = a == Accent::strong ? 0.0 : (a == Accent::weak ? -2.0 * depth / 3.0 : -depth / 3.0);
                double gdb;
                if (rest) gdb = -depth;
                else
                {
                    const double fall = clampD (p.pulseFall, 0.0, 1.0);
                    const double frac = fall <= 0.0 ? 0.0 : std::min (1.0, (q - stepStartQ) / (fall * stepLenQ));
                    gdb = std::max (-depth, peak - depth * frac);
                }
                target = std::pow (10.0, gdb / 20.0);
            }
        }
        pulseSmooth += (target - pulseSmooth) * smoothCoef;
        pulseGain = pulseSmooth;

        // ---- voci
        double acc[maxChannels] = {};
        for (auto& v : voices)
        {
            if (! v.active) continue;

            if (v.glideLeft > 0) { v.freq *= v.glideRate; if (--v.glideLeft == 0) v.freq = v.targetFreq; }

            const double half = 0.5 * clampD (p.widthHz, 0.0, 10.0);
            double sum[maxChannels] = {};
            double maxEnv = 0.0;
            const bool inAttack = v.stage == 0 && v.age < attackS;
            const double attackEnv = inAttack ? (double) v.age / (double) attackS : 1.0;
            if (v.stage == 0 && ! inAttack) v.stage = 1;

            for (int i = 0; i < v.nOsc; ++i)
            {
                auto& o = v.osc[(size_t) i];
                // inviluppo del seno
                if (v.stage == 0) o.env = attackEnv;
                else if (v.stage == 1)
                {
                    if (v.age == attackS) o.env = 1.0;
                    const double c = 1.0 - std::exp (-1.0 / (tauD * o.timeScale * sr));
                    o.env += (sustain - o.env) * c;
                }
                else
                    o.env *= std::exp (-1.0 / (tauR * o.timeScale * sr));
                maxEnv = std::max (maxEnv, o.env);

                const double f0 = v.freq * o.ratio;
                // sub e armoniche aggiunte da "quasi puro": niente stonatura
                const double sign = (i % 2 == 0) ? 1.0 : -1.0;
                for (int ch = 0; ch < 2; ++ch)
                {
                    const double f = o.detune ? f0 + (ch == 0 ? -half : half) * sign : f0;
                    double lim = 1.0;
                    if (f >= limitHz) lim = 0.0;
                    else if (f > fadeFrom) lim = (limitHz - f) / (limitHz - fadeFrom);
                    if (lim > 0.0 && f > 0.0)
                        sum[ch] += o.gain * o.env * lim * fastSin (o.phase[ch]);
                    o.phase[ch] += std::max (0.0, f) / sr;
                    if (o.phase[ch] >= 1.0) o.phase[ch] -= std::floor (o.phase[ch]);
                }
            }

            double g = v.velGain * v.norm;
            if (v.stealing)
            {
                g *= v.stealFade;
                v.stealFade -= 1.0 / stealLen;
            }
            double clickV = 0.0;
            if (p.click > 0.0 && v.clickPos < 4)
                clickV = clickShape[v.clickPos] * clampD (p.click, 0.0, 1.0) * 0.8 * v.velGain;
            if (v.clickPos < 4) ++v.clickPos;

            acc[0] += g * sum[0] + clickV;
            acc[1] += g * sum[1] + clickV;

            ++v.age;
            if ((v.stage == 2 && maxEnv < 1e-5) || (v.stealing && v.stealFade <= 0.0) || v.nOsc == 0)
                v.active = false;
        }

        const double outG = p.level * pulseGain;
        if (numChannels == 1)
            out[0][n] = (float) (outG * 0.5 * (acc[0] + acc[1]));
        else
        {
            out[0][n] = (float) (outG * acc[0]);
            out[1][n] = (float) (outG * acc[1]);
        }
    }

    if (p.mono && voices[0].active) lastMonoFreq = voices[0].freq;

    clockQ += numSamples * dq;
    int nv = 0;
    for (auto& v : voices) if (v.active) ++nv;
    viewVoices.store (nv, std::memory_order_relaxed);
    viewStep.store (running && times.size > 0 ? curTime : -1, std::memory_order_relaxed);
    if (running && accents.size > 0)
    {
        int64_t k = curGlobal % accents.size;
        if (k < 0) k += accents.size;
        viewAccent.store ((int) k, std::memory_order_relaxed);
    }
    else viewAccent.store (-1, std::memory_order_relaxed);
}

} // namespace seni
