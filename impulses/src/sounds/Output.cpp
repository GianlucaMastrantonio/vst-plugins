#include "Output.h"

#include <algorithm>
#include <cmath>

namespace impulsi
{

void saturate (float* left, float* right, int n, double amount)
{
    if (! (amount > 0.0))
        return;
    const double a = std::min (1.0, amount);
    const double g = 1.0 + 7.0 * a * a;
    const double inv = 1.0 / g;
    for (int i = 0; i < n; ++i)
    {
        left[i] = (float) (std::tanh (g * left[i]) * inv);
        if (right != nullptr)
            right[i] = (float) (std::tanh (g * right[i]) * inv);
    }
}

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

} // namespace impulsi
