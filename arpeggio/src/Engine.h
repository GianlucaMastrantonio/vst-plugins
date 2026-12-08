// Arpeggio: motore, indipendente da JUCE.
//
// Riceve note MIDI e produce note MIDI. Due modi.
// - Per nota: ogni nota tenuta prende una riga (fino a 8). Ogni riga ha quattro colonne che si
//   sfasano fra loro: tempi (sedicesimi; t terzina, s pausa), altezze (semitoni interi dalla nota),
//   accenti (> forte, . debole, - normale) e durata (percentuale del passo, ~ lega alla successiva).
//   Le righe "girano sempre": il loro ritmo scorre agganciato al brano (o all'Avvio) anche senza nota;
//   una nota che arriva suona dal primo colpo successivo della sua riga.
// - Ordine: una sola riga che suona le note tenute in un ordine scritto (indici dalla piu' grave,
//   oppure stili: su, giu', su-giu', converge, diverge, con-div, premute, accordo, caso, caso-nuova,
//   caso-fisso; r capovolge l'ordine), con le stesse colonne.
//
// Dalla 0.2: colonna offset, swing, ripartenza (sempre, con la nota, ogni N), ripetizioni,
// trasposizione a ogni giro e velocity che va verso un valore. Vedi Params.
//
// Numerazione delle note (modo per nota): per altezza (1 = la piu' grave, riassegnamento alla
// battuta successiva o subito; anche "alla battuta" il riassegnamento e' immediato quando non
// interrompe nessuna riga che ha gia' suonato, cosi' un accordo arpeggiato a mano parte subito) oppure per ordine (il conteggio va sempre avanti; oltre il massimo
// la nota nuova prende la riga della nota tenuta da piu' tempo).

#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace arpeggio
{

constexpr int    maxRows    = 8;
constexpr int    maxSteps   = 64;
constexpr int    maxHeld    = 16;
constexpr double minValue16 = 0.125;
constexpr double maxValue16 = 64.0;
constexpr int    velStrong  = 112, velNormal = 84, velWeak = 56;

enum class StartQuant { none = 0, sixteenth = 1, bar = 2 };
enum class Accent     { strong = 0, weak = 1, normal = 2 };   // > . -
enum class Mode       { perNote = 0, order = 1 };
enum class Numbering  { byPitch = 0, byOrder = 1 };
enum class Reassign   { atBar = 0, now = 1 };
enum class SwingGrid  { eighth = 0, sixteenth = 1 };
enum class Restart    { always = 0, onNote = 1, everyN = 2 };
enum class RestartUnit { bars = 0, sixteenths = 1 };

// ------------------------------------------------------------- righe di testo

struct TokenInfo
{
    std::string text;
    bool ok = true;
    std::string what;
};

struct TimeStep { double len16 = 4.0; bool rest = false; };
struct TimeLine { std::array<TimeStep, maxSteps> steps {}; int size = 0; };
struct PitchLine { std::array<int, maxSteps> steps {}; int size = 0; };
struct AccentLine { std::array<Accent, maxSteps> steps {}; int size = 0; };
struct DurStep { double pct = 80.0; bool tie = false; };
struct DurLine { std::array<DurStep, maxSteps> steps {}; int size = 0; };

// Ordine: valori > 0 indici (1 = la nota piu' grave), negativi gli stili.
constexpr int orderUp = -1, orderDown = -2, orderUpDown = -3, orderConverge = -4, orderDiverge = -5,
              orderConDiv = -6, orderPressed = -7, orderChord = -8, orderRandom = -9, orderRandomNew = -10,
              orderRandomFixed = -11;
struct OrderLine { std::array<int, maxSteps> steps {}; int size = 0; bool reversed = false; };

// Ordine espanso per N note: un elemento per passo non pausa.
// 1..8 posizione per altezza; 100+k k-esima premuta; 200 accordo; 300+k caso (posizione k a
// casualita' 0); 400+k caso-nuova; 500+k caso-fisso.
constexpr int slotPressed = 100, slotChord = 200, slotRandom = 300, slotRandomNew = 400, slotRandomFixed = 500;
void expandOrder (const OrderLine& ol, int numNotes, std::vector<int>& out);

// Ogni parse restituisce false se il testo non e' vuoto ma non contiene niente di valido
// (la riga precedente resta). Un testo vuoto e' valido e da' size 0.
bool parseTimes (const std::string& text, TimeLine& out);
bool parsePitches (const std::string& text, PitchLine& out);
bool parseAccents (const std::string& text, AccentLine& out);
bool parseDurations (const std::string& text, DurLine& out);
bool parseOrder (const std::string& text, OrderLine& out);
bool parseOffset (const std::string& text, int& out);   // un intero, anche negativo; vuoto = 0

std::vector<TokenInfo> describeTimes (const std::string& text);
std::vector<TokenInfo> describePitches (const std::string& text);
std::vector<TokenInfo> describeAccents (const std::string& text);
std::vector<TokenInfo> describeDurations (const std::string& text);
std::vector<TokenInfo> describeOrder (const std::string& text);
std::vector<TokenInfo> describeOffset (const std::string& text, bool orderRow);

double timesSum16 (const TimeLine& t);
const char* symbolOf (Accent a);
// Sedicesimi come numero intero o misto con simboli: "8", "6½", "5⅓" (senza "/16").
std::string formatSixteenths (double v16);
// Nome di una nota MIDI: "Do3" (60 = Do3, come in Ableton).
std::string noteName (int midi);

struct Row
{
    TimeLine times;      // vuota = riga spenta
    PitchLine pitches;   // vuota = 0
    AccentLine accents;  // vuota = -
    DurLine durations;   // vuota = 80%
    int offset = 0;      // per nota: la riga parte dal passo offset; ordine: l'ordine parte da li'
};

struct OrderRow
{
    Row row;
    OrderLine order;     // vuota = su
};

// ------------------------------------------------------------------ scale

constexpr int numScales = 11;
const char* scaleName (int type);
// Nota della scala piu' vicina (a parita' quella sotto).
int snapToScale (int midi, int tonic, int type);
bool inScale (int midi, int tonic, int type);
// Sposta di deg gradi della scala (midi deve essere nella scala).
int shiftDegrees (int midi, int deg, int tonic, int type);

// ------------------------------------------------------------------ parametri

struct Params
{
    Mode mode = Mode::perNote;
    Numbering numbering = Numbering::byPitch;
    Reassign reassign = Reassign::atBar;
    int maxNotes = 8;
    bool latch = false;
    bool scaleOn = false;
    int tonic = 0;          // 0 = Do
    int scaleType = 0;      // 0 = maggiore
    bool run = true;
    StartQuant startQuant = StartQuant::sixteenth;
    bool refStart = false;

    // dalla 0.2
    double randomness = 1.0;                  // 0..1, per gli stili casuali
    double swing = 0.0;                       // 0..1: 1 = il colpo in levare va avanti di 1/3 della griglia
    SwingGrid swingGrid = SwingGrid::sixteenth;
    Restart restart = Restart::always;
    int restartEvery = 1;                     // 1..64
    RestartUnit restartUnit = RestartUnit::bars;
    int repetitions = 0;                      // giri del pattern, 0 = infiniti
    int transpSteps = 0;                      // 0 = spenta
    int transpDist = 12;                      // semitoni, o gradi con la scala accesa
    double velTime16 = 0.0;                   // 0 = spenta
    int velTarget = 1;
    bool velRestart = false;
};

struct Transport
{
    bool   playing = false;
    bool   hasPpq  = false;
    double ppq     = 0.0;
    double bpm     = 120.0;
    double barQ    = 4.0;
};

struct MidiEvent { int sample = 0; bool on = false; int note = 60; int velocity = 0; };

class Engine
{
public:
    Engine();
    void prepare (double sampleRate);
    void reset();   // nessuna nota in uscita resta accesa: chiama allNotesOff prima, se serve

    void setRow (int index, const Row& r);
    void setOrderRow (const OrderRow& r);

    // Elabora un blocco. in: eventi in ordine di campione. out: viene svuotato e riempito.
    void process (int numSamples, const std::vector<MidiEvent>& in, const Params& p, const Transport& t,
                  std::vector<MidiEvent>& out);

    // Spegne ogni nota in uscita al campione dato (out non viene svuotato).
    void allNotesOff (int sample, std::vector<MidiEvent>& out);
    int soundingCount() const;

    // Per il disegno (thread qualunque).
    int viewRowNote (int r) const { return vRowNote[(size_t) r].load (std::memory_order_relaxed); }
    int viewRowOut (int r) const { return vRowOut[(size_t) r].load (std::memory_order_relaxed); }
    double viewQ() const { return vQ.load (std::memory_order_relaxed); }     // quarti dal riferimento
    bool viewRunning() const { return vRun.load (std::memory_order_relaxed); }
    int viewHeldCount() const { return vHeld.load (std::memory_order_relaxed); }
    int viewOrderPosition() const { return vOrderPos.load (std::memory_order_relaxed); }   // 0 = la piu' grave, -1 nessuna
    int viewOrderNote (int i) const { return vOrderNotes[(size_t) i].load (std::memory_order_relaxed); } // note in ordine di altezza
    int viewPressedNote (int i) const { return vPressNotes[(size_t) i].load (std::memory_order_relaxed); }  // note in gioco, in ordine di pressione
    double viewPatternOrigin() const { return vPatternOrigin.load (std::memory_order_relaxed); }   // quarti dal riferimento
    static constexpr int allPositions = -2;   // viewOrderPosition con l'accordo
    static constexpr double joinWindowSeconds = 0.030;

private:
    struct Voice
    {
        bool stepValid = false;
        int curStep = 0;
        int64_t nonRest = 0;      // passi non pausa prima di quello corrente (dall'origine)
        double stepStartQ = 0.0, stepLenQ = 1.0;
        std::array<int, maxRows> out {};   // note in uscita (dopo altezza, scala e trasposizione)
        int outN = 0;
        double offAtQ = 0.0;
        bool tie = false;
        // colpo ritardato dallo swing
        bool pending = false;
        double pendingAtQ = 0.0, pendingOffQ = 0.0;
        std::array<int, maxRows> pNotes {};
        int pN = 0, pVel = 0;
        bool pTie = false;
        // giri e ripetizioni
        bool counting = false;
        int64_t count = 0;
        double lastEnteredQ = -1.0e300;
        bool entryCounted = false, entryPlays = false;
        int64_t entryGiro = 0;
        int lastBase = -1;        // per caso-nuova
        int firstOut() const { return outN > 0 ? out[0] : -1; }
    };
    struct Held { int note = 0; int velocity = 0; int64_t seq = 0; int row = -1; bool replaced = false; };

    void emitOn (int n, int note, int vel, std::vector<MidiEvent>& out);
    void emitOff (int n, int note, std::vector<MidiEvent>& out);
    void endVoice (Voice& v, int n, std::vector<MidiEvent>& out);       // spegne e annulla il colpo in attesa
    void releaseNotes (Voice& v, int n, std::vector<MidiEvent>& out);   // spegne soltanto
    void fire (Voice& v, int n, double q, double dq, std::vector<MidiEvent>& out);
    void resetCounters();
    void resetRandom();
    double rnd();
    double patternOriginAt (double q, double origin, double barQ, const Params& p) const;
    void restartPattern (int n, std::vector<MidiEvent>& out);
    int resolveOrder (Voice& v, int64_t pos, const Params& p, int* notes);
    void handleInput (const MidiEvent& e, const Params& p, int n, std::vector<MidiEvent>& out);
    void activeAdded (int note, int vel, const Params& p, int n, std::vector<MidiEvent>& out);
    void activeRemoved (int note, const Params& p, int n, std::vector<MidiEvent>& out);
    void applyPitchAssignment (const Params& p, int n, std::vector<MidiEvent>& out);
    bool pitchAssignmentIsQuiet (const Params& p);
    void assignRow (int r, int note)
    {
        if (rowAssign[(size_t) r] < 0 && note >= 0) voices[(size_t) r].counting = false;   // la riga riceve una nota: i giri ricominciano
        rowAssign[(size_t) r] = note; rowPlayed[(size_t) r] = false;
    }
    void freeRowsAbove (int maxNotes, int n, std::vector<MidiEvent>& out);
    void locate (Voice& v, const TimeLine& tl, int64_t nonRestPerCycle, const std::array<int, maxSteps + 1>& before,
                 double q, double origin);
    void stepVoice (Voice& v, const Row& row, const TimeLine& tl, int64_t nrpc, const std::array<int, maxSteps + 1>& before,
                    double q, double origin, double gridOrigin, double dq, int n, int baseNote, const Params& p, bool canPlay,
                    std::vector<MidiEvent>& out, int orderVoice);
    void sortedActive (const Params& p, std::vector<int>& dest) const;

    double sr = 48000.0;
    std::array<Row, maxRows> rows {};
    std::array<int64_t, maxRows> rowNrpc {};
    std::array<std::array<int, maxSteps + 1>, maxRows> rowBefore {};
    std::array<bool, maxRows> rowDirty {};
    OrderRow orderRow;
    int64_t orderNrpc = 0;
    std::array<int, maxSteps + 1> orderBefore {};
    bool orderDirty = false;
    std::vector<int> orderExpanded;
    int orderExpandedFor = -1;

    std::array<Voice, maxRows> voices {};
    Voice orderVoiceState;
    std::array<int, maxRows> rowAssign {};   // nota in ingresso assegnata alla riga, -1 nessuna
    std::array<bool, maxRows> rowPlayed {};  // la riga ha gia' suonato la nota assegnata
    std::array<int, 128> refCount {};

    // note in ingresso
    std::vector<int> physical;   // tasti premuti
    std::vector<Held> active;    // note che comandano l'arpeggio
    int64_t seqCounter = 0;
    int nextNumber = 1;
    bool pendingAssign = false;

    // parametri del blocco precedente
    Mode lastMode = Mode::perNote;
    Numbering lastNumbering = Numbering::byPitch;
    int lastMax = 8;
    bool lastLatch = false;
    bool lastScaleOn = false;
    int lastTonic = 0, lastScaleType = 0;
    bool firstBlock = true;

    // orologio (come negli altri plugin)
    double clockQ = 0.0;
    bool clockValid = false, wasPlaying = false;
    bool running = true, pendingStart = false, originByStart = false;
    double startAtQ = 0.0, originQ = 0.0;
    double prevQ = 0.0;

    std::vector<int> scratch;
    std::vector<int> pressScratch;

    // dalla 0.2
    uint64_t rngState = 0;
    std::array<int, maxRows> fixedPerm {};
    double permRandomness = -1.0;
    bool restartValid = false;
    double restartQ = 0.0, lateFromQ = 0.0, lateUntilQ = -1.0e300;
    bool patternOriginValid = false;
    double lastPatternOrigin = 0.0;
    double rampStartQ = 0.0;
    bool noteAdded = false, phraseStarted = false;
    double velRatio = 1.0;   // per il blocco corrente

    std::array<std::atomic<int>, maxRows> vRowNote {}, vRowOut {};
    std::array<std::atomic<int>, maxHeld> vOrderNotes {}, vPressNotes {};
    std::atomic<double> vQ { 0.0 };
    std::atomic<bool> vRun { true };
    std::atomic<int> vHeld { 0 };
    std::atomic<int> vOrderPos { -1 };
    std::atomic<double> vPatternOrigin { 0.0 };
    int orderPos = -1;
};

} // namespace arpeggio
