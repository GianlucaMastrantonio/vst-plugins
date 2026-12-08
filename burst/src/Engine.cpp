#include "Engine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numeric>

namespace raffica
{

namespace
{
    double clamp16 (double v) { return std::min (maxSlice16, std::max (minSlice16, v)); }

    int64_t floorDiv (int64_t a, int64_t b)
    {
        int64_t q = a / b;
        if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
        return q;
    }

    // Legge "3", "1.5" o "1/2". Restituisce 0 se il testo non e' un numero valido.
    double parseNumber (const std::string& token)
    {
        if (token.empty())
            return 0.0;

        const auto slash = token.find ('/');
        if (slash == std::string::npos)
        {
            char* end = nullptr;
            const double v = std::strtod (token.c_str(), &end);
            return (end != token.c_str() && *end == '\0') ? v : 0.0;
        }

        const auto a = token.substr (0, slash), b = token.substr (slash + 1);
        char* ea = nullptr; char* eb = nullptr;
        const double num = std::strtod (a.c_str(), &ea);
        const double den = std::strtod (b.c_str(), &eb);
        if (ea != a.c_str() && *ea == '\0' && eb != b.c_str() && *eb == '\0' && den > 0.0)
            return num / den;
        return 0.0;
    }
}

// ---------------------------------------------------------------- pattern

bool parsePattern (const std::string& text, Pattern& out)
{
    Pattern p;
    std::string token;

    auto flush = [&]
    {
        if (token.empty() || p.size >= maxPatternLen) { token.clear(); return; }

        // Suffissi in fondo al numero, in qualunque ordine: t terzina, r al contrario.
        bool triplet = false, rev = false, sil = false;
        while (! token.empty())
        {
            const char c = token.back();
            if (c == 't' || c == 'T')      triplet = true;
            else if (c == 'r' || c == 'R') rev = true;
            else if (c == 's' || c == 'S') sil = true;
            else break;
            token.pop_back();
        }
        if (sil)
            rev = false;  // il silenzio non si rovescia

        double value = parseNumber (token);
        if (triplet)
            value *= 2.0 / 3.0;

        if (std::isfinite (value) && value > 0.0)
        {
            p.reverse[(size_t) p.size] = rev;
            p.silent[(size_t) p.size] = sil;
            p.values16[(size_t) p.size++] = clamp16 (value);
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

double patternSum16 (const Pattern& pat)
{
    double s = 0.0;
    for (int i = 0; i < pat.size; ++i)
        s += pat.values16[(size_t) i];
    return s;
}

std::string formatSixteenths (double v)
{
    // Numero intero o misto, con le frazioni scritte come simboli: 8, 6½, 5⅓, ⅔.
    // Solo se non c'e' un simbolo: "6 1/12".
    struct Glyph { long long n, d; const char* s; };
    static const Glyph glyphs[] = {
        { 1, 2, "½" }, { 1, 3, "⅓" }, { 2, 3, "⅔" }, { 1, 4, "¼" }, { 3, 4, "¾" },
        { 1, 5, "⅕" }, { 2, 5, "⅖" }, { 3, 5, "⅗" }, { 4, 5, "⅘" }, { 1, 6, "⅙" }, { 5, 6, "⅚" },
        { 1, 8, "⅛" }, { 3, 8, "⅜" }, { 5, 8, "⅝" }, { 7, 8, "⅞" } };
    if (! std::isfinite (v) || v < 0.0)
        v = 0.0;

    for (long long d = 1; d <= 96; ++d)
    {
        const double x = v * (double) d;
        const long long n = std::llround (x);
        if (std::abs (x - (double) n) < 1e-6)
        {
            const long long whole = n / d, rest = n % d;
            if (rest == 0)
                return std::to_string (whole);
            const long long g = std::gcd (rest, d);
            const long long rn = rest / g, rd = d / g;
            const std::string w = whole > 0 ? std::to_string (whole) : std::string();
            for (const auto& gl : glyphs)
                if (gl.n == rn && gl.d == rd)
                    return w + gl.s;
            const std::string f = std::to_string (rn) + "/" + std::to_string (rd);
            return w.empty() ? f : w + " " + f;
        }
    }

    char buf[32];
    std::snprintf (buf, sizeof (buf), "%.2f", v);
    for (char* c = buf; *c != '\0'; ++c)
        if (*c == ',') *c = '.';
    return buf;
}

std::vector<TokenInfo> describePattern (const std::string& text)
{
    // Stesse regole di parsePattern, parola per parola, con il motivo degli scarti.
    std::vector<TokenInfo> out;
    int count = 0;
    std::string token;
    const auto quoted = [] (const std::string& t) { return "'" + t + "'"; };

    auto flush = [&]
    {
        if (token.empty())
            return;

        TokenInfo info { token, false, {} };
        std::string s = token;
        bool triplet = false, rev = false, sil = false;
        while (! s.empty())
        {
            const char c = (char) std::tolower ((unsigned char) s.back());
            if (c == 't')      triplet = true;
            else if (c == 'r') rev = true;
            else if (c == 's') sil = true;
            else break;
            s.pop_back();
        }

        // Numero: "3", "1.5" o "1/2" (come parseNumber, ma distinguendo i casi).
        bool isNumber = false;
        double value = 0.0;
        if (! s.empty())
        {
            const auto slash = s.find ('/');
            if (slash == std::string::npos)
            {
                char* end = nullptr;
                value = std::strtod (s.c_str(), &end);
                isNumber = end != s.c_str() && *end == '\0';
            }
            else
            {
                const auto a = s.substr (0, slash), b = s.substr (slash + 1);
                char* ea = nullptr; char* eb = nullptr;
                const double num = std::strtod (a.c_str(), &ea);
                const double den = std::strtod (b.c_str(), &eb);
                isNumber = ea != a.c_str() && *ea == '\0' && eb != b.c_str() && *eb == '\0';
                if (isNumber && den <= 0.0)
                {
                    info.what = quoted (token) + ": the denominator must be greater than zero";
                    out.push_back (info);
                    token.clear();
                    return;
                }
                value = isNumber ? num / den : 0.0;
            }
        }

        if (s.empty())
            info.what = quoted (token) + ": number missing, for example 2" + std::string (sil ? "s" : rev ? "r" : "t");
        else if (! isNumber || ! std::isfinite (value))
        {
            info.what = quoted (token) + ": not a number";
            for (char c : s)
                if (std::isalpha ((unsigned char) c))
                {
                    info.what = quoted (token) + ": letter '" + std::string (1, c) + "' not recognised, use t, r or s at the end of the number";
                    break;
                }
        }
        else if (value <= 0.0)
            info.what = quoted (token) + ": must be greater than zero";
        else if (count >= maxPatternLen)
            info.what = quoted (token) + ": beyond 64 slices, ignored";
        else
        {
            const bool first = count == 0;
            ++count;
            info.ok = true;
            double v = triplet ? value * 2.0 / 3.0 : value;
            const bool clipped = v < minSlice16 || v > maxSlice16;
            v = clamp16 (v);
            info.what = std::string (sil ? "silence " : "slice ") + formatSixteenths (v) + "/16";
            if (triplet)
                info.what += " as triplet";
            if (rev && sil)
                info.what += " (with s the r does not apply)";
            else if (rev && first)
                info.what += ", reversed only when the pattern starts again (the first slice is the original)";
            else if (rev)
                info.what += " reversed";
            if (clipped)
                info.what += v >= maxSlice16 ? " (limited to 16/16)" : " (limited to ⅛/16)";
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

// ---------------------------------------------------------------- schedule

int buildSchedule (const Params& p, const Pattern& pat, double maxSliceQ,
                   double* startsQ, int maxStarts, bool* reversed, bool* silent)
{
    const double total = std::max (minSlice16 / 4.0, p.totalQ);
    maxSliceQ = std::max (minSlice16 / 4.0, maxSliceQ);

    const double s = clamp16 (p.curveStart16);
    const double e = clamp16 (p.curveEnd16);
    const bool isPattern = p.mode == BurstMode::pattern;
    const bool once = isPattern && p.patternEnd == PatternEnd::normal;
    const int patternSize = pat.size > 0 ? pat.size : 1;

    startsQ[0] = 0.0;
    int n = 0;
    int idx = 0;
    double boundaryQ = 0.0;

    while (n < maxStarts - 1)
    {
        if (once && idx >= patternSize)
            break;  // pattern finito: il resto della raffica e' segnale normale

        double len16;
        bool rev = false, sil = false;
        if (isPattern)
        {
            len16 = pat.size > 0 ? pat.values16[(size_t) (idx % pat.size)] : 4.0;
            rev = pat.size > 0 && n > 0 && pat.reverse[(size_t) (idx % pat.size)];
            sil = pat.size > 0 && pat.silent[(size_t) (idx % pat.size)];
        }
        else
        {
            const double u = std::min (1.0, boundaryQ / total);
            len16 = p.shape == Shape::linear ? s + (e - s) * u
                                             : s * std::pow (e / s, u);
        }
        ++idx;

        if (reversed != nullptr)
            reversed[n] = rev;
        if (silent != nullptr)
            silent[n] = sil;

        boundaryQ += std::min (clamp16 (len16) / 4.0, maxSliceQ);

        if (boundaryQ >= total - 1e-9)
        {
            startsQ[++n] = total;  // l'ultima fetta viene troncata alla fine della raffica
            break;
        }

        startsQ[++n] = boundaryQ;
    }

    return n;
}

// ---------------------------------------------------------------- griglia delle catture

int64_t Engine::Grid::index (double ppq) const
{
    if (! bars)
        return (int64_t) std::floor ((ppq - originQ - offsetQ) / intervalQ + 1e-9);

    const double relQ = ppq - barStartPpq;
    const int64_t elapsed = (int64_t) std::floor (relQ / barQ + 1e-9);
    const int64_t barNum = barCount + elapsed;
    const double posInBar = std::max (0.0, relQ - (double) elapsed * barQ);
    const int64_t group = floorDiv (barNum, m);
    const double groupLen = m * barQ;
    const double posInGroup = (double) (barNum - group * m) * barQ + posInBar;
    const double off = std::fmod (offsetQ, groupLen);
    return posInGroup + 1e-9 >= off ? group : group - 1;
}

double Engine::Grid::next (double ppq) const
{
    if (! bars)
    {
        const double idx = std::floor ((ppq - originQ - offsetQ) / intervalQ + 1e-9);
        return originQ + offsetQ + (idx + 1.0) * intervalQ - ppq;
    }

    const double relQ = ppq - barStartPpq;
    const int64_t elapsed = (int64_t) std::floor (relQ / barQ + 1e-9);
    const int64_t barNum = barCount + elapsed;
    const double posInBar = std::max (0.0, relQ - (double) elapsed * barQ);
    const int64_t group = floorDiv (barNum, m);
    const double groupLen = m * barQ;
    const double posInGroup = (double) (barNum - group * m) * barQ + posInBar;
    const double off = std::fmod (offsetQ, groupLen);
    return posInGroup + 1e-9 < off ? off - posInGroup : groupLen - posInGroup + off;
}

// ---------------------------------------------------------------- motore

void Engine::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    channels = std::min (maxChannels, std::max (1, numChannels));

    const double maxSliceSeconds = 60.0 / minBpmForBuffers * maxSlice16 / 4.0;
    capacity = (int) std::ceil (sr * maxSliceSeconds) + 8;

    for (auto& v : voices)
    {
        for (auto& c : v.capture)
            c.assign ((size_t) capacity, 0.0f);
        v.startsQ.assign ((size_t) maxSlices + 1, 0.0);
        v.reversed.assign ((size_t) maxSlices + 1, 0);
        v.silent.assign ((size_t) maxSlices + 1, 0);
    }

    triggers.reserve (256);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices)
        v.active = v.releasing = false;

    synced = false;
    triggers.clear();
    ui.active = false;

    running = true;
    pendingStart = false;
    originByStart = false;
    wasPlaying = false;
    gainInit = false;
    originQ = 0.0;
    runGain = 1.0;
    ui.running = true;
    ui.pending = false;
}

void Engine::releaseAll (int length)
{
    const int len = std::max (1, length >= 0 ? length : fadeSamples);
    for (auto& v : voices)
    {
        if (v.active && ! v.releasing)
        {
            v.releasing = true;
            v.relPos = 0;
            v.relLen = len;
        }
        else if (length >= 0 && v.active && v.releasing && len > v.relLen - v.relPos)
        {
            // Gia' in dissolvenza: si allunga, dal livello attuale, fino a len.
            const double level = 1.0 - (double) v.relPos / v.relLen;
            v.relLen = std::max (1, (int) std::lround (len / std::max (1e-9, level)));
            v.relPos = std::min (v.relLen - 1, (int) std::lround (v.relLen * (1.0 - level)));
        }
    }
}

void Engine::trigger (const Params& p, double ppq, double bpm)
{
    // La raffica in corso si spegne con una dissolvenza; la nuova parte subito,
    // con una dissolvenza in entrata sulla prima fetta per non sommarsi all'altra.
    bool othersActive = false;
    for (auto& v : voices)
        othersActive = othersActive || v.active;
    releaseAll();

    Voice* target = nullptr;
    for (auto& v : voices)
        if (! v.active) { target = &v; break; }

    if (target == nullptr)  // tutte e due in dissolvenza: si ruba la piu' avanti
    {
        target = &voices[0];
        for (auto& v : voices)
            if (v.relPos > target->relPos) target = &v;
    }

    // Le fette non possono superare il buffer di cattura (al tempo corrente).
    const double samplesPerQ = sr * 60.0 / bpm;
    const double maxSliceQ = (capacity - 2) / samplesPerQ;

    bool rev[maxSlices + 1] = {};
    bool sil[maxSlices + 1] = {};
    target->nSlices     = buildSchedule (p, pattern, maxSliceQ, target->startsQ.data(), maxSlices + 1, rev, sil);
    for (int k = 0; k < target->nSlices; ++k)
    {
        target->reversed[(size_t) k] = rev[k] ? 1 : 0;
        target->silent[(size_t) k]   = sil[k] ? 1 : 0;
    }
    target->startPpq    = ppq;
    target->posQ        = 0.0;
    target->pos         = 0;
    target->k           = 0;
    target->sliceStart  = 0;
    target->active      = true;
    target->releasing   = false;
    target->fadeInFirst = othersActive;
    target->relPos      = 0;
}

void Engine::process (float* const* io, int numChannels, int numSamples,
                      const Params& p, const Transport& t)
{
    triggers.clear();
    numChannels = std::min (numChannels, channels);
    fadeSamples = std::max (0, (int) std::lround (p.fadeMs * sr / 1000.0));

    const double bpm = (t.bpm > 1.0 && std::isfinite (t.bpm)) ? t.bpm : 120.0;
    const double dq = bpm / (60.0 * sr);
    const double barQ = (t.barQ > 0.0 && std::isfinite (t.barQ)) ? t.barQ : 4.0;

    Grid grid;
    grid.bars      = p.intervalBars > 0;
    grid.m         = std::max (1, p.intervalBars);
    grid.intervalQ = p.intervalQ > 0.0 ? p.intervalQ : 4.0;
    grid.offsetQ   = std::max (0.0, p.offsetQ);
    grid.barQ      = barQ;

    const bool timingChanged = std::abs (p.intervalQ - lastIntervalQ) > 1e-12
                            || std::abs (p.offsetQ - lastOffsetQ) > 1e-12
                            || p.intervalBars != lastIntervalBars
                            || p.refStart != originByStart;
    lastIntervalQ    = p.intervalQ;
    lastOffsetQ      = p.offsetQ;
    lastIntervalBars = p.intervalBars;

    const double barStart = t.hasBarStart ? t.barStartPpq
                                          : std::floor (t.ppq / barQ + 1e-9) * barQ;

    const bool transportStarted = t.playing && ! wasPlaying;
    wasPlaying = t.playing;
    const bool jump = t.playing && synced && std::abs (t.ppq - expectedPpq) > std::max (0.01, 4.0 * dq);

    // ---- Avvio
    const int runFade = std::max (fadeSamples, (int) std::lround (runFadeMs * sr / 1000.0));
    auto quantized = [&] (double q)
    {
        if (p.startQuant == StartQuant::sixteenth)
            return std::ceil (q / 0.25 - 1e-9) * 0.25;
        if (p.startQuant == StartQuant::bar)
            return barStart + std::max (0.0, std::ceil ((q - barStart) / barQ - 1e-9)) * barQ;
        return q;
    };
    auto restart = [&] (double fromQ)
    {
        if (running)
            releaseAll (runFade);
        running = false;
        pendingStart = true;
        startAtQ = quantized (fromQ);
    };
    if (! p.run)
    {
        if (running || pendingStart)
            releaseAll (runFade);
        running = false;
        pendingStart = false;
    }
    else if (! running && ! pendingStart)
        restart (t.ppq);
    else if (p.refStart && (transportStarted || jump || ! originByStart))
        restart (t.ppq);
    originByStart = p.refStart;

    // A trasporto fermo non c'e' una posizione che avanza: l'avvio vale subito.
    if (pendingStart && ! t.playing)
    {
        pendingStart = false;
        running = true;
        originQ = t.ppq;
    }

    if (! gainInit)
    {
        runGain = running ? 1.0 : 0.0;
        gainInit = true;
    }
    const double gainStep = 1.0 / std::max (1.0, runFadeMs * sr / 1000.0);

    auto setOrigin = [&] (Grid& gr)
    {
        if (! p.refStart)
            return;
        gr.originQ = originQ;
        if (gr.bars)
        {
            gr.barStartPpq = originQ;   // battute contate dall'avvio, con il metro attuale
            gr.barCount = 0;
        }
    };

    if (! t.playing)
    {
        if (synced)
            releaseAll();
        synced = false;
        grid.barStartPpq = barStart;
        grid.barCount = t.hasBarCount ? t.barCount : (int64_t) std::llround (barStart / barQ);
        setOrigin (grid);
    }
    else
    {
        if (jump)
            releaseAll();

        // Numero della battuta: dall'host se c'e', altrimenti contato durante la
        // riproduzione (cosi' resta giusto anche dopo un cambio di metro).
        if (t.hasBarCount)
            barCounter = t.barCount;
        else if (! synced || jump || ! t.hasBarStart || barStart < lastBarStart - 1e-6)
            barCounter = (int64_t) std::llround (barStart / barQ);
        else if (barStart > lastBarStart + 1e-6)
            barCounter += std::max<int64_t> (1, (int64_t) std::llround ((barStart - lastBarStart) / barQ));
        lastBarStart = barStart;

        grid.barStartPpq = barStart;
        grid.barCount = barCounter;
        setOrigin (grid);

        if (! synced || jump || timingChanged)
        {
            // Allinea il contatore al campione precedente: se il blocco parte
            // esattamente su un punto di cattura, la cattura scatta.
            prevIndex = grid.index (t.ppq - dq);
            synced = true;
        }
    }
    expectedPpq = t.ppq + numSamples * dq;

    for (int n = 0; n < numSamples; ++n)
    {
        const double ppqN = t.ppq + n * dq;

        if (pendingStart && t.playing && ppqN + 1e-9 >= startAtQ)
        {
            pendingStart = false;
            running = true;
            if (p.refStart)
            {
                originQ = p.startQuant == StartQuant::none ? ppqN : startAtQ;
                setOrigin (grid);
            }
            prevIndex = grid.index (ppqN - dq);
        }

        if (t.playing && running)
        {
            const int64_t idx = grid.index (ppqN);
            if (idx > prevIndex)
            {
                trigger (p, ppqN, bpm);
                if (triggers.size() < triggers.capacity())
                    triggers.push_back (n);
            }
            prevIndex = idx;
        }

        float x[maxChannels] = {};
        for (int ch = 0; ch < numChannels; ++ch)
            x[ch] = io[ch][n];

        double wetAll[maxChannels] = {};  // tutte le fette, compresa la prima
        double wetRep[maxChannels] = {};  // solo le ripetizioni (fette dalla seconda)
        double duck = 0.0;                // quanto segnale originale togliere (Insert)

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            if (t.playing)
                v.posQ = ppqN - v.startPpq;

            // Fine della raffica: arrotondata al campione piu' vicino.
            if (v.posQ >= v.startsQ[(size_t) v.nSlices] - 0.5 * dq)
            {
                v.active = false;
                continue;
            }

            const double r = v.releasing ? 1.0 - (v.relPos + 0.5) / v.relLen : 1.0;

            if (v.pos < capacity)
                for (int ch = 0; ch < numChannels; ++ch)
                    v.capture[(size_t) ch][(size_t) v.pos] = x[ch];

            while (v.k < v.nSlices - 1 && v.posQ >= v.startsQ[(size_t) v.k + 1] - 0.5 * dq)
            {
                ++v.k;
                v.sliceStart = v.pos;
            }

            const double b0 = v.startsQ[(size_t) v.k];
            const double b1 = v.startsQ[(size_t) v.k + 1];
            const int len = (int) std::max<long long> (1, std::llround (b1 / dq) - std::llround (b0 / dq));
            const int off = v.pos - v.sliceStart;
            const int rem = std::max (1, (int) std::floor ((b1 - v.posQ) / dq + 0.5));
            const bool first = v.k == 0;
            const bool last  = v.k == v.nSlices - 1;
            const bool rev   = v.reversed[(size_t) v.k] != 0;
            const bool sil   = v.silent[(size_t) v.k] != 0;

            // Una fetta al contrario puo' rileggere solo cio' che e' gia' registrato:
            // i v.sliceStart campioni dal punto di cattura. Se e' piu' lunga, suona al
            // contrario quei campioni e poi tace fino alla fine della fetta.
            const int playable = rev ? std::min ({ len, v.sliceStart, capacity }) : len;
            const int f = std::min (fadeSamples, playable / 4);
            const bool silentTail = (rev && off >= playable) || sil;

            double env = silentTail ? 0.0 : 1.0;
            double a   = 1.0;
            // Prima fetta di silenzio in Insert: il brano si spegne con una dissolvenza
            // sul punto di cattura invece che di colpo.
            if (first && sil && f > 0 && off < f && ! v.fadeInFirst)
                a = (off + 0.5) / f;
            if (f > 0 && ! silentTail)
            {
                // In Insert la prima fetta coincide con l'originale: niente fade-in,
                // salvo quando sostituisce una raffica che si sta spegnendo.
                if (off < f && (! first || p.mix == MixMode::gate || v.fadeInFirst))
                    env *= (off + 0.5) / f;
                const int remPlay = rev && playable < len ? playable - off : rem;
                if (remPlay <= f)
                    env *= (remPlay - 0.5) / f;
            }
            if (last && rem <= f && f > 0)
                a = (rem - 0.5) / f;  // a fine raffica torna l'originale

            const int readIdx = rev ? std::min (std::max (0, playable - 1 - off), capacity - 1)
                                    : std::min (std::max (0, off), capacity - 1);
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const double w = v.capture[(size_t) ch][(size_t) readIdx] * env * r;
                wetAll[ch] += w;
                if (! first)
                    wetRep[ch] += w;
            }
            duck += a * r;

            ++v.pos;
            if (v.releasing && ++v.relPos >= v.relLen)
                v.active = false;
        }

        duck = std::min (1.0, duck);

        // Avvio: dissolvenza fra l'effetto e il segnale pulito.
        if (running && runGain < 1.0)
            runGain = std::min (1.0, runGain + gainStep);
        else if (! running && runGain > 0.0)
            runGain = std::max (0.0, runGain - gainStep);

        for (int ch = 0; ch < numChannels; ++ch)
        {
            double y;
            switch (p.mix)
            {
                case MixMode::mix:    y = x[ch] + wetRep[ch]; break;
                case MixMode::insert: y = x[ch] * (1.0 - duck) + wetAll[ch]; break;
                case MixMode::gate:   y = wetAll[ch]; break;
                default:              y = x[ch]; break;
            }
            if (runGain < 1.0)
                y = runGain * y + (1.0 - runGain) * x[ch];
            io[ch][n] = (float) y;
        }
    }

    // Stato per l'interfaccia.
    const Voice* shown = nullptr;
    for (const auto& v : voices)
        if (v.active && ! v.releasing) shown = &v;

    ui.playing = t.playing;
    ui.active  = shown != nullptr;
    if (shown != nullptr)
    {
        ui.slice = shown->k;
        ui.posQ  = shown->posQ;
    }
    ui.nextQ = grid.next (t.playing ? t.ppq + numSamples * dq : t.ppq);
    ui.running = running;
    ui.pending = pendingStart;
}

// ---------------------------------------------------------------- limitatore

void SafetyLimiter::prepare (double sampleRate)
{
    thr = std::pow (10.0, limThreshDb / 20.0);
    rel = 1.0 - std::exp (-1.0 / (limReleaseS * std::max (1.0, sampleRate)));
    reset();
}

void SafetyLimiter::reset()
{
    g = 1.0;
    gMin = 1.0;
}

void SafetyLimiter::process (float* const* io, int numChannels, int numSamples)
{
    for (int n = 0; n < numSamples; ++n)
    {
        double peak = 0.0;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float v = io[ch][n];
            if (! std::isfinite (v))
                io[ch][n] = 0.0f;
            peak = std::max (peak, (double) std::abs (io[ch][n]));
        }

        const double target = peak > thr ? thr / peak : 1.0;
        if (target < g)
            g = target;                    // attacco istantaneo
        else if (g < 1.0)
        {
            g += (target - g) * rel;       // rilascio di 100 ms
            if (target - g < 1e-9)
                g = target;
        }
        gMin = std::min (gMin, g);

        if (g < 1.0 || peak > 1.0)
            for (int ch = 0; ch < numChannels; ++ch)
                io[ch][n] = (float) std::max (-1.0, std::min (1.0, io[ch][n] * g));
    }
}

} // namespace raffica
