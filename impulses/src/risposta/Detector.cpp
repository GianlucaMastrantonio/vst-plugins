#include "Detector.h"

#include <algorithm>
#include <cmath>

namespace risposta
{

namespace
{
    constexpr double pi = 3.14159265358979323846;
    int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }

    void hann (std::vector<double>& w, int size)
    {
        w.resize ((size_t) size);
        for (int i = 0; i < size; ++i)
            w[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * pi * i / size);
    }
}

// ---------------------------------------------------------------- Fft

void Fft::prepare (int size)
{
    n = size;
    rev.assign ((size_t) n, 0);
    int bits = 0;
    while ((1 << bits) < n) ++bits;
    for (int i = 0; i < n; ++i)
    {
        int r = 0;
        for (int b = 0; b < bits; ++b)
            if (i & (1 << b)) r |= 1 << (bits - 1 - b);
        rev[(size_t) i] = r;
    }
    tw.resize ((size_t) n / 2);
    for (int i = 0; i < n / 2; ++i)
        tw[(size_t) i] = std::polar (1.0, -2.0 * pi * i / n);
}

void Fft::forward (std::vector<std::complex<double>>& a) const
{
    for (int i = 0; i < n; ++i)
        if (i < rev[(size_t) i]) std::swap (a[(size_t) i], a[(size_t) rev[(size_t) i]]);

    for (int len = 2; len <= n; len <<= 1)
    {
        const int step = n / len;
        for (int i = 0; i < n; i += len)
            for (int j = 0; j < len / 2; ++j)
            {
                const auto u = a[(size_t) (i + j)];
                const auto v = a[(size_t) (i + j + len / 2)] * tw[(size_t) (j * step)];
                a[(size_t) (i + j)] = u + v;
                a[(size_t) (i + j + len / 2)] = u - v;
            }
    }
}

// ---------------------------------------------------------------- Detector

void Detector::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    delay = (int) std::lround (0.060 * sr);

    nOnset = nextPow2 ((int) std::lround (0.021 * sr));
    hop = nOnset / 8;
    fftOnset.prepare (nOnset);
    hann (winOnset, nOnset);
    kMax = std::min (nOnset / 2 - 1, (int) (10000.0 / (sr / nOnset)));
    for (auto& m : logMag) m.assign ((size_t) nOnset / 2, 0.0);
    fluxHist.assign (32, 0.0);

    // Finestra per l'altezza: 54 ms (dopo l'attacco deve stare dentro la latenza),
    // FFT con zeri aggiunti fino alla potenza di 2 successiva.
    lenPitch = (int) std::lround (0.054 * sr);
    nPitch = nextPow2 (lenPitch);
    fftPitch.prepare (nPitch);
    hann (winPitch, lenPitch);
    magBefore.assign ((size_t) nPitch / 2, 0.0);
    magAfter.assign ((size_t) nPitch / 2, 0.0);
    diffSpec.assign ((size_t) nPitch / 2, 0.0);
    work.assign ((size_t) std::max (nOnset, nPitch), {});

    const int histSize = nextPow2 (delay + 3 * lenPitch + 2 * nOnset + 64);
    hist.assign ((size_t) histSize, 0.0f);
    cum.assign ((size_t) histSize, 0.0);
    histMask = histSize - 1;
    reset();
}

void Detector::reset()
{
    n = 0;
    lastOnset = -1000000000;
    std::fill (hist.begin(), hist.end(), 0.0f);
    std::fill (cum.begin(), cum.end(), 0.0);
    prev = 0.0f;
    cumTotal = 0.0;
    for (auto& m : logMag) std::fill (m.begin(), m.end(), 0.0);
    logIdx = 0;
    flux.fill (0.0);
    fluxEnd.fill (0);
    std::fill (fluxHist.begin(), fluxHist.end(), 0.0);
    fluxPos = fluxCount = 0;
    fluxSum = 0.0;
    hopPos = 0;
    pendingCount = 0;
}

double Detector::energy (int64_t a, int64_t b) const
{
    a = std::max<int64_t> (a, std::max<int64_t> (1, n - (int64_t) cum.size() + 1));
    if (b <= a) return 0.0;
    return cum[(size_t) ((b - 1) & histMask)] - cum[(size_t) ((a - 1) & histMask)];
}

void Detector::magnitudes (int64_t start, const Fft& f, const std::vector<double>& window, std::vector<double>& mag)
{
    const int size = f.size();
    const int len = (int) window.size();
    for (int i = 0; i < size; ++i)
        work[(size_t) i] = { i < len && start + i >= 0 ? at (start + i) * window[(size_t) i] : 0.0, 0.0 };
    f.forward (work);
    const double norm = 4.0 / len;  // un seno di ampiezza a da' circa a nel suo bin
    for (int k = 0; k < size / 2; ++k)
        mag[(size_t) k] = std::abs (work[(size_t) k]) * norm;
}

double Detector::refineOnset (int64_t center) const
{
    // Cerca vicino al centro della finestra in cui il flusso ha il picco.
    const int64_t from = center - (int64_t) std::lround (0.007 * sr);
    const int64_t to   = center + (int64_t) std::lround (0.004 * sr);
    // Punto di massimo aumento dell'energia della derivata: dopo 1,5 ms contro prima 5 ms.
    const int64_t after = std::max<int64_t> (8, (int64_t) std::lround (0.0015 * sr));
    const int64_t before = std::max<int64_t> (16, (int64_t) std::lround (0.005 * sr));
    double best = -1e300;
    int64_t bestI = to;
    for (int64_t i = from; i <= to; ++i)
    {
        const double ea = energy (i, i + after) / after;
        const double eb = energy (i - before, i) / before;
        const double r = std::log (ea + 1e-12) - std::log (eb + 1e-12);
        if (r > best) { best = r; bestI = i; }
    }
    // Aumento troppo debole (nota piano sotto una forte): resta il centro della finestra.
    return best > std::log (3.0) ? (double) bestI : (double) center;
}

void Detector::analyseFrame (const DetectorSettings& s)
{
    const int64_t end = n;  // finestra [end - nOnset, end)
    std::vector<double>& cur = logMag[(size_t) logIdx];
    const std::vector<double>& old = logMag[(size_t) ((logIdx + 1) % 3)];  // due finestre fa

    for (int i = 0; i < nOnset; ++i)
        work[(size_t) i] = { at (end - nOnset + i) * winOnset[(size_t) i], 0.0 };
    fftOnset.forward (work);
    const double norm = 4.0 / nOnset;
    double f = 0.0;
    for (int k = 1; k <= kMax; ++k)
    {
        cur[(size_t) k] = std::log (1.0 + 1000.0 * std::abs (work[(size_t) k]) * norm);
        f += std::max (0.0, cur[(size_t) k] - old[(size_t) k]);
    }
    f /= kMax;
    logIdx = (logIdx + 1) % 3;  // ora logIdx punta alla finestra piu' vecchia, da sovrascrivere

    flux[2] = flux[1]; flux[1] = flux[0]; flux[0] = f;
    fluxEnd[2] = fluxEnd[1]; fluxEnd[1] = fluxEnd[0]; fluxEnd[0] = end;

    // Soglia adattiva sulla media delle 32 finestre precedenti (circa 85 ms).
    const double mean = fluxCount > 0 ? fluxSum / fluxCount : 0.0;
    const double thr = 1.5 * mean + (0.01 + 0.09 * (1.0 - s.sensitivity) * (1.0 - s.sensitivity));
    lastThr = thr;

    // Picco: la finestra precedente supera la soglia ed e' un massimo locale.
    if (flux[1] > thr && flux[1] > flux[2] && flux[1] >= flux[0])
    {
        const int64_t peakEnd = fluxEnd[1];
        const double onset = refineOnset (peakEnd - nOnset / 2);
        const int64_t t = (int64_t) onset;
        const int64_t minDist = (int64_t) std::llround (std::max (1.0, s.minDistMs) * sr / 1000.0);
        if (t - lastOnset >= minDist && pendingCount < (int) pending.size())
        {
            pending[(size_t) pendingCount++] = t;
            lastOnset = t;
        }
    }

    fluxSum += f - fluxHist[(size_t) fluxPos];
    fluxHist[(size_t) fluxPos] = f;
    fluxPos = (fluxPos + 1) % (int) fluxHist.size();
    fluxCount = std::min (fluxCount + 1, (int) fluxHist.size());
}

double Detector::estimatePitch (int64_t onset)
{
    const int64_t gap = (int64_t) std::lround (0.003 * sr);
    // "Prima": massimo su tre finestre sfalsate di 1/3, cosi' i battimenti fra note che
    // suonano gia' non sembrano armoniche nuove.
    magnitudes (onset - lenPitch, fftPitch, winPitch, magBefore);
    for (int j = 1; j <= 2; ++j)
    {
        magnitudes (onset - lenPitch - j * lenPitch / 3, fftPitch, winPitch, magAfter);
        for (int k = 0; k < nPitch / 2; ++k)
            magBefore[(size_t) k] = std::max (magBefore[(size_t) k], magAfter[(size_t) k]);
    }
    magnitudes (onset + gap, fftPitch, winPitch, magAfter);

    double total = 0.0;
    for (int k = 0; k < nPitch / 2; ++k)
    {
        diffSpec[(size_t) k] = std::max (0.0, magAfter[(size_t) k] - magBefore[(size_t) k]);
        total += diffSpec[(size_t) k];
    }
    if (total < 1e-6)
        return 0.0;

    const double binHz = sr / nPitch;
    // Valore dello spettro differenza esattamente a hz (interpolazione lineare fra i bin).
    auto bandMax = [&] (double hz)
    {
        const double pos = hz / binHz;
        const int k = (int) std::floor (pos);
        if (k < 1 || k + 1 >= nPitch / 2) return 0.0;
        const double frac = pos - k;
        return diffSpec[(size_t) k] * (1.0 - frac) + diffSpec[(size_t) k + 1] * frac;
    };

    // Somma delle armoniche su una griglia di 1/8 di semitono fra 40 e 2000 Hz.
    double bestScore = 0.0, bestF = 0.0;
    for (double f = 40.0; f <= 2000.0; f *= std::pow (2.0, 1.0 / 96.0))
    {
        double score = 0.0;
        for (int h = 1; h <= 8; ++h)
        {
            const double hz = h * f;
            if (hz > 0.45 * sr) break;
            score += std::pow (h, -0.6) * bandMax (hz);
        }
        if (score > bestScore) { bestScore = score; bestF = f; }
    }
    if (bestF <= 0.0)
        return 0.0;

    // Rifinitura: posizione interpolata dei picchi delle armoniche nuove dopo l'attacco,
    // media pesata di (frequenza del picco / numero dell'armonica).
    double maxContribution = 0.0;
    for (int h = 1; h <= 6; ++h)
        if (h * bestF < 0.45 * sr) maxContribution = std::max (maxContribution, bandMax (h * bestF));
    double num = 0.0, den = 0.0;
    for (int h = 1; h <= 6; ++h)
    {
        const double hz = h * bestF;
        if (hz > 0.45 * sr) break;
        const double wgt = bandMax (hz);
        if (wgt < 0.2 * maxContribution) continue;
        int k = (int) std::lround (hz / binHz);
        int best = k;
        for (int j = k - 2; j <= k + 2; ++j)
            if (j > 1 && j < nPitch / 2 - 1 && magAfter[(size_t) j] > magAfter[(size_t) best]) best = j;
        if (best <= 1 || best >= nPitch / 2 - 1) continue;
        const double a = std::log (magAfter[(size_t) best - 1] + 1e-12);
        const double b = std::log (magAfter[(size_t) best] + 1e-12);
        const double c = std::log (magAfter[(size_t) best + 1] + 1e-12);
        const double dd = a - 2.0 * b + c;
        const double shift = std::abs (dd) > 1e-12 ? std::max (-0.5, std::min (0.5, 0.5 * (a - c) / dd)) : 0.0;
        const double peakHz = (best + shift) * binHz;
        if (std::abs (std::log2 (peakHz / hz)) > 0.06) continue;  // picco troppo lontano: non e' questa armonica
        num += wgt * peakHz / h;
        den += wgt;
    }
    return den > 0.0 ? num / den : bestF;
}

bool Detector::push (float x, const DetectorSettings& s, Onset& out)
{
    const int64_t idx = n;
    hist[(size_t) (idx & histMask)] = x;
    const double d = (double) x - prev;
    prev = x;
    cumTotal += d * d;
    cum[(size_t) (idx & histMask)] = cumTotal;
    ++n;

    if (++hopPos >= hop)
    {
        hopPos = 0;
        if (n >= nOnset)
            analyseFrame (s);
    }

    if (pendingCount > 0 && idx >= pending[0] + delay)
    {
        const int64_t onset = pending[0];
        for (int i = 1; i < pendingCount; ++i) pending[(size_t) i - 1] = pending[(size_t) i];
        --pendingCount;

        double peak = 0.0;
        const int64_t peakEnd = onset + (int64_t) std::lround (0.010 * sr);
        for (int64_t i = onset; i <= peakEnd; ++i)
            peak = std::max (peak, (double) std::abs (at (i)));

        out.time   = onset;
        out.peakDb = 20.0 * std::log10 (peak + 1e-12);
        out.strong = out.peakDb >= s.strongDb;
        out.freqHz = estimatePitch (onset);
        return true;
    }
    return false;
}

} // namespace risposta
