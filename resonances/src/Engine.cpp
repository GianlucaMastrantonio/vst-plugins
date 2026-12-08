// Risonanze: motore. Vedi Engine.h.

#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <complex>
#include <cstdio>
#include <cstdlib>

namespace riso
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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is not used in Resonances"; break; }
                if (c == '~') { r.why = quoted (token) + ": ~ (glide) goes in the notes row"; break; }
                if (std::isalpha ((unsigned char) c)) { r.why = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, use t or s (notes go in their own row)"; break; }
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


    const char* italianNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

// ---- riga delle note (accordi con +, ~ per scivolare)
    struct ChordToken { int status = 0; Chord chord; bool clipped = false; std::string why; };

    ChordToken readChord (const std::string& token)
    {
        ChordToken r;
        std::string s = token;
        if (! s.empty() && s.front() == '~') { r.chord.glide = true; s.erase (0, 1); }
        if (! s.empty() && s.back() == '~')
        {
            if (r.chord.glide) { r.status = 1; r.why = quoted (token) + ": ~ repeated, once is enough"; return r; }
            r.chord.glide = true; s.pop_back();
        }
        if (s.empty()) { r.status = 1; r.why = quoted (token) + ": note missing"; return r; }
        if (s.find ('~') != std::string::npos) { r.status = 1; r.why = quoted (token) + ": ~ goes at the start or at the end, for example E3~"; return r; }
        std::vector<std::string> parts;
        std::string cur;
        for (char c : s)
        {
            if (c == '+') { parts.push_back (cur); cur.clear(); }
            else cur.push_back (c);
        }
        parts.push_back (cur);
        if (parts.size() > (size_t) maxChordNotes)
        {
            r.status = 1; r.why = quoted (token) + ": at most 4 notes per chord"; return r;
        }
        for (const auto& part : parts)
        {
            if (part.empty()) { r.status = 1; r.why = quoted (token) + ": a note is missing between the +"; return r; }
            const std::string lp = lower (part);
            if (lp == "s" || std::isdigit ((unsigned char) lp[0]))
            {
                r.status = 1;
                r.why = quoted (token) + ": numbers and s go in the times row, here only notes like A2 or C3+E3";
                return r;
            }
            if (lp.find ('r') != std::string::npos && lp.size() >= 2 && lp.back() == 'r')
            {
                r.status = 1; r.why = quoted (token) + ": r (reverse) is not used in Resonances"; return r;
            }
            int midi = 60;
            std::string why;
            if (! parseNoteName (part, midi, why)) { r.status = 1; r.why = quoted (part) + ": " + why; return r; }
            if (midiToHz (midi) < minNoteHz) { r.status = 1; r.why = quoted (part) + ": note too low, below 20 Hz"; return r; }
            // si ricorda se la nota era scritta con il bemolle, per riscriverla uguale
            size_t k = 1;
            for (const char* n : { "sol", "do", "re", "mi", "fa", "la", "si" })
                if (lp.compare (0, std::char_traits<char>::length (n), n) == 0) { k = std::char_traits<char>::length (n); break; }
            r.chord.flat[(size_t) r.chord.size] = k < lp.size() && lp[k] == 'b';
            r.chord.midi[(size_t) r.chord.size++] = midi;
        }
        return r;
    }

    double softLimit (double x)
    {
        const double a = std::abs (x);
        if (a <= 0.9) return x;
        const double y = 0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1);
        return x < 0.0 ? -y : y;
    }

    // Lagrange di terzo ordine sui punti -1, 0, 1, 2 intorno alla parte intera del ritardo.
    inline void lagrangeCoeffs (double d, double h[4])
    {
        h[0] = -d * (d - 1.0) * (d - 2.0) / 6.0;
        h[1] = (d + 1.0) * (d - 1.0) * (d - 2.0) / 2.0;
        h[2] = -(d + 1.0) * d * (d - 2.0) / 2.0;
        h[3] = (d + 1.0) * d * (d - 1.0) / 6.0;
    }

    // Risposta del lettore frazionario a w: ritardo di fase e modulo.
    void lagrangeResponse (double D, double w, double& phaseDelay, double& mag)
    {
        const double i = std::floor (D), d = D - i;
        double h[4];
        lagrangeCoeffs (d, h);
        std::complex<double> H = 0.0;
        for (int k = 0; k < 4; ++k)
            H += h[k] * std::exp (std::complex<double> (0.0, -w * (i + k - 1.0)));
        mag = std::abs (H);
        double ph = -std::arg (H);
        // il ritardo vero e' vicino a D: si sceglie il ramo della fase piu' vicino
        const double target = D * w;
        while (ph < target - pi) ph += 2.0 * pi;
        while (ph > target + pi) ph -= 2.0 * pi;
        phaseDelay = ph / w;
    }
}

// --------------------------------------------------------------- funzioni pubbliche


double midiToHz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }

std::string noteName (int midi, bool preferFlat)
{
    static const char* flatNames[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    const int pc = ((midi % 12) + 12) % 12;
    const int oct = (midi - pc) / 12 - 2;
    return std::string (preferFlat ? flatNames[pc] : italianNames[pc]) + std::to_string (oct);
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
        if (std::isdigit ((unsigned char) t[0])) why = "is a number: here you write notes like A2, C3, E3 (numbers go in the times row)";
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
            info.what = (r.rest ? std::string ("silent ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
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


bool parseChords (const std::string& text, ChordLine& out)
{
    ChordLine l;
    forEachToken (text, [&] (const std::string& token)
    {
        if (l.size >= maxSteps) return;
        const auto r = readChord (token);
        if (r.status == 0) l.steps[(size_t) l.size++] = r.chord;
    });
    if (l.size == 0) return false;
    out = l;
    return true;
}

std::vector<TokenInfo> describeChords (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readChord (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            std::string w = r.chord.glide ? "glides to " : "";
            for (int i = 0; i < r.chord.size; ++i)
            {
                if (i) w += "+";
                w += noteName (r.chord.midi[(size_t) i], r.chord.flat[(size_t) i]);
            }
            if (r.chord.size == 1) w += " " + fmtHz (midiToHz (r.chord.midi[0]));
            else w += " (chord of " + std::to_string (r.chord.size) + ")";
            info.what = w;
        }
        out.push_back (info);
    });
    return out;
}

const std::array<BellMode, numBellModes>& bellModes()
{
    // Campana di chiesa (valori tipici da Rossing): ronzio, prima, terza minore, quinta,
    // nominale e parziali alti; la nota scritta e' la prima.
    static const std::array<BellMode, numBellModes> m { {
        { 0.500, 0.70, 1.60 }, { 1.000, 1.00, 1.00 }, { 1.183, 0.85, 0.90 }, { 1.506, 0.45, 0.80 },
        { 2.000, 0.90, 0.70 }, { 2.514, 0.50, 0.55 }, { 2.662, 0.45, 0.50 }, { 3.011, 0.40, 0.45 },
        { 4.166, 0.30, 0.35 }, { 5.433, 0.25, 0.30 } } };
    return m;
}

double bellWeight (int k, double brightness)
{
    const auto& m = bellModes()[(size_t) k];
    const double tilt = std::pow (m.ratio, -(1.0 - clampD (brightness, 0.0, 1.0)) * 1.5);
    return m.weight * tilt;
}

double stringHarmonicDecay (double brightness) { return 0.1 + 0.9 * clampD (brightness, 0.0, 1.0); }
double stringExciteCutoff (double brightness) { return 2.0 * std::pow (64.0, clampD (brightness, 0.0, 1.0)); }

// ------------------------------------------------------------------- Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    channels = std::max (1, std::min (maxChannels, numChannels));
    lineLen = (int) std::ceil (sr / minNoteHz) + 8;
    for (auto& s : slots)
        for (auto& l : s.line) l.assign ((size_t) lineLen, 0.0f);
    stepStarts.reserve (256);
    reset();
}

void Engine::clearSlot (Slot& s)
{
    s.used = s.excite = s.current = s.gliding = false;
    s.fade = 1.0; s.fadeStep = 0.0; s.env = 0.0;
    for (auto& l : s.line) std::fill (l.begin(), l.end(), 0.0f);
    s.wpos = 0;
    for (int c = 0; c < maxChannels; ++c) { s.y1[c] = s.y2[c] = s.lpx[c] = 0.0; }
    for (auto& m : s.modes) { m.on = false; for (int c = 0; c < maxChannels; ++c) m.u[c] = m.v[c] = 0.0; }
    s.cDecay = s.cBright = s.cHz = -1.0;
}

void Engine::reset()
{
    for (auto& s : slots) clearSlot (s);
    for (int c = 0; c < maxChannels; ++c) hp[c] = hpPrevX[c] = 0.0;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false; stepValid = false;
    curChord = -1;
    for (int i = 0; i < maxSlots; ++i)
    {
        viewMidi[(size_t) i].store (-1); viewLevel[(size_t) i].store (0.0f);
        viewCurrent[(size_t) i].store (false); viewHz[(size_t) i].store (0.0f);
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

int Engine::usedSlots() const { int n = 0; for (const auto& s : slots) n += s.used ? 1 : 0; return n; }
int Engine::excitedSlots() const { int n = 0; for (const auto& s : slots) n += (s.used && s.excite) ? 1 : 0; return n; }

double Engine::currentNoteHz (int i) const
{
    for (const auto& s : slots)
        if (s.used && s.current && s.noteIdx == i) return std::exp2 (s.log2Hz);
    return 0.0;
}

void Engine::updateCoeffs (Slot& s, double hz, const Params& p, bool force)
{
    auto same = [] (double a, double b) { return std::abs (a - b) < 1e-12; };
    if (! force && same (s.cDecay, p.decaySec) && same (s.cBright, p.brightness) && same (s.cHz, hz)) return;
    s.cDecay = p.decaySec; s.cBright = p.brightness; s.cHz = hz;
    const double T60 = clampD (p.decaySec, 0.005, 60.0);
    if (s.kind == Kind::string)
    {
        const double f = clampD (hz, minNoteHz, sr / 6.0);
        const double w0 = 2.0 * pi * f / sr;
        // ritardo del lettore: periodo meno il campione del filtro di perdita, poi corretto
        // con il ritardo di fase vero del Lagrange alla fondamentale
        const double target = sr / f - 1.0;
        double D = target, pd = target, mag = 1.0;
        for (int it = 0; it < 3; ++it)
        {
            lagrangeResponse (D, w0, pd, mag);
            D += target - pd;
        }
        s.D = clampD (D, 2.0, (double) lineLen - 4.0);
        lagrangeResponse (s.D, w0, pd, mag);
        const double rho = std::pow (10.0, -3.0 / (f * T60));
        // Il filtro cupo da solo toglie energia alla fondamentale: se ne toglie piu' di quanto
        // chiede il decadimento, la corda si spegnerebbe prima del tempo. Allora si schiarisce
        // quanto basta (succede con decadimenti lunghi sulle note acute).
        const double aMax = std::max (0.0, (1.0 - rho / (0.99999 * std::max (1e-6, mag))) / (2.0 * (1.0 - std::cos (w0))));
        // filtro di perdita [a, 1-2a, a]: fase lineare (armoniche intere), scelto perche' la sesta
        // armonica duri stringHarmonicDecay volte la fondamentale; al massimo a = 0,25
        const double wr = std::min (6.0 * w0, 0.8 * pi);
        const double rhoR = std::pow (10.0, -3.0 / (f * T60 * stringHarmonicDecay (p.brightness)));
        const double R = rhoR / rho;
        const double c0 = 1.0 - std::cos (w0), cr = 1.0 - std::cos (wr);
        const double den = 2.0 * (cr - R * c0);
        const double aWant = den > 1e-12 ? (1.0 - R) / den : 0.0;
        s.a = clampD (std::min (aWant, aMax), 0.0, 0.25);
        s.kx = 1.0 - std::exp (-2.0 * pi * std::min (0.45 * sr, f * stringExciteCutoff (p.brightness)) / sr);
        const double H0 = (1.0 - 2.0 * s.a) + 2.0 * s.a * std::cos (w0);
        s.g = std::min (0.99999, rho / std::max (1e-6, H0 * mag));
        s.e = std::sqrt (std::max (0.0, 1.0 - rho));
    }
    else
    {
        const double f = clampD (hz, minNoteHz, 0.45 * sr);
        double norm2 = 0.0;
        for (int k = 0; k < numBellModes; ++k)
        {
            auto& m = s.modes[(size_t) k];
            const auto& bm = bellModes()[(size_t) k];
            const double fk = f * bm.ratio;
            if (fk < minNoteHz || fk > 0.45 * sr) { m.on = false; continue; }
            const double Tk = T60 * bm.decay;
            const double w = 2.0 * pi * fk / sr;
            m.r = std::pow (10.0, -3.0 / (Tk * sr));
            m.c = std::cos (w);
            m.s = std::sin (w);
            // potenza d'uscita di ogni modo pari a un quarto di quella d'ingresso (rumore bianco),
            // qualunque siano nota e decadimento, come per la corda
            m.b = std::sqrt (std::max (0.0, (1.0 - m.r * m.r) * 0.25));
            m.w = bellWeight (k, p.brightness);
            norm2 += m.w * m.w;
            m.on = true;
        }
        s.bellNorm = norm2 > 0.0 ? 1.0 / std::sqrt (norm2) : 0.0;
    }
}

Engine::Slot* Engine::allocate()
{
    for (auto& s : slots) if (! s.used) return &s;
    Slot* best = nullptr;
    for (auto& s : slots)
        if (! s.current && (best == nullptr || s.env * s.fade < best->env * best->fade)) best = &s;
    if (best == nullptr) best = &slots[0];
    clearSlot (*best);
    return best;
}

void Engine::retire (Slot& s, const Params& p)
{
    s.current = false;
    s.excite = false;
    s.gliding = false;
    if (p.onChange == OnChange::damp) s.fadeStep = 1.0 / std::max (1.0, dampMs * 0.001 * sr);
}

void Engine::process (float* const* io, int numChannels, int numSamples, const Params& p, const Transport& t)
{
    stepStarts.clear();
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

    const double glideFrac = clampD (p.glide, 0.01, 1.0);

    auto newNote = [&] (int midi, int idx)
    {
        Slot* s = allocate();
        clearSlot (*s);
        s->used = true; s->current = true; s->excite = true;
        s->kind = p.kind;
        s->midi = midi; s->noteIdx = idx;
        s->log2Hz = s->fromLog2 = s->toLog2 = std::log2 (midiToHz (midi));
        s->birth = ++birthCounter;
        updateCoeffs (*s, midiToHz (midi), p, true);
    };

    auto enterStep = [&]()
    {
        const bool rest = times.steps[(size_t) curTime].rest;
        if (rest)
        {
            for (auto& s : slots) if (s.used && s.current) { s.excite = false; s.gliding = false; }
            return;
        }
        if (chords.size <= 0) return;
        int64_t ci = curNonRest % chords.size;
        if (ci < 0) ci += chords.size;
        curChord = (int) ci;
        const Chord& ch = chords.steps[(size_t) ci];
        std::array<Slot*, maxSlots> cur {};
        int nCur = 0;
        for (auto& s : slots) if (s.used && s.current) cur[(size_t) nCur++] = &s;
        std::sort (cur.begin(), cur.begin() + nCur, [] (Slot* a, Slot* b) { return a->noteIdx < b->noteIdx; });
        if (ch.glide && nCur > 0)
        {
            glideStartQ = stepStartQ;
            glideLenQ = glideFrac * stepLenQ;
            for (int i = 0; i < ch.size; ++i)
            {
                if (i < nCur)
                {
                    Slot& s = *cur[(size_t) i];
                    s.fromLog2 = s.log2Hz;
                    s.toLog2 = std::log2 (midiToHz (ch.midi[(size_t) i]));
                    s.gliding = true;
                    s.midi = ch.midi[(size_t) i];
                    s.noteIdx = i;
                    s.excite = true;
                    s.fade = 1.0; s.fadeStep = 0.0;
                }
                else newNote (ch.midi[(size_t) i], i);
            }
            for (int i = ch.size; i < nCur; ++i) retire (*cur[(size_t) i], p);
        }
        else
        {
            for (int i = 0; i < nCur; ++i) retire (*cur[(size_t) i], p);
            for (int i = 0; i < ch.size; ++i) newNote (ch.midi[(size_t) i], i);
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
        curNonRest = (int64_t) cyc * nonRestPerCycle + nonRestBefore[(size_t) i];
        stepStartQ = (p.refStart ? originQ : 0.0) + cyc * cycleQ + acc;
        stepLenQ = times.steps[(size_t) i].len16 / 4.0;
        enterStep();
    };

    // coefficienti per i parametri di adesso (decadimento, brillantezza)
    for (auto& s : slots) if (s.used && ! s.gliding) updateCoeffs (s, std::exp2 (s.log2Hz), p, false);

    const double hpR = std::exp (-2.0 * pi * 20.0 / sr);
    const double envC = 1.0 - std::exp (-1.0 / (0.020 * sr));
    const double inGain = std::max (0.0, p.inputGain);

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
        const bool patternOn = running && times.size > 0 && chords.size > 0;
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
        else if (stepValid || running == false)
        {
            stepValid = false;
            for (auto& s : slots) if (s.excite) { s.excite = false; s.gliding = false; }
        }

        // ---- ingresso senza continua, per eccitare
        double x[maxChannels] = {}, xe[maxChannels] = {};
        for (int c = 0; c < numChannels; ++c)
        {
            x[c] = io[c][n];
            hp[c] = hpR * (hp[c] + x[c] - hpPrevX[c]);
            hpPrevX[c] = x[c];
            xe[c] = hp[c] * inGain;
        }

        // ---- risonatori
        double wet[maxChannels] = {};
        for (auto& s : slots)
        {
            if (! s.used) continue;
            if (s.gliding)
            {
                const double frac = clampD ((q - glideStartQ) / std::max (1e-9, glideLenQ), 0.0, 1.0);
                s.log2Hz = s.fromLog2 + (s.toLog2 - s.fromLog2) * frac;
                if (frac >= 1.0) s.gliding = false;
                if ((n & 15) == 0 || ! s.gliding) updateCoeffs (s, std::exp2 (s.log2Hz), p, true);
                else if (s.kind == Kind::string)
                    s.D = clampD (sr / std::exp2 (s.log2Hz) - 1.0, 2.0, (double) lineLen - 4.0);
            }
            const double ex = s.excite ? 1.0 : 0.0;
            double peak = 0.0;
            if (s.kind == Kind::string)
            {
                const double i0 = std::floor (s.D), d = s.D - i0;
                double h[4];
                lagrangeCoeffs (d, h);
                const int ii = (int) i0;
                for (int c = 0; c < numChannels; ++c)
                {
                    const auto& L = s.line[(size_t) c];
                    auto at = [&] (int delay) { int k = s.wpos - delay; if (k < 0) k += lineLen; return (double) L[(size_t) k]; };
                    const double y = h[0] * at (ii - 1) + h[1] * at (ii) + h[2] * at (ii + 1) + h[3] * at (ii + 2);
                    const double lp = s.a * y + (1.0 - 2.0 * s.a) * s.y1[c] + s.a * s.y2[c];
                    s.y2[c] = s.y1[c]; s.y1[c] = y;
                    s.lpx[c] += s.kx * (xe[c] - s.lpx[c]);
                    double w = s.g * lp + s.e * ex * s.lpx[c];
                    if (! std::isfinite (w)) w = 0.0;
                    s.line[(size_t) c][(size_t) s.wpos] = (float) w;
                    const double o = w * s.fade;
                    wet[c] += o;
                    peak = std::max (peak, std::abs (o));
                }
                if (++s.wpos >= lineLen) s.wpos = 0;
            }
            else
            {
                for (int c = 0; c < numChannels; ++c)
                {
                    double o = 0.0;
                    for (auto& m : s.modes)
                    {
                        if (! m.on) continue;
                        const double u = m.r * (m.c * m.u[c] - m.s * m.v[c]) + m.b * ex * xe[c];
                        const double v = m.r * (m.s * m.u[c] + m.c * m.v[c]);
                        m.u[c] = u; m.v[c] = v;
                        o += m.w * v;
                    }
                    o *= s.bellNorm * s.fade;
                    if (! std::isfinite (o)) { o = 0.0; for (auto& m : s.modes) m.u[c] = m.v[c] = 0.0; }
                    wet[c] += o;
                    peak = std::max (peak, std::abs (o));
                }
            }
            s.env += (peak - s.env) * envC;
            if (s.fadeStep > 0.0)
            {
                s.fade -= s.fadeStep;
                if (s.fade <= 0.0) { clearSlot (s); continue; }
            }
            if (! s.excite && ! s.current && s.env < 1e-6 && (n & 63) == 0) clearSlot (s);
            else if (! s.excite && s.current && s.env < 1e-7 && (n & 63) == 0 && ! running) clearSlot (s);
        }

        for (int c = 0; c < numChannels; ++c)
            io[c][n] = (float) (p.dryGain * x[c] + softLimit (p.wetGain * wet[c]));
    }

    clockQ += numSamples * dq;
    viewStepIdx.store (running && times.size > 0 && chords.size > 0 ? curTime : -1, std::memory_order_relaxed);
    const bool restNow = times.size > 0 && times.steps[(size_t) curTime].rest;
    viewChordIdx.store (running && chords.size > 0 && ! restNow ? curChord : -1, std::memory_order_relaxed);
    for (int i = 0; i < maxSlots; ++i)
    {
        const auto& s = slots[(size_t) i];
        viewMidi[(size_t) i].store (s.used ? s.midi : -1, std::memory_order_relaxed);
        viewLevel[(size_t) i].store (s.used ? (float) s.env : 0.0f, std::memory_order_relaxed);
        viewCurrent[(size_t) i].store (s.used && s.current && s.excite, std::memory_order_relaxed);
        viewHz[(size_t) i].store (s.used ? (float) std::exp2 (s.log2Hz) : 0.0f, std::memory_order_relaxed);
    }
}

} // namespace riso
