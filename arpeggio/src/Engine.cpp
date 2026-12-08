// Arpeggio: motore. Vedi Engine.h.

#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace arpeggio
{

namespace
{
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

    // Spazi e punto e virgola separano i passi. La virgola separa i passi nelle righe dei tempi,
    // delle altezze, della durata e dell'ordine (i decimali non servono: si scrivono con il punto).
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

    // Spiega un simbolo che appartiene a un'altra colonna.
    std::string wrongColumn (const std::string& token)
    {
        for (char c : token)
        {
            if (c == '>' ) return quoted (token) + ": the accents > . - go in the accents column";
            if (c == '~' ) return quoted (token) + ": ~ (tie) goes in the length column";
        }
        return {};
    }

    // ---- tempi
    struct TimeToken { int status = 0; double v16 = 0.0; bool rest = false, clipped = false; std::string why; };

    TimeToken readTime (const std::string& token)
    {
        TimeToken r;
        std::string s = lower (token);
        if (auto w = wrongColumn (token); ! w.empty()) { r.status = 1; r.why = w; return r; }
        if (s == "." || s == "-") { r.status = 1; r.why = quoted (token) + ": the accents > . - go in the accents column"; return r; }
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
                if (c == 'r') { r.why = quoted (token) + ": r (reverse) is used only in the order row"; break; }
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

    // ---- altezze: semitoni interi, con segno
    struct PitchToken { int status = 0; int v = 0; bool clipped = false; std::string why; };

    PitchToken readPitch (const std::string& token)
    {
        PitchToken r;
        if (auto w = wrongColumn (token); ! w.empty()) { r.status = 1; r.why = w; return r; }
        std::string s = lower (token);
        if (s == ".") { r.status = 1; r.why = quoted (token) + ": the accents > . - go in the accents column"; return r; }
        size_t i = 0;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
        if (i == s.size()) { r.status = 1; r.why = quoted (token) + ": number of semitones missing"; return r; }
        for (size_t j = i; j < s.size(); ++j)
        {
            const char c = s[j];
            if (std::isdigit ((unsigned char) c)) continue;
            r.status = 1;
            if (c == '.') r.why = quoted (token) + ": whole semitones only (MIDI has no per-note cents)";
            else if (c == 't' || c == 's') r.why = quoted (token) + ": " + std::string (1, c) + " goes in the times column";
            else if (c == 'r') r.why = quoted (token) + ": r (reverse) is used only in the order row";
            else r.why = quoted (token) + ": not a number of semitones, for example 7 or -5";
            return r;
        }
        long v = std::strtol (s.c_str(), nullptr, 10);
        if (v < -48) { v = -48; r.clipped = true; }
        if (v > 48) { v = 48; r.clipped = true; }
        r.v = (int) v;
        return r;
    }

    // ---- accenti: ogni carattere e' un passo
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
                    r.why = quoted (token) + ": numbers go in the other columns; here use > . -";
                else if (c == 's' || c == 'S' || c == 't' || c == 'T')
                    r.why = quoted (token) + ": " + std::string (1, (char) std::tolower ((unsigned char) c)) + " goes in the times column; here use > . -";
                else if (c == '~')
                    r.why = quoted (token) + ": ~ (tie) goes in the length column";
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

    // ---- durata: percentuale del passo (1..100, % facoltativo) oppure ~
    struct DurToken { int status = 0; DurStep v; bool clipped = false; std::string why; };

    DurToken readDuration (const std::string& token)
    {
        DurToken r;
        std::string s = lower (token);
        if (s == "~") { r.v.tie = true; r.v.pct = 100.0; return r; }
        if (s.find ('>') != std::string::npos || s == "." || s == "-") { r.status = 1; r.why = quoted (token) + ": the accents > . - go in the accents column"; return r; }
        if (! s.empty() && s.back() == '%') s.pop_back();
        double v = 0.0;
        if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            r.status = 1;
            r.why = quoted (token) + ": write a percentage of the step (for example 80) or ~ to tie";
            for (char c : s)
            {
                if (c == '~') { r.why = quoted (token) + ": ~ is written on its own, instead of the percentage"; break; }
                if (c == 't' || c == 's') { r.why = quoted (token) + ": " + std::string (1, c) + " goes in the times column"; break; }
            }
            return r;
        }
        if (v <= 0.0) { r.status = 1; r.why = quoted (token) + ": the length must be greater than zero"; return r; }
        if (v < 1.0) { v = 1.0; r.clipped = true; }
        if (v > 100.0) { v = 100.0; r.clipped = true; }
        r.v.pct = v;
        return r;
    }

    // ---- ordine
    struct OrderToken { int status = 0; int v = 0; bool reverse = false; std::string why; };

    OrderToken readOrder (const std::string& token)
    {
        OrderToken r;
        const std::string s = lower (token);
        if (s == "r") { r.reverse = true; return r; }
        // English styles; the Italian words of versions before 0.5 still work in saved projects.
        if (s == "up" || s == "su") { r.v = orderUp; return r; }
        if (s == "down" || s == "giù" || s == "giu" || s == "giu'") { r.v = orderDown; return r; }
        if (s == "up-down" || s == "updown" || s == "su-giù" || s == "su-giu" || s == "su-giu'" || s == "sugiù" || s == "sugiu") { r.v = orderUpDown; return r; }
        if (s == "converge" || s == "conv") { r.v = orderConverge; return r; }
        if (s == "diverge" || s == "div") { r.v = orderDiverge; return r; }
        if (s == "con-div" || s == "condiv" || s == "converge-diverge") { r.v = orderConDiv; return r; }
        if (s == "played" || s == "premute" || s == "come") { r.v = orderPressed; return r; }
        if (s == "chord" || s == "accordo") { r.v = orderChord; return r; }
        if (s == "random" || s == "caso") { r.v = orderRandom; return r; }
        if (s == "random-new" || s == "randomnew" || s == "caso-nuova" || s == "casonuova") { r.v = orderRandomNew; return r; }
        if (s == "random-fixed" || s == "randomfixed" || s == "caso-fisso" || s == "casofisso") { r.v = orderRandomFixed; return r; }
        if (auto w = wrongColumn (token); ! w.empty()) { r.status = 1; r.why = w; return r; }
        bool digits = ! s.empty();
        for (char c : s) digits = digits && std::isdigit ((unsigned char) c);
        if (! digits)
        {
            r.status = 1;
            r.why = quoted (token) + ": use a number from 1 to 8 (1 = the lowest note), a style (up, down, up-down, converge, "
                                     "diverge, con-div, played, chord, random, random-new, random-fixed) or r";
            return r;
        }
        const long v = std::strtol (s.c_str(), nullptr, 10);
        if (v < 1 || v > maxRows) { r.status = 1; r.why = quoted (token) + ": positions go from 1 to 8"; return r; }
        r.v = (int) v;
        return r;
    }

    // ---- offset: un intero con segno
    struct OffsetToken { int status = 0; int v = 0; bool clipped = false; std::string why; };

    OffsetToken readOffset (const std::string& token)
    {
        OffsetToken r;
        if (auto w = wrongColumn (token); ! w.empty()) { r.status = 1; r.why = w; return r; }
        const std::string s = lower (token);
        size_t i = 0;
        if (i < s.size() && (s[i] == '+' || s[i] == '-')) ++i;
        bool digits = i < s.size();
        for (size_t j = i; j < s.size(); ++j) digits = digits && std::isdigit ((unsigned char) s[j]);
        if (! digits)
        {
            r.status = 1;
            r.why = quoted (token) + ": write by how many steps to move the start, for example 2 or -1";
            if (s.find ('.') != std::string::npos) r.why = quoted (token) + ": whole steps only, for example 2 or -1";
            return r;
        }
        long v = std::strtol (s.c_str(), nullptr, 10);
        if (v < -maxSteps) { v = -maxSteps; r.clipped = true; }
        if (v > maxSteps) { v = maxSteps; r.clipped = true; }
        r.v = (int) v;
        return r;
    }

    const char* styleWord (int v)
    {
        switch (v)
        {
            case orderUp: return "up";
            case orderDown: return "down";
            case orderUpDown: return "up-down";
            case orderConverge: return "converge: from the outside to the centre";
            case orderDiverge: return "diverge: from the centre to the outside";
            case orderConDiv: return "converge and diverge";
            case orderPressed: return "as played";
            case orderChord: return "whole chord";
            case orderRandom: return "random";
            case orderRandomNew: return "random, never the same as before";
            case orderRandomFixed: return "random once, then fixed";
            default: break;
        }
        return "";
    }

    bool blank (const std::string& text)
    {
        for (char c : text) if (! std::isspace ((unsigned char) c)) return false;
        return true;
    }

    // Maschere delle scale (bit i = grado di i semitoni sopra la tonica).
    constexpr int scaleMasks[numScales] = {
        0b101010110101,  // maggiore            0 2 4 5 7 9 11
        0b010110101101,  // minore naturale     0 2 3 5 7 8 10
        0b100110101101,  // minore armonica     0 2 3 5 7 8 11
        0b101010101101,  // minore melodica     0 2 3 5 7 9 11
        0b011010101101,  // dorica              0 2 3 5 7 9 10
        0b010110101011,  // frigia              0 1 3 5 7 8 10
        0b101011010101,  // lidia               0 2 4 6 7 9 11
        0b011010110101,  // misolidia           0 2 4 5 7 9 10
        0b010101101011,  // locria              0 1 3 5 6 8 10
        0b001010010101,  // pentatonica maggiore 0 2 4 7 9
        0b010010101001   // pentatonica minore  0 3 5 7 10
    };
    const char* scaleNames[numScales] = { "major", "natural minor", "harmonic minor", "melodic minor", "dorian",
                                          "phrygian", "lydian", "mixolydian", "locrian", "major pentatonic", "minor pentatonic" };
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

const char* scaleName (int type) { return scaleNames[std::max (0, std::min (numScales - 1, type))]; }

int snapToScale (int midi, int tonic, int type)
{
    const int mask = scaleMasks[std::max (0, std::min (numScales - 1, type))];
    auto in = [&] (int m) { int d = (m - tonic) % 12; if (d < 0) d += 12; return (mask >> d) & 1; };
    for (int d = 0; d <= 6; ++d)
    {
        if (in (midi - d)) return midi - d;
        if (in (midi + d)) return midi + d;
    }
    return midi;
}

bool inScale (int midi, int tonic, int type)
{
    const int mask = scaleMasks[std::max (0, std::min (numScales - 1, type))];
    int d = (midi - tonic) % 12;
    if (d < 0) d += 12;
    return ((mask >> d) & 1) != 0;
}

int shiftDegrees (int midi, int deg, int tonic, int type)
{
    const int dir = deg > 0 ? 1 : -1;
    for (int s = 0; s < std::abs (deg); ++s)
    {
        int guard = 0;
        do { midi += dir; } while (! inScale (midi, tonic, type) && ++guard < 12);
    }
    return midi;
}

std::string noteName (int midi)
{
    static const char* names[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    if (midi < 0 || midi > 127) return "";
    return std::string (names[midi % 12]) + std::to_string (midi / 12 - 2);
}

#define ARP_PARSER(NAME, LINE, READ, FILL)                                     \
    bool NAME (const std::string& text, LINE& out)                             \
    {                                                                          \
        LINE l;                                                                \
        forEachToken (text, [&] (const std::string& token)                     \
        {                                                                      \
            if (l.size >= maxSteps) return;                                    \
            const auto r = READ (token);                                       \
            if (r.status == 0) { FILL; }                                       \
        });                                                                    \
        if (l.size == 0 && ! blank (text)) return false;                       \
        out = l;                                                               \
        return true;                                                           \
    }

ARP_PARSER (parseTimes, TimeLine, readTime, l.steps[(size_t) l.size].len16 = r.v16; l.steps[(size_t) l.size].rest = r.rest; ++l.size)
ARP_PARSER (parsePitches, PitchLine, readPitch, l.steps[(size_t) l.size++] = r.v)
ARP_PARSER (parseDurations, DurLine, readDuration, l.steps[(size_t) l.size++] = r.v)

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
    if (l.size == 0 && ! blank (text)) return false;
    out = l;
    return true;
}

bool parseOrder (const std::string& text, OrderLine& out)
{
    OrderLine l;
    bool any = false;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readOrder (token);
        if (r.status != 0) return;
        any = true;
        if (r.reverse) { l.reversed = true; return; }
        if (l.size < maxSteps) l.steps[(size_t) l.size++] = r.v;
    });
    if (! any && ! blank (text)) return false;
    out = l;
    return true;
}

bool parseOffset (const std::string& text, int& out)
{
    int v = 0;
    bool any = false, first = true;
    forEachToken (text, [&] (const std::string& token)
    {
        const auto r = readOffset (token);
        if (r.status != 0 || ! first) return;
        first = false;
        any = true;
        v = r.v;
    });
    if (! any && ! blank (text)) return false;
    out = v;
    return true;
}

std::vector<TokenInfo> describeOffset (const std::string& text, bool orderRow)
{
    std::vector<TokenInfo> out;
    bool used = false;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readOffset (token);
        if (r.status != 0) info.what = r.why;
        else if (used) info.what = quoted (token) + ": one number is enough, ignored";
        else
        {
            used = true;
            info.ok = true;
            if (r.v == 0) info.what = "no shift";
            else
            {
                const int a = std::abs (r.v);
                const std::string unit = orderRow ? (a == 1 ? " position" : " positions") : (a == 1 ? " step" : " steps");
                info.what = (orderRow ? "the order starts " : "the row starts ") + std::to_string (a) + unit + (r.v > 0 ? " later" : " earlier");
            }
            if (r.clipped) info.what += " (limited)";
        }
        out.push_back (info);
    });
    return out;
}

void expandOrder (const OrderLine& ol, int N, std::vector<int>& e)
{
    e.clear();
    if (N <= 0) return;
    const size_t cap = (size_t) maxSteps * (size_t) (2 * maxHeld);
    auto add = [&] (int v) { if (e.size() < cap) e.push_back (v); };
    if (N > maxHeld) N = maxHeld;
    // senza allocazioni: si chiama anche dal thread audio
    std::array<int, maxHeld> conv {};
    int convN = 0;
    for (int lo = 1, hi = N; lo <= hi; ++lo, --hi) { conv[(size_t) convN++] = lo; if (hi != lo) conv[(size_t) convN++] = hi; }
    const int count = ol.size > 0 ? ol.size : 1;
    for (int i = 0; i < count; ++i)
    {
        const int tok = ol.size > 0 ? ol.steps[(size_t) i] : orderUp;
        switch (tok)
        {
            case orderUp: for (int k = 1; k <= N; ++k) add (k); break;
            case orderDown: for (int k = N; k >= 1; --k) add (k); break;
            case orderUpDown: for (int k = 1; k <= N; ++k) add (k); for (int k = N - 1; k >= 2; --k) add (k); break;
            case orderConverge: for (int k = 0; k < convN; ++k) add (conv[(size_t) k]); break;
            case orderDiverge: for (int k = convN - 1; k >= 0; --k) add (conv[(size_t) k]); break;
            case orderConDiv:
                // converge e poi diverge, senza ripetere il centro e la prima nota (come su-giu')
                for (int k = 0; k < convN; ++k) add (conv[(size_t) k]);
                for (int k = convN - 2; k >= 1; --k) add (conv[(size_t) k]);
                break;
            case orderPressed: for (int k = 1; k <= N; ++k) add (slotPressed + k); break;
            case orderChord: add (slotChord); break;
            case orderRandom: for (int k = 1; k <= N; ++k) add (slotRandom + k); break;
            case orderRandomNew: for (int k = 1; k <= N; ++k) add (slotRandomNew + k); break;
            case orderRandomFixed: for (int k = 1; k <= N; ++k) add (slotRandomFixed + k); break;
            default: if (tok > 0) add (tok); break;
        }
    }
    if (ol.reversed) std::reverse (e.begin(), e.end());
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
            info.what = (r.rest ? std::string ("rest ") : std::string ("step ")) + formatSixteenths (r.v16) + "/16";
            if (r.clipped) info.what += " (limited)";
        }
        out.push_back (info);
    });
    return out;
}

std::vector<TokenInfo> describePitches (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readPitch (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = r.v == 0 ? std::string ("the note") : (r.v > 0 ? "+" : "") + std::to_string (r.v) + " st";
            if (r.clipped) info.what += " (limited)";
        }
        out.push_back (info);
    });
    return out;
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

std::vector<TokenInfo> describeDurations (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readDuration (token);
        if (r.status != 0) info.what = r.why;
        else if (count >= maxSteps) info.what = quoted (token) + ": beyond 64 steps, ignored";
        else
        {
            ++count;
            info.ok = true;
            info.what = r.v.tie ? std::string ("tied") : fmtNum (r.v.pct, 1) + "%";
            if (r.clipped) info.what += " (limited)";
        }
        out.push_back (info);
    });
    return out;
}

std::vector<TokenInfo> describeOrder (const std::string& text)
{
    std::vector<TokenInfo> out;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        const auto r = readOrder (token);
        if (r.status != 0) info.what = r.why;
        else
        {
            info.ok = true;
            if (r.reverse) info.what = "flips the order";
            else if (r.v < 0) info.what = styleWord (r.v);
            else info.what = "note " + std::to_string (r.v);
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

// ------------------------------------------------------------------- Engine

namespace
{
    void prefix (const TimeLine& t, int64_t& nrpc, std::array<int, maxSteps + 1>& before)
    {
        int c = 0;
        for (int i = 0; i < t.size; ++i)
        {
            before[(size_t) i] = c;
            if (! t.steps[(size_t) i].rest) ++c;
        }
        before[(size_t) t.size] = c;
        nrpc = c;
    }

    template <typename T> T modT (T a, T b) { T r = a % b; return r < 0 ? r + b : r; }

    constexpr uint64_t randomSeed = 0x4172706567676930ull;   // seme fisso

    // Ritardo dello swing per un colpo che parte a s (quarti). Solo i colpi in levare della griglia.
    double swingDelay (double s, double gridOrigin, const Params& p, double stepLen)
    {
        if (p.swing <= 0.0) return 0.0;
        const double g = p.swingGrid == SwingGrid::eighth ? 0.5 : 0.25;
        const double u = (s - gridOrigin) / g;
        const double r = std::round (u);
        if (std::abs (u - r) > 1e-6) return 0.0;
        if ((std::llabs ((long long) r) % 2) == 0) return 0.0;
        return std::min (clampD (p.swing, 0.0, 1.0) * g / 3.0, 0.5 * stepLen);
    }

    bool orderHasFixed (const OrderLine& ol)
    {
        for (int i = 0; i < ol.size; ++i) if (ol.steps[(size_t) i] == orderRandomFixed) return true;
        return false;
    }
}

Engine::Engine()
{
    for (auto& v : vRowNote) v.store (-1);
    for (auto& v : vRowOut) v.store (-1);
    for (auto& v : vOrderNotes) v.store (-1);
    for (auto& v : vPressNotes) v.store (-1);
    rowAssign.fill (-1);
    prepare (48000.0);
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    physical.reserve (128);
    active.reserve (maxHeld + 1);
    scratch.reserve (maxHeld + 1);
    pressScratch.reserve (maxHeld + 1);
    orderExpanded.reserve ((size_t) maxSteps * (size_t) (2 * maxHeld));
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) v = Voice {};
    orderVoiceState = Voice {};
    rowAssign.fill (-1);
    rowPlayed.fill (false);
    refCount.fill (0);
    physical.clear();
    active.clear();
    seqCounter = 0;
    nextNumber = 1;
    pendingAssign = false;
    clockValid = false; wasPlaying = false;
    running = true; pendingStart = false;
    firstBlock = true;
    orderExpandedFor = -1;
    restartValid = false;
    lateUntilQ = -1.0e300;
    patternOriginValid = false;
    rampStartQ = 0.0;
    noteAdded = phraseStarted = false;
    resetRandom();
}

void Engine::setRow (int index, const Row& r)
{
    if (index < 0 || index >= maxRows) return;
    rows[(size_t) index] = r;
    prefix (r.times, rowNrpc[(size_t) index], rowBefore[(size_t) index]);
    rowDirty[(size_t) index] = true;
}

void Engine::setOrderRow (const OrderRow& r)
{
    orderRow = r;
    prefix (r.row.times, orderNrpc, orderBefore);
    orderDirty = true;
    orderExpandedFor = -1;
}

int Engine::soundingCount() const
{
    int c = 0;
    for (int v : refCount) c += v > 0 ? 1 : 0;
    return c;
}

void Engine::emitOn (int n, int note, int vel, std::vector<MidiEvent>& out)
{
    if (refCount[(size_t) note] > 0) out.push_back ({ n, false, note, 0 });   // la stessa nota da un'altra riga: riparte
    out.push_back ({ n, true, note, vel });
    ++refCount[(size_t) note];
}

void Engine::emitOff (int n, int note, std::vector<MidiEvent>& out)
{
    if (refCount[(size_t) note] <= 0) return;
    if (--refCount[(size_t) note] == 0) out.push_back ({ n, false, note, 0 });
}

void Engine::releaseNotes (Voice& v, int n, std::vector<MidiEvent>& out)
{
    for (int i = 0; i < v.outN; ++i) emitOff (n, v.out[(size_t) i], out);
    v.outN = 0;
    v.tie = false;
}

void Engine::endVoice (Voice& v, int n, std::vector<MidiEvent>& out)
{
    releaseNotes (v, n, out);
    v.pending = false;
}

void Engine::allNotesOff (int n, std::vector<MidiEvent>& out)
{
    for (auto& v : voices) { v.outN = 0; v.tie = false; v.pending = false; }
    orderVoiceState.outN = 0; orderVoiceState.tie = false; orderVoiceState.pending = false;
    for (int k = 0; k < 128; ++k)
        if (refCount[(size_t) k] > 0) { out.push_back ({ n, false, k, 0 }); refCount[(size_t) k] = 0; }
}

void Engine::resetCounters()
{
    for (auto& v : voices) v.counting = false;
    orderVoiceState.counting = false;
}

void Engine::resetRandom()
{
    rngState = randomSeed;
    permRandomness = -1.0;
    orderExpandedFor = -1;
    for (auto& v : voices) v.lastBase = -1;
    orderVoiceState.lastBase = -1;
}

double Engine::rnd()
{
    // splitmix64
    rngState += 0x9E3779B97F4A7C15ull;
    uint64_t z = rngState;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return (double) (z >> 11) * (1.0 / 9007199254740992.0);
}

void Engine::sortedActive (const Params& p, std::vector<int>& dest) const
{
    dest.clear();
    for (const auto& h : active) dest.push_back (h.note);
    std::sort (dest.begin(), dest.end());
    const int lim = std::max (1, std::min (maxRows, p.maxNotes));
    if ((int) dest.size() > lim) dest.resize ((size_t) lim);
}

void Engine::applyPitchAssignment (const Params& p, int n, std::vector<MidiEvent>& out)
{
    sortedActive (p, scratch);
    for (int r = 0; r < maxRows; ++r)
    {
        const int want = r < (int) scratch.size() ? scratch[(size_t) r] : -1;
        if (rowAssign[(size_t) r] != want)
        {
            endVoice (voices[(size_t) r], n, out);
            assignRow (r, want);
        }
    }
    pendingAssign = false;
}

bool Engine::pitchAssignmentIsQuiet (const Params& p)
{
    sortedActive (p, scratch);
    for (int r = 0; r < maxRows; ++r)
    {
        const int want = r < (int) scratch.size() ? scratch[(size_t) r] : -1;
        if (rowAssign[(size_t) r] != want && rowAssign[(size_t) r] >= 0 && rowPlayed[(size_t) r]) return false;
    }
    return true;
}

void Engine::freeRowsAbove (int maxNotes, int n, std::vector<MidiEvent>& out)
{
    for (int r = std::max (1, maxNotes); r < maxRows; ++r)
    {
        if (rowAssign[(size_t) r] < 0) continue;
        endVoice (voices[(size_t) r], n, out);
        assignRow (r, -1);
        for (auto& h : active) if (h.row == r) { h.row = -1; h.replaced = true; }
    }
}

void Engine::activeAdded (int note, int vel, const Params& p, int n, std::vector<MidiEvent>& out)
{
    if ((int) active.size() >= maxHeld) return;
    Held h { note, vel, seqCounter++, -1, false };
    const int lim = std::max (1, std::min (maxRows, p.maxNotes));
    if (p.mode == Mode::perNote && p.numbering == Numbering::byOrder)
    {
        const int num = nextNumber++;
        int row = num - 1;
        if (num > lim)
        {
            // oltre il massimo: prende la riga della nota tenuta da piu' tempo
            Held* oldest = nullptr;
            for (auto& o : active)
                if (o.row >= 0 && (oldest == nullptr || o.seq < oldest->seq)) oldest = &o;
            row = oldest != nullptr ? oldest->row : -1;
            if (oldest != nullptr) { oldest->row = -1; oldest->replaced = true; }
        }
        if (row >= 0)
        {
            endVoice (voices[(size_t) row], n, out);
            assignRow (row, note);
            h.row = row;
        }
        active.push_back (h);
        return;
    }
    active.push_back (h);
    if (p.mode == Mode::perNote)
    {
        if (p.reassign == Reassign::now || pitchAssignmentIsQuiet (p)) applyPitchAssignment (p, n, out);
        else pendingAssign = true;
    }
}

void Engine::activeRemoved (int note, const Params& p, int n, std::vector<MidiEvent>& out)
{
    for (size_t i = 0; i < active.size(); ++i)
        if (active[i].note == note) { active.erase (active.begin() + (long) i); break; }
    // la riga della nota rilasciata tace subito
    for (int r = 0; r < maxRows; ++r)
        if (rowAssign[(size_t) r] == note) { endVoice (voices[(size_t) r], n, out); assignRow (r, -1); }
    if (active.empty())
    {
        nextNumber = 1;
        pendingAssign = false;
        if (p.mode == Mode::order) endVoice (orderVoiceState, n, out);
        return;
    }
    if (p.mode == Mode::perNote && p.numbering == Numbering::byPitch)
    {
        if (p.reassign == Reassign::now || pitchAssignmentIsQuiet (p)) applyPitchAssignment (p, n, out);
        else pendingAssign = true;
    }
}

void Engine::handleInput (const MidiEvent& e, const Params& p, int n, std::vector<MidiEvent>& out)
{
    if (e.note < 0 || e.note > 127) return;
    if (e.on && e.velocity > 0)
    {
        const bool wasEmpty = physical.empty();
        if (std::find (physical.begin(), physical.end(), e.note) == physical.end()) physical.push_back (e.note);
        if (p.latch && wasEmpty && ! active.empty())
        {
            // con "tieni" un accordo nuovo sostituisce quello tenuto
            while (! active.empty()) activeRemoved (active.back().note, p, n, out);
            nextNumber = 1;
        }
        for (auto& h : active)
            if (h.note == e.note) { h.velocity = e.velocity; return; }
        const bool wasSilent = active.empty();
        const size_t before = active.size();
        activeAdded (e.note, e.velocity, p, n, out);
        if (active.size() > before)
        {
            noteAdded = true;
            if (wasSilent) phraseStarted = true;
        }
    }
    else
    {
        physical.erase (std::remove (physical.begin(), physical.end(), e.note), physical.end());
        if (! p.latch)
            for (const auto& h : active)
                if (h.note == e.note) { activeRemoved (e.note, p, n, out); break; }
    }
}

void Engine::locate (Voice& v, const TimeLine& tl, int64_t nrpc, const std::array<int, maxSteps + 1>& before,
                     double q, double origin)
{
    const double cycleQ = std::max (1e-9, timesSum16 (tl) / 4.0);
    const double rel = q - origin;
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
    v.curStep = i;
    v.nonRest = (int64_t) cyc * nrpc + before[(size_t) i];
    v.stepStartQ = origin + cyc * cycleQ + acc;
    v.stepLenQ = tl.steps[(size_t) i].len16 / 4.0;
}

int Engine::resolveOrder (Voice& v, int64_t pos, const Params& p, int* notes)
{
    // scratch contiene le note in ordine di altezza (riempito dal chiamante)
    const int N = (int) scratch.size();
    if (N == 0 || orderExpanded.empty()) return 0;
    const int code = orderExpanded[(size_t) modT<int64_t> (pos, (int64_t) orderExpanded.size())];
    const double c = clampD (p.randomness, 0.0, 1.0);
    int idx = 0;
    if (code == slotChord)
    {
        for (int i = 0; i < N; ++i) notes[i] = scratch[(size_t) i];
        orderPos = allPositions;
        v.lastBase = -1;
        return N;
    }
    if (code < slotPressed) idx = (code - 1) % N;
    else if (code < slotChord)
    {
        // la k-esima premuta fra le note in gioco
        std::array<std::pair<int64_t, int>, maxHeld> pressed {};
        int m = 0;
        for (const auto& h : active)
            if (m < maxHeld && std::find (scratch.begin(), scratch.end(), h.note) != scratch.end()) pressed[(size_t) m++] = { h.seq, h.note };
        std::sort (pressed.begin(), pressed.begin() + m);
        const int k = (code - slotPressed - 1) % std::max (1, m);
        const int note = m > 0 ? pressed[(size_t) k].second : scratch[0];
        idx = (int) (std::find (scratch.begin(), scratch.end(), note) - scratch.begin());
    }
    else if (code < slotRandomNew)
    {
        const int k = code - slotRandom;
        const double u = rnd(), w = rnd();
        idx = u < c ? std::min (N - 1, (int) (w * N)) : (k - 1) % N;
    }
    else if (code < slotRandomFixed)
    {
        const int k = code - slotRandomNew;
        const double u = rnd(), w = rnd();
        if (u < c && N > 1)
        {
            const int prev = (int) (std::find (scratch.begin(), scratch.end(), v.lastBase) - scratch.begin());
            if (prev < N) { const int j = std::min (N - 2, (int) (w * (N - 1))); idx = j >= prev ? j + 1 : j; }
            else idx = std::min (N - 1, (int) (w * N));
        }
        else idx = (k - 1) % N;
    }
    else
    {
        const int k = code - slotRandomFixed;
        idx = fixedPerm[(size_t) ((k - 1) % N)] % N;
    }
    orderPos = idx;
    notes[0] = scratch[(size_t) idx];
    v.lastBase = notes[0];
    return 1;
}

void Engine::fire (Voice& v, int n, double q, double dq, std::vector<MidiEvent>& out)
{
    v.pending = false;
    releaseNotes (v, n, out);
    for (int i = 0; i < v.pN; ++i)
    {
        emitOn (n, v.pNotes[(size_t) i], v.pVel, out);
        v.out[(size_t) i] = v.pNotes[(size_t) i];
    }
    v.outN = v.pN;
    v.tie = v.pTie;
    v.offAtQ = v.pTie ? std::numeric_limits<double>::infinity() : std::max (v.pendingOffQ, q + dq);
    if (&v >= voices.data() && &v < voices.data() + maxRows) rowPlayed[(size_t) (&v - voices.data())] = true;
}

void Engine::stepVoice (Voice& v, const Row& row, const TimeLine& tl, int64_t nrpc, const std::array<int, maxSteps + 1>& before,
                        double q, double origin, double gridOrigin, double dq, int n, int baseNote, const Params& p, bool canPlay,
                        std::vector<MidiEvent>& out, int orderVoice)
{
    if (tl.size == 0)
    {
        endVoice (v, n, out);
        v.stepValid = false;
        return;
    }
    if (v.pending && q + 1e-9 >= v.pendingAtQ) fire (v, n, q, dq, out);
    if (v.outN > 0 && ! v.tie && q + 1e-9 >= v.offAtQ) releaseNotes (v, n, out);

    bool entered = false;
    if (! v.stepValid)
    {
        // per nota l'offset sposta tutta la riga: parte dal passo "offset"
        double shift = 0.0;
        if (! orderVoice && row.offset != 0)
        {
            if (row.offset > 0) for (int i = 0; i < row.offset; ++i) shift += tl.steps[(size_t) (i % tl.size)].len16 / 4.0;
            else for (int i = row.offset; i < 0; ++i) shift -= tl.steps[(size_t) modT (i, tl.size)].len16 / 4.0;
        }
        locate (v, tl, nrpc, before, q, origin - shift);
        v.stepValid = true;
        entered = q - v.stepStartQ < dq * 0.5 || (q < lateUntilQ && v.stepStartQ + 1e-9 >= lateFromQ);
    }
    else
    {
        int guard = 0;
        while (q + 1e-9 >= v.stepStartQ + v.stepLenQ && guard++ < 64)
        {
            if (! tl.steps[(size_t) v.curStep].rest) ++v.nonRest;
            v.stepStartQ += v.stepLenQ;
            v.curStep = (v.curStep + 1) % tl.size;
            v.stepLenQ = tl.steps[(size_t) v.curStep].len16 / 4.0;
            entered = true;
        }
    }
    if (! entered) return;

    // stesso passo ripreso entro la finestra della ripartenza: niente conteggi, solo le note che mancano
    const bool reentry = v.entryCounted && std::abs (v.stepStartQ - v.lastEnteredQ) < 1e-9;
    const bool rest = tl.steps[(size_t) v.curStep].rest;
    const bool hasNotes = orderVoice ? ! scratch.empty() : baseNote >= 0;
    int64_t giro = 0;
    bool plays = false;
    if (reentry) { giro = v.entryGiro; plays = v.entryPlays; }
    else
    {
        v.lastEnteredQ = v.stepStartQ;
        v.entryCounted = false;
        if (canPlay && hasNotes)
        {
            if (! v.counting) { v.counting = true; v.count = 0; }
            const int64_t giroLen = orderVoice ? std::max<int64_t> (1, (int64_t) orderExpanded.size()) : (int64_t) tl.size;
            const int64_t idx = v.count;
            if (! orderVoice || ! rest) ++v.count;
            giro = idx / giroLen;
            plays = ! rest && (p.repetitions <= 0 || idx < (int64_t) p.repetitions * giroLen);
            v.entryCounted = true;
        }
        v.entryGiro = giro;
        v.entryPlays = plays;
        if (! plays)
        {
            // pausa, ripetizioni finite o niente da suonare: la nota legata finisce qui
            v.pending = false;
            if (v.tie) releaseNotes (v, n, out);
            return;
        }
    }
    if (! plays) return;

    int bases[maxHeld] {};
    const int nb = orderVoice ? resolveOrder (v, v.nonRest + row.offset, p, bases) : (bases[0] = baseNote, 1);
    const int64_t k = v.nonRest;
    auto at = [k] (int size) { return (size_t) modT<int64_t> (k, (int64_t) size); };
    const int interval = row.pitches.size > 0 ? row.pitches.steps[at (row.pitches.size)] : 0;
    const int transp = p.transpSteps > 0 ? (int) (giro % (int64_t) (p.transpSteps + 1)) * p.transpDist : 0;
    const int tonic = ((p.tonic % 12) + 12) % 12;
    int notes[maxRows] {};
    int nn = 0;
    for (int i = 0; i < nb && nn < maxRows; ++i)
    {
        int pitch = bases[i] + interval;
        if (p.scaleOn)
        {
            pitch = snapToScale (pitch, tonic, p.scaleType);
            if (transp != 0) pitch = shiftDegrees (pitch, transp, tonic, p.scaleType);
        }
        else pitch += transp;
        if (pitch < 0 || pitch > 127) continue;
        if (std::find (notes, notes + nn, pitch) != notes + nn) continue;
        notes[nn++] = pitch;
    }
    if (nn == 0)
    {
        if (! reentry) { v.pending = false; if (v.tie) releaseNotes (v, n, out); }
        return;
    }
    const Accent a = row.accents.size > 0 ? row.accents.steps[at (row.accents.size)] : Accent::normal;
    int vel = a == Accent::strong ? velStrong : a == Accent::weak ? velWeak : velNormal;
    const DurStep d = row.durations.size > 0 ? row.durations.steps[at (row.durations.size)] : DurStep {};
    const double delay = swingDelay (v.stepStartQ, gridOrigin, p, v.stepLenQ);
    const double onsetQ = v.stepStartQ + delay;
    if (p.velTime16 > 0.0)
    {
        const double r = clampD ((onsetQ - rampStartQ) / (p.velTime16 / 4.0), 0.0, 1.0);
        vel = (int) std::lround (vel * (1.0 + r * ((double) clampD (p.velTarget, 1, 127) / velNormal - 1.0)));
    }
    vel = std::max (1, std::min (127, vel));
    const double offQ = d.tie ? std::numeric_limits<double>::infinity()
                              : onsetQ + (v.stepLenQ - delay) * clampD (d.pct, 1.0, 100.0) / 100.0;

    if (reentry)
    {
        if (v.pending)
        {
            for (int i = 0; i < nn; ++i) v.pNotes[(size_t) i] = notes[i];
            v.pN = nn; v.pVel = vel; v.pTie = d.tie; v.pendingOffQ = offQ;
            return;
        }
        // tiene le note che ci sono gia', spegne quelle in piu' e accende quelle nuove
        int keep = 0;
        for (int i = 0; i < v.outN; ++i)
        {
            const int note = v.out[(size_t) i];
            if (std::find (notes, notes + nn, note) != notes + nn) v.out[(size_t) keep++] = note;
            else emitOff (n, note, out);
        }
        v.outN = keep;
        for (int i = 0; i < nn; ++i)
            if (std::find (v.out.begin(), v.out.begin() + v.outN, notes[i]) == v.out.begin() + v.outN && v.outN < maxRows)
            {
                emitOn (n, notes[i], vel, out);
                v.out[(size_t) v.outN++] = notes[i];
            }
        v.tie = d.tie;
        v.offAtQ = d.tie ? std::numeric_limits<double>::infinity() : std::max (offQ, q + dq);
        if (! orderVoice) rowPlayed[(size_t) (&v - voices.data())] = true;
        return;
    }
    v.pending = true;
    v.pendingAtQ = onsetQ;
    v.pendingOffQ = offQ;
    for (int i = 0; i < nn; ++i) v.pNotes[(size_t) i] = notes[i];
    v.pN = nn; v.pVel = vel; v.pTie = d.tie;
    if (q + 1e-9 >= onsetQ) fire (v, n, q, dq, out);
}

double Engine::patternOriginAt (double q, double origin, double barQ, const Params& p) const
{
    switch (p.restart)
    {
        case Restart::onNote: return restartValid ? restartQ : origin;
        case Restart::everyN:
        {
            const int N = std::max (1, std::min (64, p.restartEvery));
            const double I = p.restartUnit == RestartUnit::bars ? N * barQ : N / 4.0;
            return origin + std::floor ((q - origin) / I + 1e-9) * I;
        }
        case Restart::always: break;
    }
    return origin;
}

void Engine::restartPattern (int n, std::vector<MidiEvent>& out)
{
    for (auto& v : voices) { endVoice (v, n, out); v.stepValid = false; }
    endVoice (orderVoiceState, n, out);
    orderVoiceState.stepValid = false;
    resetCounters();
}

void Engine::process (int numSamples, const std::vector<MidiEvent>& in, const Params& p, const Transport& t,
                      std::vector<MidiEvent>& out)
{
    out.clear();
    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);
    const int lim = std::max (1, std::min (maxRows, p.maxNotes));
    const double barQ = std::max (0.25, t.barQ);
    const double joinQ = joinWindowSeconds * bpm / 60.0;

    // ---- cambi di impostazioni: nessuna nota resta appesa
    if (firstBlock)
    {
        lastMode = p.mode; lastNumbering = p.numbering; lastMax = lim; lastLatch = p.latch;
        firstBlock = false;
    }
    if (p.mode != lastMode || p.numbering != lastNumbering)
    {
        allNotesOff (0, out);
        rowAssign.fill (-1);
        rowPlayed.fill (false);
        for (auto& h : active) { h.row = -1; h.replaced = false; }
        pendingAssign = false;
        if (p.mode == Mode::perNote)
        {
            if (p.numbering == Numbering::byPitch) applyPitchAssignment (p, 0, out);
            else
            {
                std::sort (active.begin(), active.end(), [] (const Held& a, const Held& b) { return a.seq < b.seq; });
                int r = 0;
                for (auto& h : active) { if (r < lim) { h.row = r; assignRow (r, h.note); } ++r; }
                nextNumber = (int) active.size() + 1;
            }
        }
        for (auto& v : voices) v.stepValid = false;
        orderVoiceState.stepValid = false;
        resetCounters();
    }
    else if (lim != lastMax && p.mode == Mode::perNote)
    {
        if (p.numbering == Numbering::byPitch) applyPitchAssignment (p, 0, out);
        else if (lim < lastMax) freeRowsAbove (lim, 0, out);
    }
    if (lastLatch && ! p.latch)
    {
        // "tieni" spento: escono le note non piu' premute
        for (size_t i = active.size(); i-- > 0;)
            if (std::find (physical.begin(), physical.end(), active[i].note) == physical.end())
                activeRemoved (active[i].note, p, 0, out);
    }
    lastMode = p.mode; lastNumbering = p.numbering; lastMax = lim; lastLatch = p.latch;

    for (int r = 0; r < maxRows; ++r)
        if (rowDirty[(size_t) r]) { endVoice (voices[(size_t) r], 0, out); voices[(size_t) r].stepValid = false; rowDirty[(size_t) r] = false; }
    if (orderDirty) { endVoice (orderVoiceState, 0, out); orderVoiceState.stepValid = false; orderDirty = false; }

    // ---- orologio e Avvio (come negli altri plugin)
    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25 : p.startQuant == StartQuant::bar ? barQ : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    const bool transportStarted = t.playing && ! wasPlaying;
    const bool transportStopped = ! t.playing && wasPlaying;
    wasPlaying = t.playing;
    bool jumped = false;
    if (t.playing && t.hasPpq)
    {
        if (! clockValid || std::abs (t.ppq - clockQ) > std::max (0.01, 4.0 * dq))
            jumped = clockValid;
        clockQ = t.ppq;
        if (! clockValid) prevQ = clockQ;
        clockValid = true;
    }
    else if (! clockValid)
    {
        clockQ = 0.0;
        prevQ = 0.0;
        clockValid = true;
    }
    if (transportStarted || transportStopped || jumped)
    {
        allNotesOff (0, out);
        for (auto& v : voices) v.stepValid = false;
        orderVoiceState.stepValid = false;
        prevQ = clockQ;
    }
    if (transportStarted || jumped)
    {
        // giri, velocity e ripartenza contano da qui; il generatore casuale riparte con il trasporto
        resetCounters();
        rampStartQ = clockQ;
        restartValid = false;
        lateUntilQ = -1.0e300;
        if (transportStarted) resetRandom();
    }

    if (! p.run)
    {
        if (running || pendingStart) allNotesOff (0, out);
        running = false; pendingStart = false;
    }
    else
    {
        if (! running && ! pendingStart) { pendingStart = true; startAtQ = quantized (clockQ); }
        else if (p.refStart && (transportStarted || jumped || ! originByStart))
        {
            if (running) allNotesOff (0, out);
            running = false;
            pendingStart = true;
            startAtQ = quantized (clockQ);
        }
    }
    if (p.refStart != originByStart) { for (auto& v : voices) v.stepValid = false; orderVoiceState.stepValid = false; }
    originByStart = p.refStart;

    // ---- ordine espanso e permutazione di caso-fisso (scratch: note in gioco)
    auto ensureOrder = [&]
    {
        const int N = (int) scratch.size();
        if (N != orderExpandedFor)
        {
            expandOrder (orderRow.order, N, orderExpanded);
            orderExpandedFor = N;
            permRandomness = -1.0;
        }
        const double c = clampD (p.randomness, 0.0, 1.0);
        if (N > 0 && orderHasFixed (orderRow.order) && std::lround (c * 100.0) != std::lround (permRandomness * 100.0))
        {
            for (int i = 0; i < maxRows; ++i) fixedPerm[(size_t) i] = i;
            for (int i = N - 1; i >= 1; --i)
            {
                const double u = rnd(), w = rnd();
                if (u < c) std::swap (fixedPerm[(size_t) i], fixedPerm[(size_t) std::min (i, (int) (w * (i + 1)))]);
            }
            permRandomness = c;
        }
    };
    if (p.mode == Mode::order) { sortedActive (p, scratch); ensureOrder(); }

    // ---- campione per campione
    size_t ei = 0;
    for (int n = 0; n < numSamples; ++n)
    {
        const double q = clockQ + n * dq;
        while (ei < in.size() && in[ei].sample <= n) handleInput (in[ei++], p, n, out);

        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart) originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            for (auto& v : voices) v.stepValid = false;
            orderVoiceState.stepValid = false;
            resetCounters();
            resetRandom();
            rampStartQ = q;
            restartValid = false;
            lateUntilQ = -1.0e300;
        }
        const double origin = p.refStart ? originQ : 0.0;

        if (phraseStarted)
        {
            // prima nota dopo il silenzio: giri e velocity ricominciano
            phraseStarted = false;
            resetCounters();
            rampStartQ = q;
        }
        if (noteAdded)
        {
            noteAdded = false;
            if (p.restart == Restart::onNote && running)
            {
                // le note che arrivano entro la finestra si uniscono alla ripartenza appena fatta
                const bool join = restartValid && q + 1e-9 >= restartQ && q - restartQ < joinQ;
                if (p.mode == Mode::perNote && p.numbering == Numbering::byPitch && pendingAssign) applyPitchAssignment (p, n, out);
                if (! join) { restartValid = true; restartQ = q; }
                lateFromQ = restartQ;
                lateUntilQ = restartQ + joinQ;
                if (join) { for (auto& v : voices) v.stepValid = false; orderVoiceState.stepValid = false; }
            }
        }
        const double po = patternOriginAt (q, origin, barQ, p);
        if (! patternOriginValid) { patternOriginValid = true; lastPatternOrigin = po; }
        else if (std::abs (po - lastPatternOrigin) > 1e-9)
        {
            lastPatternOrigin = po;
            restartPattern (n, out);
            if (p.velRestart) rampStartQ = q;
        }

        // riassegnamento per altezza all'inizio della battuta
        if (pendingAssign && p.mode == Mode::perNote && p.numbering == Numbering::byPitch)
        {
            const double a = std::floor ((prevQ - origin) / barQ + 1e-9), b = std::floor ((q - origin) / barQ + 1e-9);
            if (b > a || std::abs ((q - origin) / barQ - b) < 0.5 * dq / barQ) applyPitchAssignment (p, n, out);
        }

        if (p.mode == Mode::perNote)
        {
            for (int r = 0; r < maxRows; ++r)
            {
                const int base = r < lim ? rowAssign[(size_t) r] : -1;
                stepVoice (voices[(size_t) r], rows[(size_t) r], rows[(size_t) r].times, rowNrpc[(size_t) r], rowBefore[(size_t) r],
                           q, po, origin, dq, n, base, p, running, out, 0);
            }
        }
        else
        {
            sortedActive (p, scratch);
            ensureOrder();
            stepVoice (orderVoiceState, orderRow.row, orderRow.row.times, orderNrpc, orderBefore,
                       q, po, origin, dq, n, -1, p, running, out, 1);
        }
        prevQ = q;
    }
    clockQ += numSamples * dq;

    // ---- disegno
    for (int r = 0; r < maxRows; ++r)
    {
        vRowNote[(size_t) r].store (r < lim && p.mode == Mode::perNote ? rowAssign[(size_t) r] : -1, std::memory_order_relaxed);
        vRowOut[(size_t) r].store (p.mode == Mode::perNote ? voices[(size_t) r].firstOut() : (r == 0 ? orderVoiceState.firstOut() : -1), std::memory_order_relaxed);
    }
    sortedActive (p, scratch);
    for (int i = 0; i < maxHeld; ++i) vOrderNotes[(size_t) i].store (i < (int) scratch.size() ? scratch[(size_t) i] : -1, std::memory_order_relaxed);
    {
        std::array<std::pair<int64_t, int>, maxHeld> pressed {};
        int m = 0;
        for (const auto& h : active)
            if (m < maxHeld && std::find (scratch.begin(), scratch.end(), h.note) != scratch.end()) pressed[(size_t) m++] = { h.seq, h.note };
        std::sort (pressed.begin(), pressed.begin() + m);
        for (int i = 0; i < maxHeld; ++i) vPressNotes[(size_t) i].store (i < m ? pressed[(size_t) i].second : -1, std::memory_order_relaxed);
    }
    vHeld.store ((int) active.size(), std::memory_order_relaxed);
    vOrderPos.store (orderVoiceState.outN > 0 ? orderPos : -1, std::memory_order_relaxed);
    vQ.store (clockQ - (p.refStart ? originQ : 0.0), std::memory_order_relaxed);
    vPatternOrigin.store ((patternOriginValid ? lastPatternOrigin : 0.0) - (p.refStart ? originQ : 0.0), std::memory_order_relaxed);
    vRun.store (running, std::memory_order_relaxed);
}

} // namespace arpeggio
