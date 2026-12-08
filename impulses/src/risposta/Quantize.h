// Risposta: quantizzazione di un evento alla griglia successiva.
#pragma once

#include <cmath>
#include <cstdint>

namespace risposta
{

// Campioni da aspettare dopo l'attacco perche' l'evento cada sulla suddivisione
// successiva della griglia (in quarti: 0.25 = 1/16, 0.125 = 1/32). Un attacco che cade
// gia' sulla griglia (entro 1e-6 quarti) non viene spostato.
inline int64_t samplesToNextGrid (double ppqOnset, double gridQ, double samplesPerQ)
{
    if (gridQ <= 0.0 || samplesPerQ <= 0.0)
        return 0;
    const double target = std::ceil (ppqOnset / gridQ - 1e-6) * gridQ;
    const double wait = (target - ppqOnset) * samplesPerQ;
    return wait > 0.0 ? (int64_t) std::llround (wait) : 0;
}

} // namespace risposta
