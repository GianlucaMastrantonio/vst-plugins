#include "SoundEngine.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace impulsi
{

namespace
{
    constexpr double pi = 3.14159265358979323846;

    double clampd (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }
    double dbToGain (double db) { return std::pow (10.0, db / 20.0); }

    struct Alias { const char* word; int sound; };
    const Alias aliases[] = {
        { "click", click }, { "clic", click },
        { "ping", ping },
        { "sub", sub },
        { "rumore", rumore }, { "noise", rumore },
        { "digitale", digitale }, { "digital", digitale },
        { "raffica", raffica }, { "burst", raffica }, { "buzz", raffica }, { "treno", raffica },
        { "pausa", pausa }, { "rest", pausa },
    };

    // -2 = token non riconosciuto
    int soundFromToken (const std::string& tok)
    {
        if (tok == "." || tok == "_" || tok == "-" || tok == "s")   // "s" da sola: pausa (dalla 0.2)
            return pausa;
        if (tok.size() < 2)
            return -2;
        for (const auto& a : aliases)
        {
            const std::string w (a.word);
            if (tok.size() <= w.size() && w.compare (0, tok.size(), tok) == 0)
                return a.sound;
        }
        return -2;
    }
}

Settings::Settings()
{
    for (int i = 0; i < numSounds; ++i)
    {
        const auto& sp = spec (i);
        s[(size_t) i].durMs   = sp.dur.def;
        s[(size_t) i].pitch   = sp.pitch.def;
        s[(size_t) i].chr     = sp.chr.def;
        s[(size_t) i].levelDb = -6.0;
        s[(size_t) i].pan     = 0.0;
        weights[(size_t) i]   = 50.0;
    }
}

const char* soundName (int s)
{
    return s == pausa ? "rest" : displayName (s);
}

bool parseSequence (const std::string& text, Sequence& out)
{
    Sequence q;
    std::string tok;
    bool anySound = false;

    auto flush = [&]
    {
        if (tok.empty()) return;
        const int s = soundFromToken (tok);
        if (s != -2 && q.size < maxSequence)
        {
            q.steps[(size_t) q.size++] = s;
            anySound = anySound || s != pausa;
        }
        tok.clear();
    };

    for (char c : text)
    {
        if (std::isspace ((unsigned char) c) || c == ',' || c == ';')
            flush();
        else
            tok.push_back ((char) std::tolower ((unsigned char) c));
    }
    flush();

    if (! anySound)
        return false;
    out = q;
    return true;
}

namespace
{
    std::string quoted (const std::string& t) { return "'" + t + "'"; }

    template <typename F>
    void forEachToken (const std::string& text, F&& f)
    {
        std::string tok;
        for (char c : text)
        {
            if (std::isspace ((unsigned char) c) || c == ',' || c == ';')
            {
                if (! tok.empty()) f (tok);
                tok.clear();
            }
            else
                tok.push_back ((char) std::tolower ((unsigned char) c));
        }
        if (! tok.empty()) f (tok);
    }

    bool isNumberLike (const std::string& t)
    {
        bool digit = false;
        for (char c : t)
        {
            if (std::isdigit ((unsigned char) c)) digit = true;
            else if (c != '.' && c != '/' && c != 't' && c != 'r' && c != 's') return false;
        }
        return digit;
    }
}

std::vector<TokenInfo> describeSequence (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    bool anySound = false;
    forEachToken (text, [&] (const std::string& tok)
    {
        TokenInfo info { tok, false, {} };
        const int s = soundFromToken (tok);
        if (s == -2)
        {
            if (isNumberLike (tok))
                info.what = quoted (tok) + ": no lengths here, only sound names";
            else if (tok == "t")
                info.what = quoted ("t") + ": no triplets here, only sound names";
            else if (tok == "r")
                info.what = quoted ("r") + ": no reverse here, only sound names";
            else if (tok == "~")
                info.what = quoted ("~") + ": no glide here, only sound names";
            else if (tok.size() < 2)
                info.what = quoted (tok) + ": one letter is not enough (cl pi su no di bu)";
            else
                info.what = quoted (tok) + ": not a sound, ignored";
        }
        else if (count >= maxSequence)
            info.what = quoted (tok) + ": beyond 64 steps, ignored";
        else
        {
            info.ok = true;
            info.what = soundName (s);
            ++count;
            anySound = anySound || s != pausa;
        }
        out.push_back (info);
    });
    if (out.empty())
        out.push_back ({ "", false, "empty sequence: write at least one sound" });
    else if (! anySound && count > 0)
        out.push_back ({ "", false, "only rests: at least one sound is needed, the previous sequence stays" });
    else if (! anySound)
        out.push_back ({ "", false, "no valid sound: the previous sequence stays" });
    return out;
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    reset();
}

void Engine::reset()
{
    for (auto& v : voices)
        v.active = false;
    restart();
    ageCounter = 0;
}

void Engine::restart()
{
    positions.fill (0);
    rng = 0x9E3779B97F4A7C15ull;
}

double Engine::nextUniform()
{
    rng ^= rng >> 12;
    rng ^= rng << 25;
    rng ^= rng >> 27;
    const uint64_t r = rng * 0x2545F4914F6CDD1Dull;
    return (double) (r >> 11) * (1.0 / 9007199254740992.0);
}

int Engine::activeVoices() const
{
    int n = 0;
    for (const auto& v : voices)
        n += v.active ? 1 : 0;
    return n;
}

Engine::Voice& Engine::allocate()
{
    int playing = 0;
    Voice* oldest = nullptr;
    for (auto& v : voices)
    {
        if (v.active && ! v.fading)
        {
            ++playing;
            if (oldest == nullptr || v.age < oldest->age) oldest = &v;
        }
    }

    // Troppe voci: la piu' vecchia si spegne in 1 ms invece di essere tagliata.
    if (playing >= maxActive && oldest != nullptr)
    {
        oldest->fading = true;
        oldest->fadePos = 0;
        oldest->fadeLen = std::max (1, (int) std::lround (0.001 * sr));
    }

    for (auto& v : voices)
        if (! v.active)
            return v;

    Voice* best = &voices[0];
    double bestDone = -1.0;
    for (auto& v : voices)
    {
        const double done = v.fading ? (double) v.fadePos / v.fadeLen : -0.5;
        if (done > bestDone) { bestDone = done; best = &v; }
    }
    return *best;
}

namespace
{
    template <typename V>
    void setSvf (V& v, double fc, double q, double sr)
    {
        const double g = std::tan (pi * clampd (fc, 10.0, 0.45 * sr) / sr);
        const double k = 1.0 / q;
        v.a1 = 1.0 / (1.0 + g * (g + k));
        v.a2 = g * v.a1;
        v.a3 = g * v.a2;
        v.ic1 = v.ic2 = 0.0;
    }
}

double Engine::tickSvf (Voice& v, double in, bool bandpass)
{
    const double v3 = in - v.ic2;
    const double v1 = v.a1 * v.ic1 + v.a2 * v3;
    const double v2 = v.ic2 + v.a2 * v.ic1 + v.a3 * v3;
    v.ic1 = 2.0 * v1 - v.ic1;
    v.ic2 = 2.0 * v2 - v.ic2;
    return bandpass ? v1 : v2;
}

void Engine::start (Voice& v, int type, const SoundSettings& s, double velocity)
{
    const uint32_t seed = v.noise;
    v = Voice();
    v.noise = seed;
    v.active = true;
    v.type = type;
    v.age = ++ageCounter;

    const double vel = clampd (velocity, 0.0, 1.0);
    const double durMs = s.durMs * (0.7 + 0.3 * vel);
    v.len     = std::max (4, (int) std::lround (durMs * sr / 1000.0));
    v.fadeOut = std::max (1, std::min (v.len / 4, (int) std::lround (0.001 * sr)));
    v.env     = 1.0;
    v.envMul  = std::exp (-6.9 / v.len);  // -60 dB a fine durata
    v.amp     = dbToGain (s.levelDb) * (0.1 + 0.9 * vel);

    const double theta = (clampd (s.pan, -1.0, 1.0) + 1.0) * pi / 4.0;
    v.gainL = std::cos (theta);
    v.gainR = std::sin (theta);

    switch (type)
    {
        case click:
        {
            const double q = 0.5 + s.chr * s.chr * 40.0;
            setSvf (v, s.pitch, q, sr);
            // Normalizza il picco della risposta all'impulso a 1.
            Voice probe = v;
            double peak = 0.0;
            const int scan = std::min (v.len, 4096);
            for (int i = 0; i < scan; ++i)
                peak = std::max (peak, std::abs (tickSvf (probe, i == 0 ? 1.0 : 0.0, false)));
            v.norm = 1.0 / std::max (peak, 1e-6);
            break;
        }
        case ping:
        case sub:
        {
            v.f0 = s.pitch;
            v.drop = s.chr;
            v.dropEnv = 1.0;
            const double tauDrop = std::min (0.03 * sr, v.len / 4.0);
            v.dropMul = std::exp (-1.0 / std::max (1.0, tauDrop));
            break;
        }
        case rumore:
        {
            const double fc = clampd (s.pitch, 20.0, 0.45 * sr);
            const double q = 0.5 + (1.0 - s.chr) * (1.0 - s.chr) * 15.0;
            setSvf (v, fc, q, sr);
            // Banda passante normalizzata (k * v1) e livello efficace circa 0.35.
            const double enbw = pi / 2.0 * fc / q;
            v.norm = (1.0 / q) * 0.35 / (0.577 * std::sqrt (std::min (1.0, enbw / (sr / 2.0))));
            v.attack = std::max (1, (int) std::lround (0.0003 * sr));
            break;
        }
        case digitale:
        {
            v.f0 = s.pitch;
            const double bits = 16.0 - 13.0 * clampd (s.chr, 0.0, 1.0);
            v.step = 2.0 / std::pow (2.0, bits);
            v.hold = 1 + (int) std::floor (clampd (s.chr, 0.0, 1.0) * 15.0);
            v.attack = std::max (1, (int) std::lround (0.0001 * sr));
            v.amp *= 0.5;
            // Dalla 0.2: sopra 4 kHz la quadra passa gradualmente a una quadra senza alias,
            // fatta solo delle armoniche dispari sotto 0.45 della frequenza di campionamento.
            v.blWeight = clampd ((v.f0 - 4000.0) / 4000.0, 0.0, 1.0);
            v.blHarmonics = 0;
            if (v.blWeight > 0.0)
                for (int k = 1; k * v.f0 <= 0.45 * sr && v.blHarmonics < 16; k += 2)
                    ++v.blHarmonics;
            break;
        }
        case raffica:
        {
            v.f0 = s.pitch;
            v.phase = 1.0;  // il primo campione e' gia' un click
            const double fc = clampd (500.0 * std::pow (32.0, clampd (s.chr, 0.0, 1.0)), 20.0, 0.45 * sr);
            v.lpA = 1.0 - std::exp (-2.0 * pi * fc / sr);
            v.norm = 0.7 / v.lpA;
            break;
        }
        default: break;
    }
}

int Engine::trigger (const Settings& settings, const Trigger& t, bool silent)
{
    const double r = clampd (settings.randomness, 0.0, 1.0);

    // Sempre lo stesso numero di estrazioni per evento: la serie resta riproducibile.
    const double uChoice = nextUniform();
    const double uPick   = nextUniform();
    const double uDur    = nextSigned();
    const double uPitch  = nextSigned();
    const double uChr    = nextSigned();
    const double uPan    = nextSigned();
    const uint32_t noiseSeed = (uint32_t) (nextUniform() * 4294967295.0) | 1u;

    int type;
    if (t.forced >= 0)
    {
        type = std::min (t.forced, numSounds - 1);
    }
    else
    {
        const int slot = std::max (0, std::min (numSlots - 1, t.slot));
        const auto& q = seqs[(size_t) slot];
        auto& pos = positions[(size_t) slot];
        type = q.size > 0 ? q.steps[(size_t) (pos % q.size)] : click;
        pos = q.size > 0 ? (pos + 1) % q.size : 0;

        if (r > 0.0 && uChoice < r)
        {
            double sum = 0.0;
            for (double w : settings.weights) sum += std::max (0.0, w);
            if (sum > 0.0)
            {
                double target = uPick * sum;
                int chosen = -1;
                for (int i = 0; i < numSounds; ++i)
                {
                    const double w = std::max (0.0, settings.weights[(size_t) i]);
                    if (w <= 0.0) continue;
                    chosen = i;
                    if (target < w) break;
                    target -= w;
                }
                if (chosen >= 0) type = chosen;
            }
        }
    }

    if (type == pausa || silent)
        return type;

    const auto& sp = spec (type);
    SoundSettings s = settings.s[(size_t) type];

    s.durMs = clampd (s.durMs * std::pow (2.0, r * uDur), sp.dur.lo, sp.dur.hi);

    const bool tuned = settings.tune && t.freqHz > 0.0 && (type == ping || type == digitale);
    double pitch = tuned ? t.freqHz : s.pitch;
    pitch *= std::pow (2.0, t.octave + r * uPitch);
    const double lo = tuned ? 20.0 : sp.pitch.lo;
    const double hi = tuned ? 0.45 * sr : std::min (sp.pitch.hi, 0.45 * sr);
    s.pitch = clampd (pitch, lo, hi);

    s.chr = clampd (s.chr + r * uChr * 0.5 * (sp.chr.hi - sp.chr.lo), sp.chr.lo, sp.chr.hi);
    s.pan = clampd (s.pan + r * uPan, -1.0, 1.0);

    Voice& v = allocate();
    v.noise = noiseSeed;
    start (v, type, s, t.velocity);
    return type;
}

void Engine::render (float* left, float* right, int n)
{
    for (auto& v : voices)
    {
        if (! v.active)
            continue;

        for (int i = 0; i < n && v.active; ++i)
        {
            // Inviluppo: decadimento esponenziale, attacco breve, ultimo ms lineare a zero.
            double e = v.env;
            v.env *= v.envMul;
            if (v.pos < v.attack)
                e *= (v.pos + 0.5) / v.attack;
            const int rem = v.len - v.pos;
            if (rem <= v.fadeOut)
                e *= (rem - 0.5) / v.fadeOut;
            if (v.fading)
            {
                e *= 1.0 - (v.fadePos + 0.5) / v.fadeLen;
                if (++v.fadePos >= v.fadeLen)
                    v.active = false;
            }

            double x = 0.0;
            switch (v.type)
            {
                case click:
                    x = tickSvf (v, v.pos == 0 ? 1.0 : 0.0, false) * v.norm * e;
                    break;
                case ping:
                case sub:
                {
                    double f = v.f0 * std::exp2 (v.drop / 12.0 * v.dropEnv);
                    if (f > 0.45 * sr) f = 0.45 * sr;   // dalla 0.2: niente alias con la caduta
                    v.dropEnv *= v.dropMul;
                    x = std::sin (v.phase) * e;
                    v.phase += 2.0 * pi * f / sr;
                    if (v.phase > 2.0 * pi) v.phase -= 2.0 * pi;
                    break;
                }
                case rumore:
                {
                    v.noise = v.noise * 1664525u + 1013904223u;
                    const double w = (double) (v.noise >> 8) * (2.0 / 16777216.0) - 1.0;
                    x = tickSvf (v, w, true) * v.norm * e;
                    break;
                }
                case digitale:
                {
                    if (v.holdCount <= 0)
                    {
                        double sq = v.phase < 0.5 ? 1.0 : -1.0;
                        if (v.blWeight > 0.0)
                        {
                            double bl = 0.0;
                            for (int j = 0; j < v.blHarmonics; ++j)
                            {
                                const double k = 2.0 * j + 1.0;
                                bl += std::sin (2.0 * pi * k * v.phase) / k;
                            }
                            sq += v.blWeight * (bl * 4.0 / pi - sq);
                        }
                        v.held = std::round (sq * e / v.step) * v.step;  // anche l'inviluppo perde bit
                        v.holdCount = v.hold;
                    }
                    --v.holdCount;
                    x = v.held;
                    v.phase += v.f0 / sr;
                    if (v.phase >= 1.0) v.phase -= std::floor (v.phase);
                    break;
                }
                case raffica:
                {
                    double imp = 0.0;
                    v.phase += v.f0 / sr;
                    if (v.phase >= 1.0) { v.phase -= std::floor (v.phase); imp = 1.0; }
                    v.lp += v.lpA * (imp - v.lp);
                    x = v.lp * v.norm * e;
                    break;
                }
                default: break;
            }

            const double out = x * v.amp;
            left[i]  += (float) (out * v.gainL);
            right[i] += (float) (out * v.gainR);

            if (++v.pos >= v.len)
                v.active = false;
        }
    }
}

} // namespace impulsi
