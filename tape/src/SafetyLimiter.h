// Limitatore di sicurezza in fondo alla catena, uguale in tutti i plugin: attacco
// istantaneo, rilascio di 100 ms, canali collegati. Sotto la soglia (-1 dBFS) il
// guadagno resta 1 e il suono non cambia; l'uscita non supera mai 0 dBFS. Valori non
// finiti diventano zero.
#pragma once

#include <algorithm>
#include <cmath>

namespace safety
{

class SafetyLimiter
{
public:
    static constexpr double thresholdDb = -1.0;
    static constexpr double releaseS    = 0.1;

    void prepare (double sampleRate)
    {
        thr = std::pow (10.0, thresholdDb / 20.0);
        rel = 1.0 - std::exp (-1.0 / (releaseS * std::max (1.0, sampleRate)));
        reset();
    }

    void reset()
    {
        g = 1.0;
        gMin = 1.0;
    }

    void process (float* const* io, int numChannels, int numSamples)
    {
        for (int n = 0; n < numSamples; ++n)
        {
            double peak = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                if (! std::isfinite (io[ch][n]))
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

    double minGain() const { return gMin; }   // guadagno piu' basso dall'ultimo reset

private:
    double thr = 0.891, rel = 0.0, g = 1.0, gMin = 1.0;
};

} // namespace safety
