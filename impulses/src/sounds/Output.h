// Impulsi / Risposta: uscita (dalla 0.2), indipendente da JUCE.
//
// Saturazione: leggera curva tanh sull'elettronica. A 0 % non tocca niente (il suono
// e' identico alla 0.1); per segnali piccoli il guadagno resta 1, sui picchi arrotonda
// e aggiunge armoniche.
//
// Limitatore di sicurezza in fondo alla catena, come negli altri plugin: attacco
// istantaneo, rilascio di 100 ms, canali collegati. Sotto la soglia (-1 dBFS) il
// guadagno resta 1 e il suono non cambia; l'uscita non supera mai 0 dBFS.
#pragma once

namespace impulsi
{

constexpr double limThreshDb = -1.0;
constexpr double limReleaseS = 0.1;

// amount 0..1. Guadagno di ingresso 1 + 7 * amount^2 (fino a +18 dB), uscita divisa
// per lo stesso guadagno: y = tanh (g x) / g.
void saturate (float* left, float* right, int n, double amount);

class SafetyLimiter
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* const* io, int numChannels, int numSamples);
    double minGain() const { return gMin; }   // guadagno piu' basso dall'ultimo reset

private:
    double thr = 0.891, rel = 0.0, g = 1.0, gMin = 1.0;
};

} // namespace impulsi
