// Piano sintetico per i test e le demo: armoniche leggermente inarmoniche che decadono,
// piu' un breve colpo di martelletto (rumore filtrato) all'attacco.
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>

struct PianoNote
{
    double timeSec;
    double freqHz;
    double amp;        // picco approssimativo
    double decaySec;   // costante di tempo della fondamentale
    double endSec = 1e9;  // smorzatore: la nota si spegne in 5 ms da qui (tasto ripetuto)
};

inline void addPianoNote (std::vector<float>& buf, double sr, const PianoNote& note, uint32_t seed = 1)
{
    const long start = (long) std::lround (note.timeSec * sr);
    const long len = (long) std::min<double> ((double) buf.size() - start, note.decaySec * 6.0 * sr);
    const double B = 0.0004;
    const int harmonics = 10;
    double norm = 0.0;
    for (int k = 1; k <= harmonics; ++k) norm += 1.0 / std::pow (k, 1.2);

    uint32_t s = seed * 2654435761u + 12345u;
    double lp = 0.0;
    for (long i = 0; i < len; ++i)
    {
        const double t = i / sr;
        const double attack = std::min (1.0, t / 0.0005);
        const double damper = t < note.endSec - note.timeSec ? 1.0 : std::max (0.0, 1.0 - (t - (note.endSec - note.timeSec)) / 0.005);
        if (damper <= 0.0) break;
        double v = 0.0;
        for (int k = 1; k <= harmonics; ++k)
        {
            const double fk = k * note.freqHz * std::sqrt (1.0 + B * k * k);
            if (fk > 0.45 * sr) break;
            const double tau = note.decaySec / (1.0 + 0.6 * (k - 1));
            v += std::sin (2.0 * M_PI * fk * t + 0.3 * k) * std::exp (-t / tau) / std::pow (k, 1.2);
        }
        v /= norm;
        // martelletto: rumore passa-basso che si spegne in pochi millisecondi
        s = s * 1664525u + 1013904223u;
        const double w = (double) (s >> 8) / 8388608.0 - 1.0;
        lp += 0.3 * (w - lp);
        v += 0.25 * lp * std::exp (-t / 0.003);
        buf[(size_t) (start + i)] += (float) (note.amp * attack * damper * v);
    }
}
