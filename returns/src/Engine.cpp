#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ritorni
{

namespace
{
    constexpr double twoPi = 6.283185307179586;
    constexpr uint64_t seedValue = 0x9E3779B97F4A7C15ull;

    double clamp16 (double v) { return std::min (maxValue16, std::max (minValue16, v)); }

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
}

bool parsePattern (const std::string& text, Pattern& out)
{
    Pattern p;
    double sum = 0.0;
    bool full = false;
    std::string token;

    auto flush = [&]
    {
        if (token.empty() || full || p.size >= maxEchoes) { token.clear(); return; }

        std::string t;
        for (char c : token) t.push_back ((char) std::tolower ((unsigned char) c));

        bool triplet = false, reverse = false, rest = false;
        while (! t.empty() && (t.back() == 't' || t.back() == 'r' || t.back() == 's'))
        {
            bool& flag = t.back() == 't' ? triplet : (t.back() == 'r' ? reverse : rest);
            if (flag) { token.clear(); return; }
            flag = true;
            t.pop_back();
        }
        if (rest) reverse = false;  // una pausa non si rovescia

        double v = 0.0;
        if (parseNumber (t, v) && std::isfinite (v) && v > 0.0)
        {
            if (triplet) v *= 2.0 / 3.0;
            v = clamp16 (v);
            if (sum + v > maxSum16 + 1e-9)
                full = true;   // oltre quattro battute: il resto viene ignorato
            else
            {
                p.steps[(size_t) p.size].len16 = v;
                p.steps[(size_t) p.size].reverse = reverse;
                p.steps[(size_t) p.size].rest = rest;
                ++p.size;
                sum += v;
            }
        }
        token.clear();
    };

    for (char c : text)
    {
        if (std::isspace ((unsigned char) c) || c == ',' || c == ';' || c == '+')
            flush();
        else
            token.push_back (c);
    }
    flush();

    if (p.size == 0)
        return false;
    out = p;
    return true;
}

double patternSum16 (const Pattern& p)
{
    double s = 0.0;
    for (int i = 0; i < p.size; ++i) s += p.steps[(size_t) i].len16;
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

std::vector<TokenInfo> describePattern (const std::string& text)
{
    std::vector<TokenInfo> out;
    double sum = 0.0;
    int count = 0;
    bool full = false;
    std::string token;

    auto quoted = [] (const std::string& t) { return "'" + t + "'"; };
    auto fmt16 = [] (double v) { return formatSixteenths (v) + "/16"; };

    auto flush = [&]
    {
        if (token.empty()) return;
        std::string t;
        for (char c : token) t.push_back ((char) std::tolower ((unsigned char) c));
        TokenInfo info { token, false, {} };

        bool triplet = false, reverse = false, rest = false, repeated = false;
        char repeatedChar = 0;
        std::string s = t;
        while (! s.empty() && (s.back() == 't' || s.back() == 'r' || s.back() == 's'))
        {
            bool& flag = s.back() == 't' ? triplet : (s.back() == 'r' ? reverse : rest);
            if (flag) { repeated = true; repeatedChar = s.back(); break; }
            flag = true;
            s.pop_back();
        }
        double v = 0.0;
        if (repeated)
            info.what = quoted (token) + ": suffix " + std::string (1, repeatedChar) + " repeated";
        else if (s.empty())
            info.what = quoted (token) + ": number missing";
        else if (! parseNumber (s, v) || ! std::isfinite (v))
        {
            std::string why = quoted (token) + ": not a number";
            for (char c : s)
                if (std::isalpha ((unsigned char) c) || c == '~')
                {
                    why = c == '~' ? quoted (token) + ": ~ (glide) is not used in Returns"
                                   : quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, use t, r or s";
                    break;
                }
            info.what = why;
        }
        else if (v <= 0.0)
            info.what = quoted (token) + ": must be greater than zero";
        else
        {
            if (triplet) v *= 2.0 / 3.0;
            const double c = clamp16 (v);
            if (full || count >= maxEchoes)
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
                std::string what = rest ? "rest " + fmt16 (c) : "echo after " + fmt16 (c);
                if (reverse && ! rest) what += " reversed";
                if (reverse && rest)   what += " (r ignored)";
                if (c > v + 1e-12)     what += " (minimum)";
                if (c < v - 1e-12)     what += " (maximum)";
                info.what = what;
            }
        }
        out.push_back (info);
        token.clear();
    };

    for (char c : text)
    {
        if (std::isspace ((unsigned char) c) || c == ',' || c == ';' || c == '+')
            flush();
        else
            token.push_back (c);
    }
    flush();
    return out;
}

double echoCutoffHz (double darkness, int k)
{
    if (darkness <= 1e-6)
        return 0.0;
    return std::max (150.0, 16000.0 * std::pow (1.0 - 0.5 * std::min (1.0, darkness), (double) k));
}

int audibleRounds (double feedback)
{
    if (feedback <= 1e-6)
        return 1;
    if (feedback >= 0.9999)
        return 999;
    const double r = std::ceil (std::log (1e-3) / std::log (feedback));
    return (int) std::min (999.0, std::max (1.0, r));
}

// ------------------------------------------------------------------ Engine

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    channels = std::min (maxChannels, std::max (1, numChannels));

    const double maxQ = (maxSum16 + maxValue16) / 4.0 + 0.5;
    size = (int) std::ceil (sr * 60.0 / minBpmForBuffers * maxQ + sr * maxDriftMs / 1000.0) + 16;
    for (auto& b : w)
        b.assign ((size_t) size, 0.0f);

    reset();
}

void Engine::reset()
{
    for (auto& b : w)
        std::fill (b.begin(), b.end(), 0.0f);
    writePos = 0;
    for (auto& t : taps)
        for (double& s : t.lp) s = 0.0;
    for (double& s : fbLp) s = 0.0;
    clockValid = false;
    clockXfadeLeft = 0;
    spqXfadeLeft = 0;
    smoothInit = false;
    if (hasPending)
    {
        applyPattern (pending);
        hasPending = false;
    }
    swapGain = 1.0;
    swapState = 0;

    wasPlaying = false;
    running = true;
    pendingStart = false;
    originQ = 0.0;
    originByStart = false;
    inGate = 1.0;
    driftCur = driftOld = 0.0;
    driftXfadeLeft = 0;
    driftInit = false;
    rng = seedValue;
    for (double& v : noiseLp) v = 0.0;
    for (double& v : noiseEnv) v = 0.0;
    holeGain = 1.0;
    holeLeft = 0;
    holeTimerInit = false;
}

double Engine::nextRandom()
{
    // xorshift64*: deterministico, nessuna allocazione.
    rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
    return (double) ((rng * 2685821657736338717ull) >> 11) * (1.0 / 9007199254740992.0);
}

void Engine::applyPattern (const Pattern& p)
{
    double cum16 = 0.0;
    nTaps = 0;
    for (int i = 0; i < std::min (p.size, maxEchoes); ++i)
    {
        const auto& s = p.steps[(size_t) i];
        cum16 += s.len16;
        if (s.rest)
            continue;   // la pausa sposta il tempo ma non crea un'eco
        auto& t = taps[(size_t) nTaps++];
        t.delayQ  = cum16 / 4.0;
        t.chunkQ  = s.len16 / 4.0;
        t.reverse = s.reverse;
        for (double& v : t.lp) v = 0.0;
    }
    cycleQ = std::max (minValue16 / 4.0, cum16 / 4.0);
    patternSet = true;
}

void Engine::setPattern (const Pattern& p)
{
    if (! patternSet)
    {
        applyPattern (p);
        return;
    }
    pending = p;
    hasPending = true;
    if (swapState != 1)
        swapState = 1;
}

float Engine::readW (int ch, double delay) const
{
    delay = std::min ((double) size - 4.0, std::max (2.0, delay));
    double rp = (double) writePos - delay;
    if (rp < 0.0) rp += (double) size;
    const int i = (int) rp;
    const double f = rp - (double) i;
    const auto& b = w[(size_t) ch];
    auto at = [&] (int k) { k %= size; if (k < 0) k += size; return (double) b[(size_t) k]; };
    const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    // Interpolazione di Hermite a 4 punti: esatta sui campioni interi.
    const double c1 = 0.5 * (x1 - xm1);
    const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
    const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
    return (float) (((c3 * f + c2) * f + c1) * f + x0);
}

double Engine::reverseEnvelope (double phaseQ, double chunkQ, double fadeQ) const
{
    const double f = std::min (fadeQ, chunkQ / 4.0);
    if (f <= 0.0)
        return 1.0;
    double e = 1.0;
    if (phaseQ < f)          e = phaseQ / f;
    if (chunkQ - phaseQ < f) e = std::min (e, (chunkQ - phaseQ) / f);
    return std::max (0.0, e);
}

double Engine::readTap (const Tap& tap, int ch, double spq, double q, double fadeQ, double drift) const
{
    if (! tap.reverse)
        return readW (ch, tap.delayQ * spq + drift);
    // Pezzi lunghi chunkQ allineati alla griglia: nel pezzo [b, b+L) si legge al
    // contrario il tratto [b-S, b-S+L); il ritardo va da S-L a S+L.
    const double ph = q - std::floor (q / tap.chunkQ) * tap.chunkQ;
    const double e = reverseEnvelope (ph, tap.chunkQ, fadeQ);
    if (e <= 0.0)
        return 0.0;
    return e * readW (ch, (tap.delayQ - tap.chunkQ + 2.0 * ph) * spq + drift);
}

double Engine::readTapAll (const Tap& tap, int ch, double q, double fadeQ, bool clockX, double alpha,
                           bool spqX, double beta, bool driftX, double gamma) const
{
    auto one = [&] (double spq, double drift)
    {
        double v = readTap (tap, ch, spq, q, fadeQ, drift);
        if (tap.reverse && clockX)
            v = alpha * v + (1.0 - alpha) * readTap (tap, ch, spq, q + oldClockOffsetQ, fadeQ, drift);
        return v;
    };
    auto withDrift = [&] (double spq)
    {
        double v = one (spq, driftCur);
        if (driftX) v = gamma * v + (1.0 - gamma) * one (spq, driftOld);
        return v;
    };
    double v = withDrift (spqSmooth);
    if (spqX) v = beta * v + (1.0 - beta) * withDrift (spqOld);
    return v;
}



void Engine::process (float* const* io, int numChannels, int numSamples,
                      const Params& p, const Transport& t)
{
    numChannels = std::min (numChannels, channels);
    if (numSamples <= 0)
        return;

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double barQ = (t.barQ > 0.0 && std::isfinite (t.barQ)) ? std::max (0.25, t.barQ) : 4.0;
    const double spqTarget = sr * 60.0 / bpm;
    const double dq = 1.0 / spqTarget;
    const int fadeSamples = std::max (0, (int) std::lround (p.fadeMs * sr / 1000.0));
    const double fadeQ = fadeSamples / spqTarget;
    const double ratioTarget = 1.0 - std::min (1.0, std::max (0.0, p.decay));

    const bool transportStarted = t.playing && ! wasPlaying;
    wasPlaying = t.playing;
    if (transportStarted)
    {
        rng = seedValue;
        holeTimerInit = false;
    }

    if (smoothInit && std::abs (spqTarget - spqSmooth) > 0.01 * spqSmooth)
    {
        // Cambio di tempo brusco: invece di far scorrere i ritardi (che darebbe
        // una forte variazione di altezza) si passa ai nuovi con una dissolvenza.
        spqOld = spqSmooth;
        spqSmooth = spqTarget;
        spqXfadeLen = spqXfadeLeft = std::max (1, (int) (0.04 * sr));
    }

    if (! smoothInit)
    {
        spqSmooth = spqTarget;
        fbSmooth  = std::min (0.95, std::max (0.0, p.feedback));
        dryS      = p.dryGain;
        wetS      = p.wetGain;
        ratioS    = ratioTarget;
        inGate    = p.run ? 1.0 : 0.0;
        smoothInit = true;
    }

    const double aSpq = 1.0 - std::exp (-1.0 / (0.08 * sr));  // 80 ms
    const double aPar = 1.0 - std::exp (-1.0 / (0.02 * sr));  // 20 ms
    const double swapStep = 1.0 / std::max (1.0, 0.01 * sr);  // 10 ms
    const double gateStep = 1.0 / std::max (1.0, 0.005 * sr); // 5 ms

    // Orologio musicale.
    bool jumped = false;
    if (t.playing && t.hasPpq && std::isfinite (t.ppq))
    {
        if (! clockValid)
        {
            clockQ = t.ppq;
            clockValid = true;
        }
        else if (std::abs (clockQ - t.ppq) > std::max (1e-3, 2.0 * dq))
        {
            // Salto (loop, riposizionamento): le eco rovesciate passano dalla
            // vecchia fase alla nuova con una dissolvenza incrociata.
            oldClockOffsetQ = clockQ - t.ppq;
            clockXfadeLen = clockXfadeLeft = std::max (1, 2 * std::max (fadeSamples, (int) (0.002 * sr)));
            clockQ = t.ppq;
            jumped = true;
        }
        else
            clockQ = t.ppq;
    }
    else if (! clockValid)
    {
        clockQ = 0.0;
        clockValid = true;
    }

    // Avvio.
    auto quantized = [&] (double q)
    {
        const double g = p.startQuant == StartQuant::sixteenth ? 0.25
                       : p.startQuant == StartQuant::bar ? barQ : 0.0;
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
    originByStart = p.refStart;

    // Coefficienti dei filtri.
    double aTap[maxEchoes] = {};
    for (int k = 0; k < nTaps; ++k)
    {
        const double c = echoCutoffHz (p.darkness, k + 1);
        aTap[k] = c > 0.0 ? 1.0 - std::exp (-twoPi * std::min (c, 0.45 * sr) / sr) : -1.0;
    }
    const double cH = echoCutoffHz (p.darkness, std::max (1, nTaps));
    const double aH = cH > 0.0 ? 1.0 - std::exp (-twoPi * std::min (cH, 0.45 * sr) / sr) : -1.0;

    // Consumo.
    const double wear = std::min (1.0, std::max (0.0, p.wear));
    const double rnd  = std::min (1.0, std::max (0.0, p.randomness));
    const double noiseMix = p.wearNoise ? 0.25 * wear : 0.0;
    const double aNoise = 1.0 - std::exp (-twoPi * std::min (6000.0, 0.45 * sr) / sr);
    const bool holesOn = p.wearHoles && wear > 1e-6;
    const double holeInterval = sr * (2.0 - 1.85 * wear);     // da 2 s a 150 ms fra un buco e l'altro
    const double holeDur      = sr * (0.005 + 0.035 * wear);  // da 5 a 40 ms
    const double holeStep     = 1.0 / std::max (1.0, 0.002 * sr);  // bordi di 2 ms

    // Deriva: limite inferiore perche' nessuna eco legga il futuro.
    double minDelayQ = cycleQ;
    for (int k = 0; k < nTaps; ++k)
        minDelayQ = std::min (minDelayQ, taps[(size_t) k].reverse ? taps[(size_t) k].delayQ - taps[(size_t) k].chunkQ
                                                                   : taps[(size_t) k].delayQ);
    const double driftFloor = -std::max (0.0, minDelayQ * std::min (spqTarget, spqSmooth) - 4.0);
    const double rate = std::min (maxDriftRateMs, std::max (-maxDriftRateMs, p.driftMsPerBar));
    const int returnBars = std::max (0, p.driftReturnBars);

    double lastBarsPhase = -1.0;

    for (int n = 0; n < numSamples; ++n)
    {
        const double q = clockQ + n * dq;

        if (pendingStart && q + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            rng = seedValue;
            holeTimerInit = false;
            if (p.refStart)
                originQ = p.startQuant == StartQuant::none ? q : startAtQ;
        }
        const bool frozen = p.freeze && running;
        const double fbTarget = frozen ? 1.0 : std::min (0.95, std::max (0.0, p.feedback));
        const double gateTarget = (running && ! frozen) ? 1.0 : 0.0;

        spqSmooth += aSpq * (spqTarget - spqSmooth);
        fbSmooth  += aPar * (fbTarget - fbSmooth);
        if (std::abs (fbTarget - fbSmooth) < 1e-9) fbSmooth = fbTarget;
        dryS      += aPar * (p.dryGain - dryS);
        wetS      += aPar * (p.wetGain - wetS);
        ratioS    += aPar * (ratioTarget - ratioS);
        // Ingresso nella retroazione: rampa lineare di 5 ms (Avvio e congela).
        if (inGate < gateTarget) inGate = std::min (gateTarget, inGate + gateStep);
        else if (inGate > gateTarget) inGate = std::max (gateTarget, inGate - gateStep);

        if (swapState == 1)
        {
            swapGain -= swapStep;
            if (swapGain <= 0.0)
            {
                swapGain = 0.0;
                if (hasPending) { applyPattern (pending); hasPending = false; }
                for (double& v : fbLp) v = 0.0;
                swapState = 2;
            }
        }
        else if (swapState == 2)
        {
            swapGain += swapStep;
            if (swapGain >= 1.0) { swapGain = 1.0; swapState = hasPending ? 1 : 0; }
        }

        // Deriva: ms per battuta contate dall'origine (brano o accensione).
        const double qRel = p.refStart ? q - originQ : q;
        {
            double bars = std::max (0.0, qRel) / barQ;
            if (returnBars > 0) bars -= returnBars * std::floor (bars / returnBars);
            lastBarsPhase = bars;
            double ds = std::min (maxDriftMs, std::max (-maxDriftMs, rate * bars)) * sr / 1000.0;
            ds = std::max (driftFloor, ds);
            if (! driftInit) { driftCur = ds; driftInit = true; }
            else if (std::abs (ds - driftCur) > 0.5)
            {
                // Ritorno, salto o cambio di quantita': passaggio con dissolvenza incrociata.
                driftOld = driftXfadeLeft > 0 ? driftOld : driftCur;
                driftCur = ds;
                driftXfadeLen = driftXfadeLeft = std::max (1, (int) (0.05 * sr));
            }
            else
                driftCur = ds;
        }

        float x[maxChannels] = {};
        for (int ch = 0; ch < numChannels; ++ch)
            x[ch] = io[ch][n];

        const bool spqX = spqXfadeLeft > 0;
        const double beta = spqX ? 1.0 - (double) spqXfadeLeft / (double) spqXfadeLen : 1.0;
        const bool driftX = driftXfadeLeft > 0;
        const double gamma = driftX ? 1.0 - (double) driftXfadeLeft / (double) driftXfadeLen : 1.0;

        // Buchi (comuni ai canali).
        double holeTarget = 1.0;
        if (holesOn)
        {
            if (! holeTimerInit)
            {
                holeCountdown = (int64_t) holeInterval;
                holeLeft = 0;
                holeTimerInit = true;
            }
            if (holeLeft > 0) { --holeLeft; holeTarget = 0.0; }
            else if (--holeCountdown <= 0)
            {
                const double u1 = rnd > 0.0 ? nextRandom() : 0.5;
                const double u2 = rnd > 0.0 ? nextRandom() : 0.5;
                holeLeft = std::max<int64_t> (1, (int64_t) (holeDur * (1.0 + rnd * (u1 - 0.5))));
                holeCountdown = std::max<int64_t> (holeLeft + 1, (int64_t) (holeInterval * (1.0 + rnd * 1.8 * (u2 - 0.5))));
                holeTarget = 0.0;
            }
        }
        if (holeGain < holeTarget) holeGain = std::min (holeTarget, holeGain + holeStep);
        else if (holeGain > holeTarget) holeGain = std::max (holeTarget, holeGain - holeStep);

        // Rumore di nastro: un solo valore per campione, uguale nei canali.
        const double white = noiseMix > 0.0 ? 2.0 * nextRandom() - 1.0 : 0.0;

        // Retroazione: W = x + fb * consumo[H[W](t - ciclo)].
        for (int ch = 0; ch < numChannels; ++ch)
        {
            double v = 0.0;
            if (patternSet)
            {
                auto fbRead = [&] (double spq, double drift) { return (double) readW (ch, std::max (4.0, cycleQ * spq + drift)); };
                auto fbDrift = [&] (double spq)
                {
                    double r = fbRead (spq, driftCur);
                    if (driftX) r = gamma * r + (1.0 - gamma) * fbRead (spq, driftOld);
                    return r;
                };
                v = fbDrift (spqSmooth);
                if (spqX) v = beta * v + (1.0 - beta) * fbDrift (spqOld);
                if (aH > 0.0) { fbLp[ch] += aH * (v - fbLp[ch]); v = fbLp[ch]; }

                if (noiseMix > 0.0)
                {
                    const double env = std::abs (v);
                    noiseEnv[ch] += (env > noiseEnv[ch] ? 0.02 : 0.0005) * (env - noiseEnv[ch]);
                    noiseLp[ch] += aNoise * (white - noiseLp[ch]);
                    v = v * (1.0 - noiseMix) + noiseMix * noiseEnv[ch] * 2.5 * noiseLp[ch];
                }
                if (holesOn || holeGain < 1.0) v *= holeGain;

                if (fbSmooth > 0.95)
                {
                    // Tenuta al 100%: limitatore morbido che agisce solo sopra -1 dBFS.
                    const double a = std::abs (v), k = 0.891;
                    if (a > k) v = (v < 0 ? -1.0 : 1.0) * (k + (1.0 - k) * std::tanh ((a - k) / (1.0 - k)));
                }
            }
            w[(size_t) ch][(size_t) writePos] = (float) (inGate * x[ch] + fbSmooth * swapGain * v);
        }

        const bool clockX = clockXfadeLeft > 0;
        const double alpha = clockX ? 1.0 - (double) clockXfadeLeft / (double) clockXfadeLen : 1.0;

        double wet[maxChannels] = {};
        double g = 1.0;
        for (int k = 0; k < nTaps; ++k)
        {
            auto& tap = taps[(size_t) k];
            for (int ch = 0; ch < numChannels; ++ch)
            {
                double v = readTapAll (tap, ch, qRel, fadeQ, clockX, alpha, spqX, beta, driftX, gamma);
                if (aTap[k] > 0.0) { tap.lp[ch] += aTap[k] * (v - tap.lp[ch]); v = tap.lp[ch]; }
                wet[ch] += g * v;
            }
            g *= ratioS;
        }

        for (int ch = 0; ch < numChannels; ++ch)
            io[ch][n] = (float) (dryS * x[ch] + wetS * swapGain * wet[ch]);

        writePos = (writePos + 1 == size) ? 0 : writePos + 1;
        if (clockXfadeLeft > 0) --clockXfadeLeft;
        if (spqXfadeLeft > 0) --spqXfadeLeft;
        if (driftXfadeLeft > 0) --driftXfadeLeft;
    }

    clockQ += numSamples * dq;

    viewDrift.store (driftCur * 1000.0 / sr, std::memory_order_relaxed);
    viewDrift16v.store (spqSmooth > 0.0 ? driftCur / spqSmooth * 4.0 : 0.0, std::memory_order_relaxed);
    viewReturn.store (returnBars > 0 && std::abs (rate) > 1e-9 && lastBarsPhase >= 0.0 ? returnBars - lastBarsPhase : -1.0,
                      std::memory_order_relaxed);
    viewFreeze.store (p.freeze && running, std::memory_order_relaxed);
    viewRun.store (running, std::memory_order_relaxed);
}

} // namespace ritorni
