// Impulsi / Risposta: motore dei suoni, indipendente da JUCE.
//
// Sei suoni sintetizzati, cortissimi: click, ping, sub, rumore, digitale, raffica.
// A ogni evento il suono viene scelto da una sequenza testuale che scorre evento dopo
// evento; con la casualita' > 0 un passo puo' essere sostituito da una scelta pesata e
// durata, altezza, carattere e pan vengono variati. Il generatore casuale ha un seme
// fisso e riparte a ogni restart(), quindi due riproduzioni identiche suonano uguali.
// Nessuna allocazione dopo prepare().
//
// Dalla 0.2: il digitale sopra 4 kHz passa gradualmente a una quadra senza alias
// (solo armoniche sotto 0.45 della frequenza di campionamento; da 8 kHz in su del
// tutto), sotto 4 kHz e' identico alla 0.1; la frequenza istantanea di ping e sub
// non supera 0.45 della frequenza di campionamento; "s" da sola e' una pausa, come
// negli altri plugin; un evento puo' essere "silenzioso" (fa avanzare sequenza e
// generatore casuale senza suonare), per l'Avvio con riferimento brano.

#pragma once

#include "SoundSpec.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace impulsi
{

constexpr int maxSequence = 64;
constexpr int numSlots = 2;  // Risposta usa due sequenze: attacchi deboli e forti

struct SoundSettings
{
    double durMs   = 100.0;
    double pitch   = 440.0;  // Hz
    double chr     = 0.0;    // unita' di spec(s).chr
    double levelDb = -6.0;
    double pan     = 0.0;    // -1 sinistra, +1 destra
};

struct Settings
{
    std::array<SoundSettings, numSounds> s;
    std::array<double, numSounds> weights {};  // 0..100
    double randomness = 0.0;                   // 0..1
    bool   tune = true;                        // intona ping e digitale sulla nota

    Settings();  // valori iniziali da SoundSpec
};

struct Sequence
{
    std::array<int, maxSequence> steps {};
    int size = 0;
};

// Legge "click ping click sub", "cl pi . su", "rumore, digitale". Nomi italiani o inglesi,
// bastano le prime due lettere; "." "_" "pausa" sono pause. false se nessun passo valido.
bool parseSequence (const std::string& text, Sequence& out);
const char* soundName (int s);

// Traduzione dal vivo della sequenza: una voce per parola, con le parole non valide
// segnate e il motivo (stesse regole di parseSequence).
struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};
std::vector<TokenInfo> describeSequence (const std::string& text);

struct Trigger
{
    int    forced   = -1;   // suono imposto (modo Tasti); -1 = dalla sequenza
    int    slot     = 0;    // quale sequenza usare
    double freqHz   = 0.0;  // altezza della nota (0 = nessuna)
    double velocity = 1.0;  // 0..1
    double octave   = 0.0;  // spostamento d'ottava di tutte le altezze
};

class Engine
{
public:
    static constexpr int maxVoices = 48;
    static constexpr int maxActive = 32;

    void prepare (double sampleRate);
    void reset();     // ferma le voci, sequenze dall'inizio, seme iniziale
    void restart();   // sequenze dall'inizio e seme iniziale; le voci continuano

    void setSequence (int slot, const Sequence& s) { seqs[(size_t) slot] = s; }

    // Fa partire un evento. Restituisce il suono scelto, oppure pausa. Con silent la
    // sequenza e il generatore casuale avanzano come sempre, ma non parte nessuna voce.
    int trigger (const Settings& settings, const Trigger& t, bool silent = false);

    // Somma le voci in L e R per n campioni.
    void render (float* left, float* right, int n);

    int activeVoices() const;
    double sampleRate() const { return sr; }

private:
    struct Voice
    {
        bool active = false, fading = false;
        int type = 0;
        int64_t age = 0;
        int pos = 0, len = 1, attack = 0, fadeOut = 1;
        int fadePos = 0, fadeLen = 1;
        double amp = 0.0, gainL = 0.0, gainR = 0.0;
        double env = 1.0, envMul = 1.0;
        // oscillatori
        double phase = 0.0, f0 = 0.0, drop = 0.0, dropEnv = 0.0, dropMul = 1.0;
        // filtro SVF
        double ic1 = 0.0, ic2 = 0.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, norm = 1.0;
        // rumore
        uint32_t noise = 1;
        // digitale
        double step = 0.0; int hold = 1, holdCount = 0; double held = 0.0;
        double blWeight = 0.0; int blHarmonics = 0;   // quadra senza alias (dalla 0.2)
        // raffica
        double lp = 0.0, lpA = 1.0;
    };

    double nextUniform();          // [0, 1)
    double nextSigned() { return 2.0 * nextUniform() - 1.0; }
    Voice& allocate();
    void start (Voice& v, int type, const SoundSettings& s, double velocity);
    static double tickSvf (Voice& v, double in, bool bandpass);

    double sr = 48000.0;
    std::array<Voice, maxVoices> voices;
    std::array<Sequence, numSlots> seqs;
    std::array<int, numSlots> positions {};
    uint64_t rng = 0;
    int64_t ageCounter = 0;
};

} // namespace impulsi
