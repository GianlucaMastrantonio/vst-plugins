// Test numerici del motore di Arpeggio (senza JUCE).

#include "../src/Engine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace arpeggio;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("  FALLITO (riga %d): ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static constexpr double SR = 48000.0;
static constexpr int Q = 24000;   // un quarto a 120 bpm

struct Ev { int64_t s; bool on; int note; int vel; };

struct Run
{
    Engine e;
    Params p;
    Transport t;
    double ppq = 0.0;
    int64_t pos = 0;
    std::vector<Ev> evs;
    std::vector<std::pair<int64_t, MidiEvent>> queue;
    bool sounding[128] {};
    int doubleOn = 0, orphanOff = 0, badOrder = 0;
    std::function<void (Run&, int)> perBlock;   // chiamata prima di ogni blocco (tempo, parametri)

    Run()
    {
        e.prepare (SR);
        t.playing = true; t.hasPpq = true; t.bpm = 120.0; t.barQ = 4.0;
        p.startQuant = StartQuant::none;
    }

    void row (int i, const std::string& times, const std::string& pitches = "", const std::string& acc = "", const std::string& dur = "")
    {
        Row r;
        parseTimes (times, r.times); parsePitches (pitches, r.pitches); parseAccents (acc, r.accents); parseDurations (dur, r.durations);
        e.setRow (i, r);
    }

    void order (const std::string& ord, const std::string& times, const std::string& pitches = "", const std::string& acc = "", const std::string& dur = "")
    {
        OrderRow r;
        parseOrder (ord, r.order);
        parseTimes (times, r.row.times); parsePitches (pitches, r.row.pitches); parseAccents (acc, r.row.accents); parseDurations (dur, r.row.durations);
        e.setOrderRow (r);
    }

    void rowOff (int i, const std::string& times, const std::string& pitches, int offset, const std::string& acc = "", const std::string& dur = "")
    {
        Row r;
        parseTimes (times, r.times); parsePitches (pitches, r.pitches); parseAccents (acc, r.accents); parseDurations (dur, r.durations);
        r.offset = offset;
        e.setRow (i, r);
    }

    void orderOff (const std::string& ord, const std::string& times, int offset, const std::string& pitches = "", const std::string& dur = "")
    {
        OrderRow r;
        parseOrder (ord, r.order);
        parseTimes (times, r.row.times); parsePitches (pitches, r.row.pitches); parseDurations (dur, r.row.durations);
        r.row.offset = offset;
        e.setOrderRow (r);
    }

    void key (int64_t s, int note, bool on, int vel = 100) { queue.push_back ({ s, { 0, on, note, on ? vel : 0 } }); }

    void go (int64_t total, int block = 512)
    {
        std::stable_sort (queue.begin(), queue.end(), [] (auto& a, auto& b) { return a.first < b.first; });
        std::vector<MidiEvent> in, out;
        const int64_t end = pos + total;
        while (pos < end)
        {
            const int n = (int) std::min<int64_t> (block, end - pos);
            if (perBlock) perBlock (*this, n);
            in.clear();
            for (auto it = queue.begin(); it != queue.end();)
            {
                if (it->first < pos + n) { auto m = it->second; m.sample = (int) std::max<int64_t> (0, it->first - pos); in.push_back (m); it = queue.erase (it); }
                else ++it;
            }
            t.ppq = ppq;
            e.process (n, in, p, t, out);
            int last = 0;
            for (auto& m : out)
            {
                if (m.sample < last || m.sample >= n) ++badOrder;
                last = m.sample;
                if (m.on) { if (sounding[m.note]) ++doubleOn; sounding[m.note] = true; }
                else { if (! sounding[m.note]) ++orphanOff; sounding[m.note] = false; }
                evs.push_back ({ pos + m.sample, m.on, m.note, m.velocity });
            }
            if (t.playing) ppq += n * t.bpm / (60.0 * SR);
            pos += n;
        }
    }

    int soundingNow() const { int c = 0; for (bool b : sounding) c += b; return c; }
    std::vector<Ev> ons (int64_t from = 0, int64_t to = INT64_MAX) const
    {
        std::vector<Ev> r;
        for (auto& v : evs) if (v.on && v.s >= from && v.s < to) r.push_back (v);
        return r;
    }
    std::vector<Ev> offs (int64_t from = 0, int64_t to = INT64_MAX) const
    {
        std::vector<Ev> r;
        for (auto& v : evs) if (! v.on && v.s >= from && v.s < to) r.push_back (v);
        return r;
    }
    bool clean() const { return doubleOn == 0 && orphanOff == 0 && badOrder == 0; }
};

static std::string list (const std::vector<Ev>& v, size_t maxN = 12)
{
    std::string s;
    for (size_t i = 0; i < v.size() && i < maxN; ++i)
        s += std::to_string (v[i].s) + ":" + std::to_string (v[i].note) + "/" + std::to_string (v[i].vel) + " ";
    return s;
}

// --------------------------------------------------------------- lettura delle righe

static void testParsing()
{
    std::printf ("lettura delle righe\n");
    TimeLine t;
    CHECK (parseTimes ("4 2 2 1/2 3t 2s", t) && t.size == 6, "tempi: %d passi", t.size);
    CHECK (std::abs (t.steps[3].len16 - 0.5) < 1e-12 && std::abs (t.steps[4].len16 - 2.0) < 1e-12 && t.steps[5].rest, "frazione, terzina, pausa");
    CHECK (std::abs (timesSum16 (t) - 12.5) < 1e-12, "somma %g", timesSum16 (t));
    CHECK (formatSixteenths (12.5) == "12½" && formatSixteenths (16.0 / 3.0) == "5⅓" && formatSixteenths (0.5) == "½", "frazioni: %s %s", formatSixteenths (12.5).c_str(), formatSixteenths (16.0 / 3.0).c_str());
    CHECK (! parseTimes ("> .", t) && t.size == 6, "accents nei times rifiutati, row precedente intatta");
    auto d = describeTimes ("4 x 2r ~");
    CHECK (d.size() == 4 && d[0].ok && ! d[1].ok && ! d[2].ok && ! d[3].ok, "errori dei tempi");
    CHECK (d[2].what.find ("order") != std::string::npos && d[3].what.find ("length") != std::string::npos, "spiegazioni: %s / %s", d[2].what.c_str(), d[3].what.c_str());
    CHECK (describeTimes ("2s")[0].what == "rest 2/16", "traduzione pausa: %s", describeTimes ("2s")[0].what.c_str());

    PitchLine pl;
    CHECK (parsePitches ("0 7 -5 +12 12", pl) && pl.size == 5 && pl.steps[2] == -5 && pl.steps[3] == 12, "pitches");
    auto dp = describePitches ("0 1.5 4s");
    CHECK (! dp[1].ok && dp[1].what.find ("whole") != std::string::npos && ! dp[2].ok, "altezze sbagliate: %s", dp[1].what.c_str());

    AccentLine al;
    CHECK (parseAccents (">..- >", al) && al.size == 5 && al.steps[0] == Accent::strong && al.steps[1] == Accent::weak && al.steps[3] == Accent::normal, "accenti attaccati");
    CHECK (! describeAccents ("4")[0].ok, "numero negli accents");

    DurLine dl;
    CHECK (parseDurations ("50 ~ 100% 150", dl) && dl.size == 4 && dl.steps[1].tie && std::abs (dl.steps[3].pct - 100.0) < 1e-12, "durate");
    CHECK (describeDurations ("150")[0].what.find ("limited") != std::string::npos, "durata limitata");

    OrderLine ol;
    CHECK (parseOrder ("1 3 2 4", ol) && ol.size == 4 && ol.steps[1] == 3 && ! ol.reversed, "order");
    CHECK (parseOrder ("up-down r", ol) && ol.size == 1 && ol.steps[0] == orderUpDown && ol.reversed, "up-down r");
    CHECK (! describeOrder ("9")[0].ok && ! describeOrder ("x")[0].ok, "ordine sbagliato");
    CHECK (parseTimes ("", t) && t.size == 0, "row empty valida");
    CHECK (noteName (60) == "C3" && noteName (61) == "C#3", "nomi delle note: %s", noteName (60).c_str());
}

// --------------------------------------------------------------- campioni esatti

static void testBasic()
{
    std::printf ("per note: campioni, pitches, accents, length\n");
    Run r;
    r.row (0, "4", "0 7", "> -", "50");
    r.key (0, 60, true);
    r.go (5 * Q / 2 + 100);
    auto on = r.ons(), off = r.offs();
    CHECK (on.size() == 3 && on[0].s == 0 && on[0].note == 60 && on[0].vel == 112 && on[1].s == Q && on[1].note == 67 && on[1].vel == 84
           && on[2].s == 2 * Q && on[2].note == 60, "on: %s", list (on).c_str());
    CHECK (off.size() >= 2 && off[0].s == Q / 2 && off[0].note == 60 && off[1].s == 3 * Q / 2 && off[1].note == 67, "off: %s", list (off).c_str());
    CHECK (r.clean(), "eventi coerenti");
}

static void testTempoRamp()
{
    std::printf ("rampa di tempo: campioni esatti\n");
    Run r;
    r.row (0, "1", "", "", "50");
    const int block = 480;
    std::vector<double> blockPpq, blockDq;
    r.perBlock = [&] (Run& x, int) { x.t.bpm = std::min (160.0, 100.0 + 0.5 * (double) blockPpq.size()); blockPpq.push_back (x.ppq); blockDq.push_back (x.t.bpm / (60.0 * SR)); };
    r.key (0, 60, true);
    r.go (block * 1500, block);
    auto expected = [&] (double B) -> int64_t
    {
        for (size_t b = 0; b + 1 < blockPpq.size(); ++b)
            if (blockPpq[b + 1] - 1e-9 > B)
            {
                const double n = std::ceil ((B - blockPpq[b] - 1e-9) / blockDq[b]);
                return (int64_t) b * block + (int64_t) std::max (0.0, n);
            }
        return -1;
    };
    auto on = r.ons(), off = r.offs();
    int bad = 0, count = 0;
    for (size_t k = 0; k < on.size(); ++k)
    {
        const int64_t e = expected (0.25 * (double) k);
        if (e < 0) break;
        ++count;
        if (on[k].s != e) { if (bad < 3) std::printf ("    passo %zu: %lld invece di %lld\n", k, (long long) on[k].s, (long long) e); ++bad; }
    }
    int badOff = 0;
    for (size_t k = 0; k < off.size(); ++k)
    {
        const int64_t e = expected (0.25 * (double) k + 0.125);
        if (e < 0) break;
        if (off[k].s != e) ++badOff;
    }
    CHECK (bad == 0 && count > 150, "%d note su %d fuori posto", bad, count);
    CHECK (badOff == 0, "%d note off fuori posto", badOff);
    CHECK (r.clean(), "eventi coerenti");
}

static void testDurations()
{
    std::printf ("durata e legato\n");
    Run r;
    r.row (0, "2", "0 2 4", "", "~ ~ 25");
    r.key (0, 60, true);
    r.go (3 * Q / 2 + 10);
    auto on = r.ons(), off = r.offs();
    // passo 0 legato al passo 1: off di 60 e on di 62 allo stesso campione 12000
    CHECK (on.size() >= 3 && on[1].s == Q / 2 && on[1].note == 62 && on[2].s == Q && on[2].note == 64, "on: %s", list (on).c_str());
    CHECK (off.size() >= 3 && off[0].s == Q / 2 && off[0].note == 60 && off[1].s == Q && off[1].note == 62 && off[2].s == Q + Q / 8 && off[2].note == 64,
           "off: %s", list (off).c_str());
    CHECK (r.clean(), "eventi coerenti");
}

static void testSfasamento()
{
    std::printf ("colonne sfasate\n");
    {
        Run r;
        r.row (0, "2 2 2", "0 12", "> . . .", "50");
        r.key (0, 60, true);
        r.go (12 * Q / 2);
        auto on = r.ons();
        int bad = 0;
        const int vel[4] = { 112, 56, 56, 56 };
        for (size_t k = 0; k < on.size(); ++k)
            if (on[k].s != (int64_t) k * Q / 2 || on[k].note != (k % 2 ? 72 : 60) || on[k].vel != vel[k % 4]) ++bad;
        CHECK (on.size() == 12 && bad == 0, "3 tempi, 2 altezze, 4 accenti: %s", list (on).c_str());
    }
    {
        Run r;
        r.row (0, "2 2s", "0 5 7");
        r.key (0, 60, true);
        r.go (6 * Q);
        auto on = r.ons();
        bool ok = on.size() == 6;
        for (size_t k = 0; ok && k < on.size(); ++k) ok = on[k].s == (int64_t) k * Q && on[k].note == 60 + (int[]) { 0, 5, 7 }[k % 3];
        CHECK (ok, "le pause non consumano le altezze: %s", list (on).c_str());
    }
}

static void testRowsAlwaysRun()
{
    std::printf ("righe che girano sempre\n");
    Run r;
    r.row (0, "3", "0 1 2 3");
    r.key (Q, 60, true);   // a 1 quarto, a meta' del secondo passo (0,75 .. 1,5)
    r.go (2 * Q);
    auto on = r.ons();
    CHECK (! on.empty() && on[0].s == 3 * Q / 2 && on[0].note == 62, "prima nota al colpo successivo (36000, Re): %s", list (on).c_str());
}

// --------------------------------------------------------------- numerazione

static void testByPitch()
{
    std::printf ("numerazione per altezza\n");
    {
        Run r;
        r.row (0, "2", "", ">");
        r.row (1, "2", "", ".");
        r.key (0, 60, true);
        r.key (30000, 55, true);         // 1,25 quarti
        r.key (5 * Q + 2400, 55, false); // 5,1 quarti
        r.go (9 * Q);
        auto before = r.ons (30000, 4 * Q);
        bool ok = ! before.empty();
        for (auto& v : before) ok = ok && v.note == 60 && v.vel == 112;
        CHECK (ok, "fino alla battuta resta tutto com'era: %s", list (before).c_str());
        auto atBar = r.ons (4 * Q, 4 * Q + 1);
        CHECK (atBar.size() == 2 && ((atBar[0].note == 55 && atBar[0].vel == 112 && atBar[1].note == 60 && atBar[1].vel == 56)
                                     || (atBar[1].note == 55 && atBar[1].vel == 112 && atBar[0].note == 60 && atBar[0].vel == 56)),
               "alla battuta: 55 riga 1, 60 riga 2: %s", list (atBar).c_str());
        auto offs = r.offs (5 * Q + 2400, 5 * Q + 2401);
        auto mid = r.ons (5 * Q + 2400, 8 * Q);
        ok = ! mid.empty();
        for (auto& v : mid) ok = ok && v.note == 60 && v.vel == 56;
        CHECK (ok, "rilasciata la 55, la sua riga tace e la 60 resta in riga 2 fino alla battuta: %s", list (mid).c_str());
        auto bar2 = r.ons (8 * Q, 8 * Q + 1);
        CHECK (bar2.size() == 1 && bar2[0].note == 60 && bar2[0].vel == 112, "battuta dopo: la 60 torna in riga 1: %s", list (bar2).c_str());
        (void) offs;
        CHECK (r.clean(), "eventi coerenti");
    }
    {
        Run r;
        r.p.reassign = Reassign::now;
        r.row (0, "2", "", ">");
        r.row (1, "2", "", ".");
        r.key (0, 60, true);
        r.key (30000, 55, true);
        r.go (2 * Q);
        auto off = r.offs (30000, 30001);
        CHECK (off.size() == 1 && off[0].note == 60, "subito: la 60 della riga 1 si spegne all'arrivo della 55: %s", list (off).c_str());
        auto next = r.ons (30000, 36001);
        CHECK (next.size() == 2 && next[0].s == 36000 && next[1].s == 36000, "subito: al colpo successivo (36000) suonano 55 e 60: %s", list (next).c_str());
        CHECK (r.e.viewRowNote (0) == 55 && r.e.viewRowNote (1) == 60, "righe: %d %d", r.e.viewRowNote (0), r.e.viewRowNote (1));
        CHECK (r.clean(), "eventi coerenti");
    }
}

static void testChordSpread()
{
    std::printf ("chord playsto a mano (note non simultanee)\n");
    Run r;
    r.row (0, "2"); r.row (1, "2"); r.row (2, "2");
    r.key (5000, 67, true); r.key (5300, 64, true); r.key (5600, 60, true);   // dall'alto, entro un sedicesimo
    r.go (Q);
    auto on = r.ons (12000, 12001);
    CHECK (on.size() == 3 && r.e.viewRowNote (0) == 60 && r.e.viewRowNote (1) == 64 && r.e.viewRowNote (2) == 67,
           "le tre note partono insieme al colpo successivo, numerate dal basso: %s", list (on).c_str());
}

static void testByOrder()
{
    std::printf ("numerazione per ordine\n");
    {
        Run r;
        r.p.numbering = Numbering::byOrder;
        for (int i = 0; i < 4; ++i) r.row (i, "1");
        r.key (0, 60, true);
        r.key (1000, 64, true);
        r.key (2000, 64, false);
        r.key (3000, 67, true);   // lascio l'ultima e ne premo una nuova: prende il numero 3
        r.go (Q);
        CHECK (r.e.viewRowNote (0) == 60 && r.e.viewRowNote (1) == -1 && r.e.viewRowNote (2) == 67, "righe: %d %d %d", r.e.viewRowNote (0), r.e.viewRowNote (1), r.e.viewRowNote (2));
        auto on = r.ons (3000, Q);
        bool has67 = false; for (auto& v : on) has67 = has67 || v.note == 67;
        CHECK (has67, "la 67 plays dalla row 3");
        r.key (Q, 59, true);
        r.go (Q / 4);
        CHECK (r.e.viewRowNote (3) == 59, "anche una nota piu' grave prende il numero successivo (4): %d", r.e.viewRowNote (3));
        r.key (r.pos, 60, false); r.key (r.pos, 67, false); r.key (r.pos, 59, false);
        r.go (Q / 4);
        r.key (r.pos, 50, true);
        r.go (Q / 4);
        CHECK (r.e.viewRowNote (0) == 50 && r.e.viewRowNote (1) == -1 && r.e.viewRowNote (2) == -1, "tutte rilasciate: si riparte da 1: %d", r.e.viewRowNote (0));
        CHECK (r.clean(), "eventi coerenti");
    }
    {
        Run r;
        r.p.numbering = Numbering::byOrder;
        r.p.maxNotes = 2;
        for (int i = 0; i < 8; ++i) r.row (i, "1", "", "", "~");
        r.key (0, 60, true);
        r.key (100, 62, true);
        r.key (Q, 64, true);   // numero 3 oltre il massimo: prende la riga della 60
        r.go (2 * Q);
        CHECK (r.e.viewRowNote (0) == 64 && r.e.viewRowNote (1) == 62, "sostituzione: %d %d", r.e.viewRowNote (0), r.e.viewRowNote (1));
        auto late = r.ons (Q, 2 * Q);
        bool no60 = true; for (auto& v : late) no60 = no60 && v.note != 60;
        CHECK (no60 && ! r.sounding[60], "la 60 non plays piu' (anche se tied)");
        CHECK (r.clean(), "eventi coerenti");
    }
}

static void testLatch()
{
    std::printf ("tieni\n");
    Run r;
    r.p.latch = true;
    r.row (0, "2");
    r.row (1, "2");
    r.key (0, 60, true); r.key (10, 64, true);
    r.key (6000, 60, false); r.key (6010, 64, false);
    r.key (50000, 67, true);
    r.go (3 * Q);
    auto mid = r.ons (6010, 50000);
    bool both60 = false, both64 = false; for (auto& v : mid) { both60 |= v.note == 60; both64 |= v.note == 64; }
    CHECK (both60 && both64, "rilasciati i tasti l'chord continua");
    auto after = r.ons (50000, 3 * Q);
    bool only67 = ! after.empty(); for (auto& v : after) only67 = only67 && v.note == 67;
    CHECK (only67 && r.e.viewRowNote (0) == 67 && r.e.viewRowNote (1) == -1, "un accordo nuovo sostituisce il tenuto: %s", list (after).c_str());
    r.p.latch = false;
    r.key (r.pos + 10, 67, false);
    r.go (Q);
    CHECK (r.soundingNow() == 0 && r.e.viewHeldCount() == 0, "tieni spento e tasti rilasciati: niente note");
    CHECK (r.clean(), "eventi coerenti");
}

static void testScale()
{
    std::printf ("resta nella scala\n");
    {
        Run r;
        r.p.scaleOn = true; r.p.tonic = 0; r.p.scaleType = 0;
        r.row (0, "1", "1 6 0 -1 2");
        r.key (0, 60, true);
        r.go (5 * Q / 4);
        auto on = r.ons();
        CHECK (on.size() == 5 && on[0].note == 60 && on[1].note == 65 && on[2].note == 60 && on[3].note == 59 && on[4].note == 62, "Do maggiore: %s", list (on).c_str());
    }
    {
        Run r;
        r.p.scaleOn = true; r.p.tonic = 2; r.p.scaleType = 0;
        r.row (0, "1", "1 6");
        r.key (0, 60, true);
        r.go (Q / 2);
        auto on = r.ons();
        CHECK (on.size() == 2 && on[0].note == 61 && on[1].note == 66, "Re maggiore: %s", list (on).c_str());
    }
    CHECK (snapToScale (61, 0, 10) == 60 && snapToScale (62, 0, 10) == 63 && snapToScale (66, 0, 10) == 65, "minor pentatonic");
}

// --------------------------------------------------------------- modo ordine

static std::vector<int> orderNotes (const std::string& ord, std::vector<int> held, int steps, const std::string& pitches = "")
{
    Run r;
    r.p.mode = Mode::order;
    r.order (ord, "1", pitches);
    for (int n : held) r.key (0, n, true);
    r.go ((int64_t) steps * Q / 4);
    std::vector<int> v;
    for (auto& e : r.ons()) v.push_back (e.note);
    if (! r.clean()) v.push_back (-999);
    return v;
}

static void testOrderMode()
{
    std::printf ("modo ordine\n");
    const std::vector<int> held { 60, 71, 64, 67 };
    auto eq = [] (const std::vector<int>& a, const std::vector<int>& b) { return a == b; };
    auto str = [] (const std::vector<int>& a) { std::string s; for (int x : a) s += std::to_string (x) + " "; return s; };
    auto v = orderNotes ("1 3 2 4", held, 8);
    CHECK (eq (v, { 60, 67, 64, 71, 60, 67, 64, 71 }), "1 3 2 4: %s", str (v).c_str());
    v = orderNotes ("up", held, 5);
    CHECK (eq (v, { 60, 64, 67, 71, 60 }), "su: %s", str (v).c_str());
    v = orderNotes ("down", held, 5);
    CHECK (eq (v, { 71, 67, 64, 60, 71 }), "giù: %s", str (v).c_str());
    v = orderNotes ("up-down", held, 7);
    CHECK (eq (v, { 60, 64, 67, 71, 67, 64, 60 }), "su-giù: %s", str (v).c_str());
    v = orderNotes ("su r", held, 4);
    CHECK (eq (v, { 71, 67, 64, 60 }), "su r: %s", str (v).c_str());
    v = orderNotes ("1 2 4 r", held, 4);
    CHECK (eq (v, { 71, 64, 60, 71 }), "1 2 4 r: %s", str (v).c_str());
    v = orderNotes ("1 5", held, 4);
    CHECK (eq (v, { 60, 60, 60, 60 }), "5 con quattro note torna alla 1: %s", str (v).c_str());
    v = orderNotes ("", held, 4);
    CHECK (eq (v, { 60, 64, 67, 71 }), "ordine vuoto = su: %s", str (v).c_str());
    v = orderNotes ("up", { 60, 64 }, 4, "0 12 0");
    CHECK (eq (v, { 60, 76, 60, 64 }), "altezze sfasate sull'ordine: %s", str (v).c_str());
    {
        Run r;
        r.p.mode = Mode::order;
        r.p.maxNotes = 2;
        r.order ("up", "1");
        r.key (0, 72, true); r.key (0, 60, true); r.key (0, 64, true);
        r.go (Q);
        auto on = r.ons();
        bool ok = on.size() == 4; for (auto& e : on) ok = ok && (e.note == 60 || e.note == 64);
        CHECK (ok, "massimo 2: le due piu' gravi: %s", list (on).c_str());
    }
}

// --------------------------------------------------------------- nessuna nota appesa

static void testNoHungNotes()
{
    std::printf ("nessuna note appesa\n");
    auto setup = [] (Run& r)
    {
        for (int i = 0; i < 8; ++i) r.row (i, "3", "0 7", "", "~");
        r.order ("up", "1", "", "", "~");
        r.key (0, 60, true); r.key (0, 64, true); r.key (0, 67, true);
    };
    { Run r; setup (r); r.go (Q); r.p.mode = Mode::order; r.go (Q / 8); r.p.mode = Mode::perNote; r.go (Q / 8);
      CHECK (r.clean(), "cambio di modo: eventi coerenti"); r.p.mode = Mode::order; r.go (Q);
      r.key (r.pos, 60, false); r.key (r.pos, 64, false); r.key (r.pos, 67, false); r.go (Q);
      CHECK (r.soundingNow() == 0 && r.clean(), "cambio di modo e rilascio: %d note accese", r.soundingNow()); }
    { Run r; setup (r); r.go (Q); r.row (0, ""); r.row (1, "2"); r.go (Q / 64);
      CHECK (! r.sounding[60], "row semptyta: la sua note si spegne"); r.key (r.pos, 60, false); r.key (r.pos, 64, false); r.key (r.pos, 67, false); r.go (Q);
      CHECK (r.soundingNow() == 0 && r.clean(), "righe cambiate: %d note accese", r.soundingNow()); }
    { Run r; setup (r); r.go (Q); r.t.playing = false; r.go (512);
      auto o = r.offs (Q, Q + 1);
      CHECK (o.size() == 3, "stop del trasporto: tre note spente subito (%zu)", o.size()); }
    { Run r; setup (r); r.go (Q); r.p.run = false; r.go (Q);
      CHECK (r.soundingNow() == 0 && r.ons (Q).empty(), "Avvio spento: niente note e quelle accese si spengono"); }
    { Run r; setup (r); r.go (Q); r.ppq = 10.0; r.go (Q / 64);
      CHECK (r.offs (Q, Q + 1).size() == 3, "salto nel brano: notes spente"); }
    { Run r; setup (r); r.p.maxNotes = 3; r.go (Q); r.p.maxNotes = 1; r.go (Q / 64);
      CHECK (! r.sounding[64] && ! r.sounding[71] && ! r.sounding[74] && r.e.viewRowOut (1) == -1 && r.e.viewRowOut (2) == -1, "massimo ridotto a 1: le righe 2 e 3 tacciono"); r.go (Q);
      r.key (r.pos, 60, false); r.key (r.pos, 64, false); r.key (r.pos, 67, false); r.go (Q);
      CHECK (r.soundingNow() == 0 && r.clean(), "massimo ridotto: %d note accese", r.soundingNow()); }
    { Run r; r.p.numbering = Numbering::byOrder; r.p.maxNotes = 2; setup (r); r.go (Q);
      r.key (r.pos, 72, true); r.go (Q); r.key (r.pos, 60, false); r.key (r.pos, 64, false); r.key (r.pos, 67, false); r.key (r.pos, 72, false); r.go (Q);
      CHECK (r.soundingNow() == 0 && r.clean(), "sostituzione e rilascio: %d note accese", r.soundingNow()); }
    { Run r; for (int i = 0; i < 8; ++i) r.row (i, "1", "0", "", "~"); r.key (0, 60, true); r.key (0, 48, true); r.go (Q);
      // due righe che danno la stessa nota: si riaccende, e si spegne solo quando tacciono entrambe
      r.row (0, "1", "12"); r.go (Q); r.key (r.pos, 60, false); r.key (r.pos, 48, false); r.go (Q);
      CHECK (r.soundingNow() == 0 && r.clean(), "note in comune fra righe: %d accese", r.soundingNow()); }
}

// --------------------------------------------------------------- Avvio

static void testAvvio()
{
    std::printf ("Avvio\n");
    {
        Run r;
        r.p.run = false;
        r.row (0, "3");
        r.key (0, 60, true);
        r.go (Q);
        CHECK (r.ons().empty(), "Start spento: nessuna note");
        r.p.run = true; r.p.startQuant = StartQuant::sixteenth;
        r.go (2 * Q);
        auto on = r.ons();
        // riferimento brano: la riga resta agganciata al brano (colpi a 0, 0,75, 1,5 ...): primo colpo a 1,5 quarti
        CHECK (! on.empty() && on[0].s == 3 * Q / 2, "riferimento brano: primo colpo a 36000: %s", list (on).c_str());
    }
    {
        Run r;
        r.p.run = false;
        r.p.refStart = true;
        r.p.startQuant = StartQuant::sixteenth;
        r.row (0, "3");
        r.key (0, 60, true);
        r.go (Q + 2400);   // 1,1 quarti
        r.p.run = true;
        r.go (2 * Q);
        auto on = r.ons();
        // riferimento avvio: parte dal sedicesimo successivo (1,25 quarti = 30000), poi ogni 0,75
        CHECK (on.size() >= 2 && on[0].s == 30000 && on[1].s == 30000 + 18000, "riferimento avvio, quantizza 1/16: %s", list (on).c_str());
    }
    {
        Run r;
        r.p.run = false;
        r.p.refStart = true;
        r.p.startQuant = StartQuant::bar;
        r.row (0, "3");
        r.key (0, 60, true);
        r.go (Q + 2400);
        r.p.run = true;
        r.go (4 * Q);
        auto on = r.ons();
        CHECK (! on.empty() && on[0].s == 4 * Q, "quantizza 1 battuta: %s", list (on).c_str());
    }
    {
        Run r;   // trasporto fermo: orologio libero al tempo dell'host
        r.t.playing = false; r.t.hasPpq = false;
        r.row (0, "4");
        r.key (0, 60, true);
        r.go (2 * Q + 10);
        auto on = r.ons();
        CHECK (on.size() == 3 && on[1].s - on[0].s == Q, "trasporto fermo: suona lo stesso: %s", list (on).c_str());
    }
}

// --------------------------------------------------------------- prova di resistenza

static void testStress()
{
    std::printf ("prova di resistenza\n");
    std::mt19937 rng (1234);
    auto rnd = [&] (int a, int b) { return std::uniform_int_distribution<int> (a, b) (rng); };
    const char* times[] = { "1", "2 1 1", "3", "1t 1t 1t 2s", "1/2 1/2 1", "4 2s 2", "", "1/8", "64", "x" };
    const char* pitches[] = { "", "0 7 12", "-12 0", "5", "48 -48", "x" };
    const char* acc[] = { "", ">..", "- > -", ">" };
    const char* dur[] = { "", "~", "10 ~ 100", "1", "50" };
    int totalOn = 0, problems = 0, hung = 0;
    for (int trial = 0; trial < 40; ++trial)
    {
        Run r;
        r.p.startQuant = (StartQuant) rnd (0, 2);
        for (int i = 0; i < 8; ++i) r.row (i, times[rnd (0, 9)], pitches[rnd (0, 5)], acc[rnd (0, 3)], dur[rnd (0, 4)]);
        r.order ((const char*[]) { "up", "down", "up-down r", "1 3 2", "4 1" }[rnd (0, 4)], times[rnd (0, 5)], pitches[rnd (0, 5)], acc[rnd (0, 3)], dur[rnd (0, 4)]);
        std::vector<int> down;
        for (int step = 0; step < 300; ++step)
        {
            const int n = rnd (1, 1500);
            const int action = rnd (0, 30);
            if (action < 10) { int k = rnd (36, 84); r.key (r.pos + rnd (0, n - 1), k, true, rnd (1, 127)); down.push_back (k); }
            else if (action < 18 && ! down.empty()) { size_t i = (size_t) rnd (0, (int) down.size() - 1); r.key (r.pos + rnd (0, n - 1), down[i], false); down.erase (down.begin() + (long) i); }
            else if (action == 18) r.p.mode = (Mode) rnd (0, 1);
            else if (action == 19) r.p.numbering = (Numbering) rnd (0, 1);
            else if (action == 20) r.p.reassign = (Reassign) rnd (0, 1);
            else if (action == 21) r.p.maxNotes = rnd (1, 8);
            else if (action == 22) r.p.latch = rnd (0, 1);
            else if (action == 23) { r.p.scaleOn = rnd (0, 1); r.p.tonic = rnd (0, 11); r.p.scaleType = rnd (0, numScales - 1); }
            else if (action == 24) r.p.run = rnd (0, 3) != 0;
            else if (action == 25) r.p.refStart = rnd (0, 1);
            else if (action == 26) { r.t.playing = rnd (0, 3) != 0; }
            else if (action == 27) r.ppq += rnd (-8, 8);
            else if (action == 28) r.t.bpm = rnd (40, 300);
            else if (action == 29) r.row (rnd (0, 7), times[rnd (0, 9)], pitches[rnd (0, 5)], acc[rnd (0, 3)], dur[rnd (0, 4)]);
            else r.order ("up-down", times[rnd (0, 5)], pitches[rnd (0, 5)]);
            r.go (n, rnd (1, 1024));
        }
        // fine: tieni spento, tutti i tasti rilasciati, trasporto fermo
        r.p.latch = false;
        for (int k : down) r.key (r.pos, k, false);
        r.go (2 * Q);
        r.t.playing = false;
        r.go (Q);
        r.p.run = false;
        r.go (512);
        totalOn += (int) r.ons().size();
        if (! r.clean()) ++problems;
        if (r.soundingNow() != 0 || r.e.soundingCount() != 0) ++hung;
    }
    CHECK (problems == 0, "%d prove con eventi incoerenti", problems);
    CHECK (hung == 0, "%d prove con note appese", hung);
    CHECK (totalOn > 2000, "note suonate: %d", totalOn);
    std::printf ("  40 prove, %d note suonate\n", totalOn);
}

// =============================================================== novita' della 0.2

static std::string str (const std::vector<int>& a) { std::string s; for (int x : a) s += std::to_string (x) + " "; return s; }

// Note del modo ordine con parametri a scelta; le note tenute sono premute in quest'ordine.
static std::vector<int> orderRun (const std::string& ord, std::vector<int> held, int steps, std::function<void (Run&)> setup = {},
                                  const std::string& times = "1")
{
    Run r;
    r.p.mode = Mode::order;
    r.order (ord, times);
    if (setup) setup (r);
    for (int n : held) r.key (0, n, true);   // stesso campione: l'ordine di pressione resta quello scritto
    r.go ((int64_t) steps * Q / 4);
    std::vector<int> v;
    for (auto& e : r.ons()) v.push_back (e.note);
    if (! r.clean()) v.push_back (-999);
    return v;
}

static void testStyles()
{
    std::printf ("stili dell'ordine\n");
    const std::vector<int> four { 60, 71, 64, 67 }, five { 60, 62, 64, 65, 67 };
    auto v = orderRun ("converge", four, 5);
    CHECK (v == std::vector<int> ({ 60, 71, 64, 67, 60 }), "converge: %s", str (v).c_str());
    v = orderRun ("diverge", four, 5);
    CHECK (v == std::vector<int> ({ 67, 64, 71, 60, 67 }), "diverge: %s", str (v).c_str());
    v = orderRun ("con-div", four, 7);
    CHECK (v == std::vector<int> ({ 60, 71, 64, 67, 64, 71, 60 }), "con-div: %s", str (v).c_str());
    v = orderRun ("converge", five, 5);
    CHECK (v == std::vector<int> ({ 60, 67, 62, 65, 64 }), "converge con cinque: %s", str (v).c_str());
    v = orderRun ("diverge", five, 5);
    CHECK (v == std::vector<int> ({ 64, 65, 62, 67, 60 }), "diverge con cinque: %s", str (v).c_str());
    v = orderRun ("condiv", five, 9);
    CHECK (v == std::vector<int> ({ 60, 67, 62, 65, 64, 65, 62, 67, 60 }), "con-div con cinque: %s", str (v).c_str());
    v = orderRun ("con-div", { 60, 64 }, 4);
    CHECK (v == std::vector<int> ({ 60, 64, 60, 64 }), "con-div con due: %s", str (v).c_str());
    v = orderRun ("played", { 67, 60, 71, 64 }, 5);
    CHECK (v == std::vector<int> ({ 67, 60, 71, 64, 67 }), "come premute: %s", str (v).c_str());
    v = orderRun ("premute r", { 67, 60, 71, 64 }, 4);
    CHECK (v == std::vector<int> ({ 64, 71, 60, 67 }), "come premute al contrario: %s", str (v).c_str());
    {
        Run r;
        r.p.mode = Mode::order;
        r.order ("chord", "1", "0 12", "", "100");
        for (int n : { 60, 64, 67 }) r.key (0, n, true);
        r.go (Q);
        auto on = r.ons();
        bool ok = on.size() == 12;
        for (size_t i = 0; ok && i < on.size(); ++i)
        {
            const int step = (int) i / 3, base = (int) (on[i].s / (Q / 4));
            ok = base == step && on[i].s == (int64_t) step * Q / 4 && (on[i].note % 12 == 0 || on[i].note % 12 == 4 || on[i].note % 12 == 7)
                 && ((step % 2 == 0) == (on[i].note < 72));
        }
        CHECK (ok && r.clean(), "accordo intero a ogni passo, con le altezze: %s", list (on, 12).c_str());
        CHECK (r.e.viewOrderPosition() == Engine::allPositions, "chord: tutte le positions accese nel disegno");
    }
    v = orderRun ("1 chord", { 60, 64 }, 3);
    CHECK (v == std::vector<int> ({ 60, 60, 64, 60 }), "1 poi accordo: %s", str (v).c_str());

    // stili casuali
    auto zero = [] (Run& r) { r.p.randomness = 0.0; };
    for (const char* s : { "caso", "random-new", "random-fixed" })
    {
        v = orderRun (s, four, 8, zero);
        CHECK (v == std::vector<int> ({ 60, 64, 67, 71, 60, 64, 67, 71 }), "%s a casualità 0 = su: %s", s, str (v).c_str());
    }
    auto full = [] (Run& r) { r.p.randomness = 1.0; };
    auto a = orderRun ("caso", four, 64, full), b = orderRun ("caso", four, 64, full);
    bool onlyHeld = true;
    for (int x : a) onlyHeld = onlyHeld && (x == 60 || x == 64 || x == 67 || x == 71);
    CHECK (a == b && a.size() == 64, "caso: stesso seme, stessa sequenza");
    CHECK (onlyHeld && a != orderRun ("up", four, 64), "caso: solo note tenute, diverso da su: %s", str (std::vector<int> (a.begin(), a.begin() + 16)).c_str());
    a = orderRun ("random-new", four, 64, full);
    int repeats = 0;
    for (size_t i = 1; i < a.size(); ++i) repeats += a[i] == a[i - 1];
    CHECK (repeats == 0 && a == orderRun ("random-new", four, 64, full), "caso-nuova: mai la stessa nota di seguito (%d ripetute)", repeats);
    a = orderRun ("random-fixed", four, 32, full);
    bool periodic = a.size() == 32, perm = false;
    for (size_t i = 4; periodic && i < a.size(); ++i) periodic = a[i] == a[i - 4];
    if (a.size() >= 4) { auto f = std::vector<int> (a.begin(), a.begin() + 4); std::sort (f.begin(), f.end()); perm = f == std::vector<int> ({ 60, 64, 67, 71 }); }
    CHECK (periodic && perm && a == orderRun ("random-fixed", four, 32, full), "caso-fisso: una permutazione che poi si ripete: %s", str (a).c_str());
    {
        // a meta' casualita' caso mescola: qualche passo come su, qualche passo no
        auto h = orderRun ("caso", four, 64, [] (Run& r) { r.p.randomness = 0.5; });
        int same = 0;
        const int su[4] = { 60, 64, 67, 71 };
        for (size_t i = 0; i < h.size(); ++i) same += h[i] == su[i % 4];
        CHECK (same > 20 && same < 64, "caso al 50%%: %d passi su 64 uguali a su", same);
    }
    {
        // il generatore riparte con il trasporto e con l'Avvio
        Run r;
        r.p.mode = Mode::order;
        r.order ("caso", "1");
        for (int n : four) r.key (0, n, true);
        r.go (4 * Q);
        auto first = r.ons();
        r.t.playing = false; r.go (Q);
        r.t.playing = true; r.ppq = 0.0; const int64_t s0 = r.pos; r.go (4 * Q);
        auto second = r.ons (s0);
        bool same = first.size() == second.size() && first.size() == 16;
        for (size_t i = 0; same && i < first.size(); ++i) same = first[i].note == second[i].note;
        CHECK (same, "caso: stessa sequenza dopo stop e avvio del trasporto");
        r.p.run = false; r.go (Q);
        r.p.run = true; r.p.startQuant = StartQuant::bar; const int64_t s1 = r.pos; r.go (8 * Q);
        auto third = r.ons (s1);
        same = third.size() >= 16;
        for (size_t i = 0; same && i < 16; ++i) same = first[i].note == third[i].note;
        CHECK (same, "caso: stessa sequenza dopo l'Avvio");
    }
    {
        // lettura degli stili e dell'offset
        OrderLine ol;
        CHECK (parseOrder ("conv div con-div played chord caso random-new random-fixed", ol) && ol.size == 8
               && ol.steps[0] == orderConverge && ol.steps[7] == orderRandomFixed, "lettura degli stili");
        int off = 9;
        CHECK (parseOffset ("", off) && off == 0, "offset vuoto = 0");
        CHECK (parseOffset (" -3 ", off) && off == -3, "offset -3");
        CHECK (! parseOffset ("x", off) && off == -3, "offset sbagliato: resta il precedente");
        auto d = describeOffset ("2 5", false);
        CHECK (d.size() == 2 && d[0].ok && ! d[1].ok, "offset: un numero solo, il secondo in rosso");
    }
}

static void testOffset()
{
    std::printf ("offset\n");
    auto notesOf = [] (Run& r) { std::vector<int> v; for (auto& e : r.ons()) v.push_back (e.note); return v; };
    { Run r; r.rowOff (0, "1", "0 1 2 3", 1); r.key (0, 60, true); r.go (Q);
      CHECK (notesOf (r) == std::vector<int> ({ 61, 62, 63, 60 }), "offset 1: %s", str (notesOf (r)).c_str()); }
    { Run r; r.rowOff (0, "1", "0 1 2 3", -1); r.key (0, 60, true); r.go (Q);
      CHECK (notesOf (r) == std::vector<int> ({ 63, 60, 61, 62 }), "offset -1: %s", str (notesOf (r)).c_str()); }
    { Run r; r.rowOff (0, "2 1 1", "0 1 2", 1); r.key (0, 60, true); r.go (Q + Q / 2);
      auto on = r.ons();
      bool ok = on.size() >= 4 && on[0].s == 0 && on[0].note == 61 && on[1].s == Q / 4 && on[1].note == 62
                && on[2].s == Q / 2 && on[2].note == 60 && on[3].s == Q;
      CHECK (ok, "offset 1 su 2 1 1: tutta la riga parte dal secondo passo: %s", list (on).c_str()); }
    { auto v = orderRun ("up", { 60, 64, 67, 71 }, 4, [] (Run& r) { r.orderOff ("up", "1", 2); });
      CHECK (v == std::vector<int> ({ 67, 71, 60, 64 }), "ordine con offset 2: %s", str (v).c_str()); }
    { auto v = orderRun ("up", { 60, 64, 67 }, 4, [] (Run& r) { r.orderOff ("up", "1", 1, "0 12"); });
      CHECK (v == std::vector<int> ({ 64, 79, 60, 76 }), "offset dell'ordine: le altezze non si spostano: %s", str (v).c_str()); }
}

static void testSwing()
{
    std::printf ("swing\n");
    auto starts = [] (Run& r) { std::vector<int> v; for (auto& e : r.ons()) v.push_back ((int) e.s); return v; };
    { Run r; r.row (0, "1", "", "", "100"); r.p.swing = 1.0; r.key (0, 60, true); r.go (Q);
      CHECK (starts (r) == std::vector<int> ({ 0, 8000, 12000, 20000 }), "sedicesimi al 100%%: %s", str (starts (r)).c_str());
      CHECK (r.offs (11000, 11999).empty() && r.offs (12000, 12001).size() == 1, "the notes in levare dura fino al step dopo"); }
    { Run r; r.row (0, "2"); r.p.swing = 0.5; r.p.swingGrid = SwingGrid::eighth; r.key (0, 60, true); r.go (2 * Q);
      CHECK (starts (r) == std::vector<int> ({ 0, 14000, 24000, 38000 }), "ottavi al 50%%: %s", str (starts (r)).c_str()); }
    { Run r; r.row (0, "1"); r.p.swing = 0.5; r.p.swingGrid = SwingGrid::eighth; r.key (0, 60, true); r.go (Q);
      CHECK (starts (r) == std::vector<int> ({ 0, 6000, 14000, 18000 }), "griglia di ottavi, note di sedicesimi: %s", str (starts (r)).c_str()); }
    { Run r; r.row (0, "1", "", "", "50"); r.p.swing = 1.0; r.key (0, 60, true); r.go (Q / 2);
      auto o = r.offs();
      CHECK (o.size() == 2 && o[0].s == 3000 && o[1].s == 10000, "durata 50%% della parte che resta del passo: %s", list (o).c_str()); }
    { Run r; r.row (0, "1", "", "", "~"); r.p.swing = 1.0; r.key (0, 60, true); r.go (Q / 2);
      auto o = r.offs();
      CHECK (o.size() >= 1 && o[0].s == 8000 && r.clean(), "nota legata: resta fino al colpo ritardato: %s", list (o).c_str()); }
    { Run r; r.p.mode = Mode::order; r.order ("up", "1"); r.p.swing = 1.0; for (int n : { 60, 64 }) r.key (0, n, true); r.go (Q);
      CHECK (starts (r) == std::vector<int> ({ 0, 8000, 12000, 20000 }), "swing nel modo ordine: %s", str (starts (r)).c_str()); }
    { Run r; r.row (0, "1"); r.p.swing = 1.0; r.key (0, 60, true); r.go (6000 + 1000); r.key (r.pos, 60, false); r.go (Q);
      CHECK (r.ons().size() == 1 && r.soundingNow() == 0 && r.clean(), "rilascio prima del colpo ritardato: niente note"); }
}

static void testRestart()
{
    std::printf ("ripartenza\n");
    { Run r; r.row (0, "3"); r.key (12100, 60, true); r.go (2 * Q);
      auto on = r.ons();
      CHECK (! on.empty() && on[0].s == 18000, "girano sempre: primo colpo a 18000: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::onNote; r.row (0, "3"); r.key (12100, 60, true); r.go (3 * Q);
      auto on = r.ons();
      CHECK (on.size() >= 3 && on[0].s == 12100 && on[1].s == 30100 && on[2].s == 48100, "riparte con la nota: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::onNote; r.p.reassign = Reassign::now;
      for (int i = 0; i < 2; ++i) r.row (i, "3");
      r.key (12100, 60, true); r.key (12100 + 480, 64, true); r.go (Q);
      auto on = r.ons (0, 18000);
      CHECK (on.size() == 2 && on[0].s == 12100 && on[0].note == 60 && on[1].s == 12580 && on[1].note == 64 && r.clean(),
             "nota entro 30 ms: si unisce senza ripartire: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::onNote; r.p.reassign = Reassign::now;
      for (int i = 0; i < 2; ++i) r.row (i, "3");
      r.key (12100, 60, true); r.key (12100 + Q, 64, true); r.go (3 * Q);
      auto on = r.ons (12100 + Q, 12100 + Q + 1);
      CHECK (on.size() == 2 && r.clean(), "nota dopo la finestra: ripartono tutte le righe: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::onNote; r.p.mode = Mode::order; r.order ("up", "1");
      r.key (12100, 60, true); r.key (12100, 64, true); r.key (12100, 67, true); r.go (2 * Q);
      auto on = r.ons();
      CHECK (on.size() >= 3 && on[0].s == 12100 && on[0].note == 60 && on[1].s == 18100 && on[1].note == 64 && on[2].note == 67,
             "ordine, riparte con la nota: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::onNote; r.p.mode = Mode::order; r.order ("up", "1");
      r.key (12100, 64, true); r.key (12100 + 240, 60, true); r.go (Q);
      auto on = r.ons();
      CHECK (on.size() >= 3 && on[0].s == 12100 && on[0].note == 64 && on[1].s == 12340 && on[1].note == 60 && on[2].s == 18100 && on[2].note == 64 && r.clean(),
             "ordine, seconda nota entro 30 ms: il primo passo diventa la piu' grave: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::onNote; r.p.mode = Mode::order; r.order ("up", "1");
      r.key (12100, 60, true); r.key (12100 + 240, 64, true); r.go (Q);
      auto on = r.ons();
      CHECK (on.size() >= 2 && on[0].s == 12100 && on[0].note == 60 && on[1].s == 18100 && on[1].note == 64,
             "ordine, nota entro 30 ms sopra: la prima non si ripete: %s", list (on).c_str()); }
    { Run r; r.p.restart = Restart::everyN; r.row (0, "3"); r.key (0, 60, true); r.go (5 * Q);
      std::vector<int> v; for (auto& e : r.ons (90000, 120000)) v.push_back ((int) e.s);
      CHECK (v == std::vector<int> ({ 90000, 96000, 114000 }), "riparte ogni battuta: %s", str (v).c_str()); }
    { Run r; r.p.restart = Restart::everyN; r.p.restartEvery = 5; r.p.restartUnit = RestartUnit::sixteenths; r.row (0, "2");
      r.key (0, 60, true); r.go (Q * 5 / 2 + 10);
      std::vector<int> v; for (auto& e : r.ons()) v.push_back ((int) e.s);
      CHECK (v == std::vector<int> ({ 0, 12000, 24000, 30000, 42000, 54000, 60000 }), "riparte ogni 5 sedicesimi: %s", str (v).c_str()); }
    { Run r; r.p.restart = Restart::everyN; r.row (0, "3", "", "", "~"); r.key (0, 60, true); r.go (5 * Q);
      auto o = r.offs (95000, 97000);
      CHECK (o.size() == 1 && o[0].s == 96000 && r.ons (96000, 96001).size() == 1 && r.clean(), "la ripartenza chiude la nota legata: %s", list (o).c_str()); }
    { Run r; r.p.restart = Restart::everyN; r.p.restartEvery = 2; r.p.refStart = true; r.p.startQuant = StartQuant::none; r.p.run = false;
      r.row (0, "3"); r.key (0, 60, true); r.go (Q / 2); r.p.run = true; r.go (9 * Q);
      std::vector<int> v; for (auto& e : r.ons (Q / 2 + 7 * Q, Q / 2 + 9 * Q)) v.push_back ((int) (e.s - Q / 2));
      CHECK (v == std::vector<int> ({ 180000, 192000, 210000 }), "ogni 2 battute dall'avvio: %s", str (v).c_str()); }
}

static void testRepetitions()
{
    std::printf ("ripetizioni\n");
    { Run r; r.row (0, "1 1 2s"); r.p.repetitions = 1; r.key (0, 60, true); r.go (4 * Q);
      auto on = r.ons();
      CHECK (on.size() == 2 && on[0].s == 0 && on[1].s == 6000 && r.soundingNow() == 0, "per nota, 1 ripetizione: %s", list (on).c_str());
      r.key (r.pos, 60, false); r.go (Q); const int64_t s0 = r.pos; r.key (s0 + 100, 60, true); r.go (4 * Q);
      CHECK (r.ons (s0).size() == 2, "nota nuova dopo il silenzio: si ricomincia (%zu)", r.ons (s0).size()); }
    { Run r; r.row (0, "1 1 2s"); r.p.repetitions = 2; r.key (0, 60, true); r.go (4 * Q);
      CHECK (r.ons().size() == 4, "per nota, 2 ripetizioni: %zu", r.ons().size()); }
    { Run r; r.p.mode = Mode::order; r.order ("up", "1"); r.p.repetitions = 1; for (int n : { 60, 64, 67 }) r.key (0, n, true); r.go (4 * Q);
      auto on = r.ons(); auto o = r.offs();
      CHECK (on.size() == 3 && on[2].s == 12000 && on[2].note == 67, "ordine, 1 ripetizione = una pennata: %s", list (on).c_str());
      CHECK (! o.empty() && o.back().s == 12000 + 4800 && r.soundingNow() == 0, "la pennata finisce esatta a 16800: %s", list (o).c_str()); }
    { Run r; r.p.mode = Mode::order; r.order ("up", "1"); r.p.repetitions = 2; for (int n : { 60, 64, 67 }) r.key (0, n, true); r.go (4 * Q);
      CHECK (r.ons().size() == 6, "ordine, 2 ripetizioni: %zu", r.ons().size()); }
    { Run r; r.p.mode = Mode::order; r.order ("up", "1s 1"); r.p.repetitions = 1; for (int n : { 60, 64 }) r.key (0, n, true); r.go (2 * Q);
      auto on = r.ons();
      CHECK (on.size() == 2 && on[0].s == 6000 && on[1].s == 18000, "le pause non contano nell'ordine: %s", list (on).c_str()); }
    { Run r; r.p.mode = Mode::order; r.order ("up", "1"); r.p.repetitions = 1; r.p.restart = Restart::everyN;
      for (int n : { 60, 64, 67 }) r.key (0, n, true);
      r.go (12 * Q);
      bool ok = true;
      for (int b = 0; b < 3; ++b) ok = ok && r.ons ((int64_t) b * 4 * Q, (int64_t) (b + 1) * 4 * Q).size() == 3;
      CHECK (ok, "una pennata per battuta con riparte ogni battuta"); }
    { Run r; r.p.mode = Mode::order; r.order ("chord", "4"); r.p.repetitions = 1; r.p.restart = Restart::onNote;
      for (int n : { 60, 64, 67 }) r.key (100, n, true);
      r.go (2 * Q);
      for (int n : { 60, 64, 67 }) r.key (r.pos, n, false);
      for (int n : { 62, 65, 69 }) r.key (r.pos + 5000, n, true);
      const int64_t s0 = r.pos; r.go (4 * Q);
      CHECK (r.ons (0, s0).size() == 3 && r.ons (s0).size() == 3 && r.ons (s0)[0].s == s0 + 5000, "chord una volta at each note nuova");
      CHECK (r.soundingNow() == 0 && r.clean(), "chord: niente resta acceso"); }
    { Run r; r.row (0, "1", "", "", "~"); r.p.repetitions = 1; r.key (0, 60, true); r.go (Q);
      auto o = r.offs();
      CHECK (r.ons().size() == 1 && o.size() == 1 && o[0].s == 6000 && r.soundingNow() == 0, "nota legata all'ultima ripetizione: finisce al passo dopo: %s", list (o).c_str()); }
    { Run r; r.p.numbering = Numbering::byOrder; r.row (0, "4"); r.row (1, "4"); r.p.repetitions = 1;
      r.key (0, 60, true); r.go (2 * Q); r.key (r.pos, 64, true); r.go (4 * Q);
      CHECK (r.ons().size() == 2, "una riga che riceve la nota conta i suoi giri da li': %s", list (r.ons()).c_str()); }
}

static void testTransposition()
{
    std::printf ("trasposizione at each cycle\n");
    auto v = orderRun ("up", { 60, 64 }, 8, [] (Run& r) { r.p.transpSteps = 2; r.p.transpDist = 12; });
    CHECK (v == std::vector<int> ({ 60, 64, 72, 76, 84, 88, 60, 64 }), "2 passi di +12: %s", str (v).c_str());
    v = orderRun ("up", { 60, 64 }, 6, [] (Run& r) { r.p.transpSteps = 1; r.p.transpDist = -12; });
    CHECK (v == std::vector<int> ({ 60, 64, 48, 52, 60, 64 }), "in discesa: %s", str (v).c_str());
    v = orderRun ("up", { 60, 64 }, 6, [] (Run& r) { r.p.transpSteps = 1; r.p.transpDist = 2; r.p.scaleOn = true; });
    CHECK (v == std::vector<int> ({ 60, 64, 64, 67, 60, 64 }), "due gradi di Do maggiore: %s", str (v).c_str());
    v = orderRun ("up", { 60, 64 }, 6, [] (Run& r) { r.p.transpSteps = 1; r.p.transpDist = -1; r.p.scaleOn = true; r.p.scaleType = 9; });
    CHECK (v == std::vector<int> ({ 60, 64, 57, 62, 60, 64 }), "un grado sotto, pentatonica maggiore: %s", str (v).c_str());
    { Run r; r.row (0, "1 1"); r.p.transpSteps = 1; r.p.transpDist = 7; r.key (0, 60, true); r.go (6 * Q / 4);
      std::vector<int> n; for (auto& e : r.ons()) n.push_back (e.note);
      CHECK (n == std::vector<int> ({ 60, 60, 67, 67, 60, 60 }), "per nota, giro = colonna tempi: %s", str (n).c_str()); }
    { Run r; r.row (0, "1"); r.p.transpSteps = 3; r.p.transpDist = 24; r.key (0, 100, true); r.go (Q);
      std::vector<int> n; for (auto& e : r.ons()) n.push_back (e.note);
      CHECK (n == std::vector<int> ({ 100, 124 }) && r.clean(), "oltre 127: il passo tace: %s", str (n).c_str()); }
    CHECK (shiftDegrees (60, 7, 0, 0) == 72 && shiftDegrees (60, -1, 0, 0) == 59 && shiftDegrees (64, 3, 0, 0) == 69, "gradi della scala");
}

static void testVelocityRamp()
{
    std::printf ("velocity verso un valore\n");
    auto vels = [] (const std::vector<Ev>& on) { std::vector<int> v; for (auto& e : on) v.push_back (e.vel); return v; };
    { Run r; r.row (0, "1"); r.p.velTime16 = 4.0; r.p.velTarget = 1; r.key (0, 60, true); r.go (6 * Q / 4);
      CHECK (vels (r.ons()) == std::vector<int> ({ 84, 63, 43, 22, 1, 1 }), "da 84 a 1 in 4/16: %s", str (vels (r.ons())).c_str()); }
    { Run r; r.row (0, "1", "", ">"); r.p.velTime16 = 4.0; r.p.velTarget = 1; r.key (0, 60, true); r.go (5 * Q / 4);
      CHECK (vels (r.ons()) == std::vector<int> ({ 112, 84, 57, 29, 1 }), "accento forte in proporzione: %s", str (vels (r.ons())).c_str()); }
    { Run r; r.row (0, "1", "", "-."); r.p.velTime16 = 2.0; r.p.velTarget = 127; r.key (0, 60, true); r.go (4 * Q / 4);
      CHECK (vels (r.ons()) == std::vector<int> ({ 84, 70, 127, 85 }), "verso 127, con gli accenti: %s", str (vels (r.ons())).c_str()); }
    { Run r; r.row (0, "4"); r.p.velTime16 = 16.0; r.p.velTarget = 1; r.p.restart = Restart::everyN; r.key (0, 60, true); r.go (9 * Q);
      auto v = vels (r.ons());
      CHECK (v.size() == 9 && v[4] == 1 && v[8] == 1, "senza ripartire: resta al valore d'arrivo: %s", str (v).c_str()); }
    { Run r; r.row (0, "4"); r.p.velTime16 = 16.0; r.p.velTarget = 1; r.p.restart = Restart::everyN; r.p.velRestart = true; r.key (0, 60, true); r.go (9 * Q);
      auto v = vels (r.ons());
      CHECK (v.size() == 9 && v[4] == 84 && v[8] == 84 && v[2] == 43, "riparte con il pattern: %s", str (v).c_str()); }
    { Run r; r.row (0, "4"); r.p.velTime16 = 8.0; r.p.velTarget = 1; r.key (0, 60, true); r.go (3 * Q); r.key (r.pos, 60, false); r.go (Q);
      r.key (r.pos, 60, true); const int64_t s0 = r.pos; r.go (Q + 10);
      auto v = vels (r.ons (s0));
      CHECK (! v.empty() && v[0] == 84, "dopo il silenzio riparte: %s", str (v).c_str()); }
}

static void testNoHungNew()
{
    std::printf ("nessuna note appesa with le novita'\n");
    std::mt19937 g (2026);
    auto rnd = [&] (int a, int b) { return std::uniform_int_distribution<int> (a, b) (g); };
    const char* orders[] = { "chord", "caso", "caso-nuova 1", "caso-fisso r", "con-div", "played chord", "diverge 2" };
    const char* times[] = { "1", "1 2s 1t", "3", "1/2 1/2 1", "2t" };
    const char* durs[] = { "~", "100", "50 ~", "10", "~ ~ 80" };
    int problems = 0, hung = 0, total = 0;
    for (int trial = 0; trial < 40; ++trial)
    {
        Run r;
        r.p.mode = trial % 2 ? Mode::order : Mode::perNote;
        for (int i = 0; i < 8; ++i) r.rowOff (i, times[rnd (0, 4)], "0 7 -5", rnd (-3, 3), ">.-", durs[rnd (0, 4)]);
        r.orderOff (orders[rnd (0, 6)], times[rnd (0, 4)], rnd (-2, 2), "0 12", durs[rnd (0, 4)]);
        std::vector<int> down;
        for (int k = 0; k < 120; ++k)
        {
            const int what = rnd (0, 20);
            if (what < 6) { const int nt = rnd (48, 84); r.key (r.pos + rnd (0, 400), nt, true); down.push_back (nt); }
            else if (what < 11 && ! down.empty()) { const size_t i = (size_t) rnd (0, (int) down.size() - 1); r.key (r.pos + rnd (0, 400), down[i], false); down.erase (down.begin() + (long) i); }
            else if (what == 11) r.p.restart = (Restart) rnd (0, 2);
            else if (what == 12) { r.p.swing = rnd (0, 100) / 100.0; r.p.swingGrid = (SwingGrid) rnd (0, 1); }
            else if (what == 13) r.p.repetitions = rnd (0, 3);
            else if (what == 14) { r.p.transpSteps = rnd (0, 3); r.p.transpDist = rnd (-12, 12); r.p.scaleOn = rnd (0, 1) == 1; }
            else if (what == 15) { r.p.velTime16 = rnd (0, 16); r.p.velTarget = rnd (1, 127); r.p.velRestart = rnd (0, 1) == 1; }
            else if (what == 16) r.p.randomness = rnd (0, 100) / 100.0;
            else if (what == 17) r.p.mode = (Mode) rnd (0, 1);
            else if (what == 18) { r.p.restartEvery = rnd (1, 6); r.p.restartUnit = (RestartUnit) rnd (0, 1); }
            else if (what == 19) r.p.latch = ! r.p.latch;
            else r.orderOff (orders[rnd (0, 6)], times[rnd (0, 4)], rnd (-2, 2), "0 12", durs[rnd (0, 4)]);
            r.go (rnd (200, 9000), rnd (1, 1024));
        }
        r.p.latch = false;
        for (int k : down) r.key (r.pos, k, false);
        r.go (2 * Q);
        // tutti i tasti rilasciati, trasporto ancora in moto: niente deve restare acceso
        if (r.soundingNow() != 0 || r.e.soundingCount() != 0) ++hung;
        r.t.playing = false; r.go (Q);
        total += (int) r.ons().size();
        if (! r.clean()) ++problems;
        if (r.soundingNow() != 0 || r.e.soundingCount() != 0) ++hung;
    }
    CHECK (problems == 0, "%d prove con eventi incoerenti", problems);
    CHECK (hung == 0, "%d prove con note appese", hung);
    CHECK (total > 2000, "note suonate: %d", total);
    std::printf ("  40 prove, %d note suonate\n", total);
    {
        // tasti rilasciati: dopo l'ultima nota niente resta acceso, anche con legature, swing e accordi
        int still = 0;
        for (int trial = 0; trial < 20; ++trial)
        {
            Run r;
            r.p.mode = trial % 2 ? Mode::order : Mode::perNote;
            r.p.swing = 1.0; r.p.restart = (Restart) (trial % 3); r.p.repetitions = trial % 3;
            for (int i = 0; i < 8; ++i) r.rowOff (i, "1 3", "0 12", trial % 4, "", "~");
            r.orderOff (trial % 4 == 0 ? "chord" : "random-new", "1 3", 1, "0 12", "~");
            for (int n : { 60, 63, 67, 70 }) r.key (rnd (0, 3000), n, true);
            r.go (rnd (Q, 6 * Q));
            for (int n : { 60, 63, 67, 70 }) r.key (r.pos + rnd (0, 3000), n, false);
            r.go (Q);
            still += r.soundingNow() + r.e.soundingCount() + (r.clean() ? 0 : 1000);
        }
        CHECK (still == 0, "tasti rilasciati: %d note ancora accese", still);
    }
}

int main()
{
    testParsing();
    testBasic();
    testTempoRamp();
    testDurations();
    testSfasamento();
    testRowsAlwaysRun();
    testByPitch();
    testChordSpread();
    testByOrder();
    testLatch();
    testScale();
    testOrderMode();
    testNoHungNotes();
    testAvvio();
    testStress();
    testStyles();
    testOffset();
    testSwing();
    testRestart();
    testRepetitions();
    testTransposition();
    testVelocityRamp();
    testNoHungNew();
    std::printf ("\n%d controlli, %d falliti\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
