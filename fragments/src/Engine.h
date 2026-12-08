// Frammenti: motore, indipendente da JUCE.
//
// Uno slicer per voci. Un suono caricato viene diviso in slice (fino a 64), che
// possono sovrapporsi. Ogni slice si suona con una nota MIDI. Lo slice suona fino
// alla fine della sua porzione da ripetere, poi la porzione si ripete (avanti,
// indietro o avanti-indietro) e alla fine si spegne con il rilascio.
// La fine dipende dall'opzione "fine" dello slice:
//   a colpo      la durata della nota non conta: la porzione si ripete per una
//                durata scritta in sedicesimi (comportamento della 0.2);
//   con la nota  la porzione si ripete finche' il tasto e' premuto (o tenuto dal
//                pedale di sustain); al rilascio parte il rilascio dello slice.
//
// Domini di tempo: le posizioni nel suono sono in campioni del suono (frame del
// file caricato); le durate (ripetizione, dissolvenze, inviluppo) sono nel tempo
// d'uscita. La trasposizione senza "mantieni la voce" cambia velocita' e altezza
// insieme (come un nastro); con "mantieni la voce" lo slice viene ricalcolato con
// TD-PSOLA, che cambia l'altezza tenendo ferme formanti e durata.

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace frammenti
{

constexpr int maxSlices = 64;
constexpr int maxVoices = 64;          // voci che suonano insieme
constexpr int voicePool = maxVoices + 16;  // piu' qualche voce che sta finendo la dissolvenza
constexpr int viewCursors = 16;

enum class LoopMode  { none = 0, forward = 1, backward = 2, pingpong = 3 };
enum class Retrigger { cut = 0, overlap = 1 };
enum class EndMode   { oneShot = 0, followNote = 1 };   // "a colpo", "con la nota"

// --------------------------------------------------------------------- suono

struct SampleData
{
    double sampleRate = 44100.0;
    std::vector<std::vector<float>> ch;   // 1 o 2 canali, stessa lunghezza
    std::string name;

    int64_t length() const   { return ch.empty() ? 0 : (int64_t) ch[0].size(); }
    int     channels() const { return (int) ch.size(); }
    double  lengthMs() const { return sampleRate > 0 ? 1000.0 * (double) length() / sampleRate : 0.0; }
};

// Quantizza a 24 bit (cosi' il suono salvato nel progetto si ripristina identico).
void quantize24 (SampleData& s);

// Indice del passaggio per lo zero piu' vicino a 'frame' entro +-searchMs (sul
// segnale medio dei canali). Fra i due campioni che cambiano segno restituisce
// quello di valore assoluto minore. Se non c'e' nessun passaggio, restituisce frame.
int64_t snapToZero (const SampleData& s, int64_t frame, double searchMs = 5.0);

// ------------------------------------------------------------------- slice

struct SliceDef
{
    int    uid        = 0;         // identita' per l'interfaccia (il motore non la usa)
    int    key        = 60;        // nota MIDI (60 = Do3, convenzione di Ableton)
    double startMs    = 0.0;
    double endMs      = 500.0;
    bool   reverse    = false;
    double semis      = 0.0;       // semitoni, i decimali sono i centesimi
    bool   keepVoice  = false;     // trasposizione a formanti ferme (PSOLA)
    double loopStartMs = 0.0;      // porzione da ripetere, dentro lo slice
    double loopEndMs   = 0.0;
    LoopMode loopMode = LoopMode::none;
    double loopDur16  = 4.0;       // durata della ripetizione in sedicesimi
    double loopFadeMs = 10.0;      // dissolvenza al giro
    Retrigger retrigger = Retrigger::cut;
    EndMode endMode   = EndMode::oneShot;   // fine: a colpo o con la nota
    double gainDb     = 0.0;
    double attackMs   = 2.0;
    double releaseMs  = 30.0;
};

// Limiti dei valori (anche per i controlli dell'interfaccia).
constexpr double minSliceMs = 5.0;
constexpr double maxSemis = 48.0;
constexpr double minDur16 = 1.0 / 16.0, maxDur16 = 256.0;
constexpr double maxFadeMs = 500.0;
constexpr double minGainDb = -60.0, maxGainDb = 12.0;
constexpr double maxAttackMs = 2000.0, maxReleaseMs = 5000.0;

// Slice con i valori convertiti in campioni del suono, pronto per il motore.
struct ResolvedSlice
{
    int row = -1;                  // riga della tabella da cui viene
    int key = 60;
    int64_t s0 = 0, s1 = 0;        // [s0, s1)
    int64_t l0 = 0, l1 = 0;        // [l0, l1) dentro [s0, s1)
    bool reverse = false;
    bool loop = false;             // ripetizione attiva (modo diverso da nessuna e durata > 0)
    LoopMode loopMode = LoopMode::none;
    double loopDurQ = 1.0;         // in quarti
    double loopFadeMs = 10.0;
    Retrigger retrigger = Retrigger::cut;
    bool followNote = false;       // fine "con la nota"
    double gain = 1.0;
    double attackMs = 2.0, releaseMs = 30.0;
    double speed = 1.0;            // rapporto di trasposizione (1 se c'e' il rendering PSOLA)
    int rendered = -1;             // indice in Program::rendered, -1 = legge dal suono
};

// Slice ricalcolato a formanti ferme: copre i campioni [offset, offset + size).
struct Rendered
{
    int64_t offset = 0;
    std::vector<std::vector<float>> ch;
};

// Tutto quello che serve al motore, immutabile una volta pubblicato.
struct Program
{
    uint64_t gen = 0;
    std::shared_ptr<const SampleData> sample;
    std::vector<ResolvedSlice> slices;
    std::vector<std::shared_ptr<const Rendered>> rendered;
};

// Rendering gia' calcolati, riusati fra un programma e il successivo.
struct RenderCache
{
    struct Entry { int64_t s0, s1; double ratio; std::shared_ptr<const Rendered> r; };
    std::vector<Entry> entries;
};

// Converte le definizioni in un programma. I valori vengono limitati ai bordi
// del suono; gli slice vuoti vengono saltati. Con una cache, i rendering a formanti
// ferme gia' calcolati vengono riusati e la cache tiene solo quelli in uso.
std::unique_ptr<Program> buildProgram (std::shared_ptr<const SampleData> sample,
                                       const std::vector<SliceDef>& defs, uint64_t gen,
                                       RenderCache* cache = nullptr);

// TD-PSOLA: traspone di 'ratio' i campioni [s0, s1) tenendo ferme formanti e durata.
// Margine di 'margin' campioni ai due lati (per le dissolvenze).
std::shared_ptr<Rendered> renderKeepVoice (const SampleData& s, int64_t s0, int64_t s1,
                                           double ratio, int64_t margin);

// ------------------------------------------------------------ analisi del suono

// Altezza con YIN su una finestra centrata in 'frame' (Hz, 0 se non intonato).
double estimatePitch (const std::vector<float>& mono, double sr, int64_t center, int window = 2048);

// Proposta automatica: inizi e fini degli slice (in campioni) da attacchi e cambi
// di altezza. sensitivity 0..1 (piu' alta = piu' slice). Bordi gia' agganciati allo zero.
struct Proposal { int64_t start, end; };
std::vector<Proposal> proposeSlices (const SampleData& s, double sensitivity);

// ------------------------------------------------------------ righe di testo

// Durata in sedicesimi: "4", "1/2", "2t" (terzina = x2/3), "3,5". Restituisce false
// e il motivo se non e' valida.
bool parseDuration16 (const std::string& text, double& out, std::string& why);
// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);
// Nota: "Do3", "Fa#2", "Sib1", "C3", "60" (60 = Do3 come in Ableton).
bool parseKey (const std::string& text, int& out, std::string& why);
std::string keyName (int key);
// Numero con virgola o punto.
bool parseNumber (const std::string& text, double& out);

// ------------------------------------------------------------------- motore

struct Transport
{
    bool   playing = false;
    double bpm     = 120.0;
};

struct MidiNote
{
    enum Kind { noteOn = 0, noteOff = 1, pedal = 2, allNotesOff = 3 };
    int offset = 0;     // campione dentro il blocco
    int note   = 60;
    float velocity = 1.0f;   // noteOn: 0..1 (0 = ignorata); pedal: >= 0,5 abbassato
    int kind = noteOn;
};

// Tempo minimo del rilascio quando si lascia il tasto di uno slice "con la nota"
// (evita il clic se il rilascio dello slice e' 0).
constexpr double minNoteOffReleaseMs = 5.0;

class Engine
{
public:
    void prepare (double hostSampleRate);
    void reset();

    // Pubblica un programma nuovo (da qualunque thread). Il motore lo legge
    // all'inizio di ogni blocco; le voci gia' partite continuano con il loro.
    void setProgram (const Program* p) { pending.store (p, std::memory_order_release); }

    // out[ch][n], 1 o 2 canali. Le note devono essere ordinate per offset.
    void process (float* const* out, int numChannels, int numSamples, const Transport& t,
                  const MidiNote* notes, int numNotes);

    // Generazione piu' vecchia ancora in uso da una voce (o il programma corrente).
    uint64_t oldestGenInUse() const { return oldestGen.load (std::memory_order_acquire); }

    int activeVoices() const { return numActive.load (std::memory_order_relaxed); }

    // Per l'interfaccia: posizioni (in campioni del suono) delle voci che suonano.
    struct Cursor { std::atomic<int> slice { -1 }; std::atomic<double> pos { 0.0 }; };
    const std::array<Cursor, viewCursors>& cursors() const { return view; }

private:
    struct Head { double pos = 0.0; int dir = 1; };

    struct Voice
    {
        bool active = false;
        const Program* prog = nullptr;
        int slice = -1;
        Head head;
        int phase = 0;              // 0 = verso la fine della porzione/slice, 1 = ripetizione
        double loopRemainQ = 0.0;
        // dissolvenza al giro: testina vecchia che continua e si spegne
        bool xf = false; Head xfHead; double xfPos = 0.0, xfLen = 1.0;
        // inviluppo
        double attackLen = 0.0, attackPos = 0.0;
        bool releasing = false; double relLen = 1.0, relPos = 0.0;
        bool cutting = false;       // taglio veloce (ripartenza o furto della voce)
        // fine "con la nota"
        bool follow = false;        // la voce segue il tasto
        int key = -1;               // nota MIDI che l'ha fatta partire
        bool held = false;          // tasto ancora premuto
        bool pedalHeld = false;     // tasto lasciato, tenuta dal pedale
        double gain = 1.0;
        uint64_t age = 0;
    };

    void startVoice (const Program* p, int sliceIndex, float velocity, int note);
    void releaseFollow (Voice& v);
    void noteOff (int note);
    void setPedal (bool down);
    void allFollowOff();
    double read (const Program* p, const ResolvedSlice& s, int ch, double pos) const;
    void beginRelease (Voice& v, double lenSamples);

    double sr = 48000.0;
    std::atomic<const Program*> pending { nullptr };
    const Program* current = nullptr;
    std::array<Voice, voicePool> voices {};
    bool pedalDown = false;
    bool wasPlaying = false;
    uint64_t ageCounter = 0;
    std::atomic<uint64_t> oldestGen { 0 };
    std::atomic<int> numActive { 0 };
    std::array<Cursor, viewCursors> view {};
};

} // namespace frammenti
