// Impulsi / Risposta: descrizione dei sei suoni (nomi, intervalli dei controlli, valori iniziali).
// Dalla 0.2 il ping arriva a 16 kHz (prima 12 kHz) e il digitale a 12 kHz (prima 8 kHz);
// il centro delle due manopole resta quello della 0.1 (692.8 e 565.7 Hz).
#pragma once

namespace impulsi
{

constexpr int numSounds = 6;
enum Sound : int { click = 0, ping = 1, sub = 2, rumore = 3, digitale = 4, raffica = 5 };
constexpr int pausa = -1;

struct Range
{
    double lo, hi, def;
    bool   logScale;
    const char* label;   // etichetta breve nell'interfaccia
    const char* unit;
    double centre = 0.0; // centro della manopola (scala log); 0 = media geometrica di lo e hi
};

struct SoundSpec
{
    const char* name;    // nome italiano, usato solo come identificativo (nei nomi dei parametri salvati)
    Range dur;           // durata, ms
    Range pitch;         // altezza o tono del filtro, Hz
    Range chr;           // carattere: significato diverso per ogni suono
};

inline const SoundSpec& spec (int s)
{
    static const SoundSpec specs[numSounds] = {
        { "click",    { 0.5, 200.0,  30.0, true,  "length",    "ms" }, { 200.0, 16000.0, 4000.0, true, "tone",      "Hz" }, { 0.0,  1.0, 0.2, false, "resonance",  ""   } },
        { "ping",     { 5.0, 2000.0, 120.0, true, "length",    "ms" }, { 40.0,  16000.0, 1760.0, true, "pitch",   "Hz", 692.82032302755 }, { 0.0, 24.0, 0.0, false, "drop",     "st" } },
        { "sub",      { 30.0, 1500.0, 350.0, true, "length",   "ms" }, { 25.0,  120.0,   50.0,   true, "pitch",   "Hz" }, { 0.0, 24.0, 12.0, false, "drop",    "st" } },
        { "rumore",   { 1.0, 1000.0, 25.0, true,  "length",    "ms" }, { 100.0, 16000.0, 6000.0, true, "centre",    "Hz" }, { 0.0,  1.0, 0.5, false, "width",  ""   } },
        { "digitale", { 5.0, 1000.0, 60.0, true,  "length",    "ms" }, { 40.0,  12000.0, 1200.0, true, "pitch",   "Hz", 565.68542494924 }, { 0.0,  1.0, 0.5, false, "dirt",  ""   } },
        { "raffica",  { 5.0, 2000.0, 150.0, true, "length",    "ms" }, { 10.0,  2000.0,  120.0,  true, "frequency", "Hz" }, { 0.0,  1.0, 0.6, false, "tone",       ""   } },
    };
    return specs[s < 0 ? 0 : (s >= numSounds ? numSounds - 1 : s)];
}

// Nome mostrato nell'interfaccia (inglese dalla 0.6). L'identificativo resta spec (s).name.
inline const char* displayName (int s)
{
    static const char* names[numSounds] = { "click", "ping", "sub", "noise", "digital", "burst" };
    return names[s < 0 ? 0 : (s >= numSounds ? numSounds - 1 : s)];
}

} // namespace impulsi
