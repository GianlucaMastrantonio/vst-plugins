#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace errori
{

namespace
{
    constexpr uint64_t seedValue = 0x2545F4914F6CDD1Dull;

    double clampD (double v, double lo, double hi) { return std::min (hi, std::max (lo, v)); }

    int64_t posMod (int64_t a, int64_t b)
    {
        const int64_t m = a % b;
        return m < 0 ? m + b : m;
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
                token.push_back ((char) std::tolower ((unsigned char) c));
        }
        if (! token.empty()) f (token);
    }

    struct Name { const char* word; Kind kind; };
    // English words since 0.5; the Italian ones still work in projects saved before.
    const Name names[] = {
        { "skip", Kind::skip }, { "salto", Kind::skip },
        { "loop", Kind::loop },
        { "hole", Kind::hole }, { "buco", Kind::hole },
        { "bit", Kind::bits }, { "bits", Kind::bits },
    };

    // Riconosce una parola: nome intero o abbreviazione di almeno due lettere che
    // corrisponde a un solo tipo. 0 = valida, 1 = sconosciuta, 2 = ambigua.
    int lookup (const std::string& token, Kind& kind)
    {
        if (token == "-") { kind = Kind::none; return 0; }
        if (token.size() < 2) return 1;
        bool found = false;
        Kind k = Kind::none;
        for (const auto& n : names)
        {
            const std::string w = n.word;
            if (w.compare (0, token.size(), token) == 0 && token.size() <= w.size())
            {
                if (found && k != n.kind) return 2;
                found = true;
                k = n.kind;
            }
        }
        if (! found) return 1;
        kind = k;
        return 0;
    }

    std::string quoted (const std::string& t) { return "'" + t + "'"; }
}

const char* kindName (Kind k)
{
    switch (k)
    {
        case Kind::skip: return "skip";
        case Kind::loop: return "loop";
        case Kind::hole: return "hole";
        case Kind::bits: return "bit";
        case Kind::none: break;
    }
    return "no glitch";
}

bool parseSequence (const std::string& text, Sequence& out)
{
    Sequence s;
    forEachToken (text, [&] (const std::string& token)
    {
        if (s.size >= maxSteps) return;
        Kind k;
        if (lookup (token, k) == 0)
            s.steps[(size_t) s.size++] = k;
    });
    if (s.size == 0) return false;
    out = s;
    return true;
}

std::vector<TokenInfo> describeSequence (const std::string& text)
{
    std::vector<TokenInfo> out;
    int count = 0;
    forEachToken (text, [&] (const std::string& token)
    {
        TokenInfo info { token, false, {} };
        Kind k;
        const int r = lookup (token, k);
        if (r == 0)
        {
            if (count >= maxSteps)
                info.what = quoted (token) + ": beyond 64 steps, ignored";
            else
            {
                ++count;
                info.ok = true;
                info.what = k == Kind::none ? "none" : kindName (k);
            }
        }
        else if (r == 2)
            info.what = quoted (token) + ": ambiguous abbreviation, add a letter";
        else if (token.size() == 1 && (token[0] == 't' || token[0] == 'r' || token[0] == 's' || token[0] == '~'))
            info.what = quoted (token) + ": t, r, s and ~ are not used in Glitches, write skip, loop, hole, bit or -";
        else if (token.size() == 1 && std::isalpha ((unsigned char) token[0]))
            info.what = quoted (token) + ": at least two letters are needed (sk, lo, ho, bi)";
        else if (std::isdigit ((unsigned char) token[0]))
            info.what = quoted (token) + ": there are no numbers in Glitches, each word is one step";
        else
            info.what = quoted (token) + ": glitch not recognised, use skip, loop, hole, bit or -";
        out.push_back (info);
    });
    return out;
}

// ------------------------------------------------------------------ Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    channels = std::min (maxChannels, std::max (1, numChannels));
    size = (int) std::ceil (sr * bufferSeconds) + 16;
    for (auto& b : buf)
        b.assign ((size_t) size, 0.0f);
    events.reserve (64);
    reset();
}

void Engine::reset()
{
    for (auto& b : buf)
        std::fill (b.begin(), b.end(), 0.0f);
    writeCount = 0;
    for (auto& v : voices) v.active = false;
    clockQ = 0.0;
    clockValid = false;
    wasPlaying = false;
    stepsValid = false;
    running = true;
    pendingStart = false;
    originQ = 0.0;
    originByStart = false;
    rng = seedValue;
    events.clear();
    currentSeqStep.store (-1, std::memory_order_relaxed);
    currentKind.store (-1, std::memory_order_relaxed);
}

double Engine::nextRandom()
{
    rng += 0x9E3779B97F4A7C15ull;
    uint64_t z = rng;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z ^= z >> 31;
    return (double) (z >> 11) * (1.0 / 9007199254740992.0);
}

float Engine::pastSample (int ch, int64_t absPos) const
{
    if (absPos < 0 || absPos <= writeCount - size) return 0.0f;
    return buf[(size_t) ch][(size_t) posMod (absPos, size)];
}

void Engine::startEvent (const Params& p, int n, int64_t step, double spq)
{
    if (seq.size <= 0) return;
    const int idx = (int) posMod (step, seq.size);
    currentSeqStep.store (idx, std::memory_order_relaxed);
    Kind kind = seq.steps[(size_t) idx];

    double vary = 1.0, varyRepeats = 0.0;
    if (p.randomness > 0.0)
    {
        // Sempre quattro numeri per passo: la sequenza dei numeri casuali dipende solo
        // dal numero di passi, non da cosa viene scelto.
        const double u1 = nextRandom(), u2 = nextRandom(), u3 = nextRandom(), u4 = nextRandom();
        if (u1 < p.randomness)
        {
            double total = 0.0;
            for (double w : p.weights) total += std::max (0.0, w);
            if (total > 0.0)
            {
                double x = u2 * total;
                int pick = numKinds;   // nessun errore
                for (int i = 0; i <= numKinds; ++i)
                {
                    const double w = std::max (0.0, p.weights[(size_t) i]);
                    if (x < w) { pick = i; break; }
                    x -= w;
                }
                kind = pick == numKinds ? Kind::none : (Kind) pick;
            }
        }
        vary = 1.0 + 0.5 * p.randomness * (2.0 * u3 - 1.0);
        varyRepeats = p.randomness * (2.0 * u4 - 1.0);
    }

    if (kind == Kind::none) return;

    const auto& kp = p.kinds[(size_t) (int) kind];
    const double stepSamples = p.stepQ * spq;
    const int maxFragment = size / 4;
    int fragment = std::max (16, std::min (maxFragment, (int) std::lround (kp.fragmentMs * vary * sr / 1000.0)));
    int length;
    if (kind == Kind::skip)
    {
        const int reps = std::max (1, std::min (16, (int) std::lround (kp.repeats + 2.0 * varyRepeats)));
        length = reps * fragment;
    }
    else
        length = std::max (1, (int) std::lround (kp.steps * vary * stepSamples));

    // La raffica in corso si spegne con una dissolvenza, la nuova parte.
    for (auto& v : voices)
        if (v.active && ! v.releasing)
        {
            v.releasing = true;
            v.relPos = 0;
            v.relLen = std::max (1, fadeSamples);
        }

    Voice* target = nullptr;
    for (auto& v : voices) if (! v.active) { target = &v; break; }
    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices) if (v.relPos > target->relPos) target = &v;
    }

    Voice& v = *target;
    v.active = true;
    v.kind = kind;
    v.start = writeCount - 1;         // il campione corrente e' gia' stato scritto
    v.length = length;
    v.fragment = fragment;
    v.age = 0;
    v.releasing = false;
    v.relPos = 0;
    v.fadeIn = true;
    v.holdLen = 1 + (int) std::lround (clampD (kp.amount, 0.0, 1.0) * 31.0);
    v.holdPos = 0;
    v.bits = std::max (2, std::min (16, (int) std::lround (16.0 - 14.0 * clampD (kp.amount, 0.0, 1.0))));
    v.flipProb = 0.02 * clampD (kp.amount, 0.0, 1.0);
    v.flipRng = 0x853C49E6748FEA9Bull ^ (uint64_t) step;

    if (events.size() < events.capacity())
        events.push_back ({ n, step, kind, length, kind == Kind::skip || kind == Kind::loop ? fragment : 0 });
}

void Engine::process (float* const* io, int numChannels, int numSamples,
                      const Params& p, const Transport& t)
{
    events.clear();
    numChannels = std::min (numChannels, channels);
    fadeSamples = std::max (0, (int) std::lround (p.fadeMs * sr / 1000.0));

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double spq = sr * 60.0 / bpm;
    const double dq = 1.0 / spq;
    const double stepQ = clampD (p.stepQ, 1.0 / 64.0, 4.0);

    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25
                       : p.startQuant == StartQuant::bar ? std::max (0.25, t.barQ) : 0.0;
        return g > 0.0 ? std::ceil (q / g - 1e-9) * g : q;
    };
    auto releaseAll = [&]
    {
        for (auto& v : voices)
            if (v.active && ! v.releasing)
            {
                v.releasing = true;
                v.relPos = 0;
                v.relLen = std::max (1, fadeSamples);
            }
    };
    auto restart = [&] (double fromQ)
    {
        running = false;
        pendingStart = true;
        startAtQ = quantized (fromQ);
    };

    const bool transportStarted = t.playing && ! wasPlaying;
    if (transportStarted)
    {
        rng = seedValue;
        stepsValid = false;
    }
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

    if (std::abs (stepQ - lastStepQ) > 1e-12)
    {
        lastStepQ = stepQ;
        stepsValid = false;
    }

    if (! p.run)
    {
        if (running || pendingStart) releaseAll();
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
    if (p.refStart != originByStart)
        stepsValid = false;
    originByStart = p.refStart;

    auto stepCount = [&] (double q) -> int64_t
    {
        const double rel = p.refStart ? q - originQ : q;
        return (int64_t) std::floor (rel / stepQ + 1e-9);
    };

    if (! stepsValid)
    {
        prevStep = stepCount (clockQ - dq);
        stepsValid = true;
    }

    for (int n = 0; n < numSamples; ++n)
    {
        float x[maxChannels] = {};
        for (int ch = 0; ch < numChannels; ++ch)
            x[ch] = io[ch][n];

        // 1. scrittura (sempre: salto e loop leggono il passato)
        {
            const size_t w = (size_t) posMod (writeCount, size);
            for (int ch = 0; ch < channels; ++ch)
                buf[(size_t) ch][w] = x[std::min (ch, numChannels - 1)];
            ++writeCount;
        }

        // 2. avvio e nuovi errori sulla griglia
        const double q = clockQ + n * dq;
        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            rng = seedValue;
            if (p.refStart)
                originQ = p.startQuant == StartQuant::none ? q : startAtQ;
            prevStep = stepCount (q - dq);   // un bordo proprio qui fa partire l'errore
        }

        const int64_t s = stepCount (q);
        if (running)
            for (int64_t k = prevStep + 1, fired = 0; k <= s && fired < 4; ++k, ++fired)
                startEvent (p, n, k, spq);
        prevStep = s;

        // 3. errori
        double err[maxChannels] = {};
        double duck = 0.0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            const int a = v.age;
            const int fe = std::min (fadeSamples, v.length / 4);
            double env = 1.0;
            if (fe > 0)
            {
                if (v.fadeIn && a < fe) env *= (a + 0.5) / fe;
                const int rem = v.length - a;
                if (rem <= fe) env *= (rem - 0.5) / fe;
            }
            if (v.releasing)
                env *= 1.0 - (v.relPos + 0.5) / v.relLen;

            double sig[maxChannels] = {};
            switch (v.kind)
            {
                case Kind::skip:
                case Kind::loop:
                {
                    const int F = v.fragment;
                    const int pos = a % F;
                    double w = 1.0;
                    const int fw = std::min (fadeSamples, F / 4);
                    if (fw > 0 && a >= F)   // il primo inizio e' coperto dall'inviluppo
                        w *= std::min (1.0, (pos + 0.5) / fw);
                    if (fw > 0 && a + (F - pos) < v.length)   // l'ultima fine pure
                        w *= std::min (1.0, (F - pos - 0.5) / fw);
                    const int64_t at = v.start - F + pos;
                    for (int ch = 0; ch < numChannels; ++ch)
                        sig[ch] = w * pastSample (ch, at);
                    break;
                }
                case Kind::hole:
                    break;
                case Kind::bits:
                {
                    if (v.holdPos == 0)
                        for (int ch = 0; ch < numChannels; ++ch) v.held[ch] = x[ch];
                    v.holdPos = (v.holdPos + 1) % v.holdLen;
                    const double scale = std::ldexp (1.0, v.bits - 1);
                    for (int ch = 0; ch < numChannels; ++ch)
                    {
                        long long qv = std::llround (clampD (v.held[ch], -1.0, 1.0) * scale);
                        qv = std::max (-(long long) scale, std::min ((long long) scale - 1, qv));
                        // bit invertiti: deterministici, dal numero del passo
                        v.flipRng = v.flipRng * 6364136223846793005ull + 1442695040888963407ull;
                        const double u = (double) (v.flipRng >> 11) * (1.0 / 9007199254740992.0);
                        if (u < v.flipProb && v.bits > 2)
                        {
                            const int bit = (int) ((v.flipRng >> 3) % (uint64_t) (v.bits - 1));
                            qv ^= (1ll << bit);
                        }
                        sig[ch] = (double) qv / scale;
                    }
                    break;
                }
                case Kind::none: break;
            }

            for (int ch = 0; ch < numChannels; ++ch)
                err[ch] += env * sig[ch];
            duck += env;

            ++v.age;
            if (v.releasing && ++v.relPos >= v.relLen) v.active = false;
            if (v.age >= v.length) v.active = false;
        }

        duck = std::min (1.0, duck);
        for (int ch = 0; ch < numChannels; ++ch)
            io[ch][n] = (float) (p.dryGain * x[ch] * (1.0 - duck) + p.wetGain * err[ch]);
    }

    clockQ += numSamples * dq;

    int kindNow = -1;
    for (const auto& v : voices)
        if (v.active && ! v.releasing) kindNow = (int) v.kind;
    currentKind.store (kindNow, std::memory_order_relaxed);
    if (! running) currentSeqStep.store (-1, std::memory_order_relaxed);
}

} // namespace errori
