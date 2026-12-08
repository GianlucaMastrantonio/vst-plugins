#include "Presets.h"

#include <algorithm>
#include <cmath>

using namespace frammenti;

namespace frammentipresets
{
namespace
{
    enum class Portion { tail, front, head, centre, whole };   // dove sta la porzione da ripetere

    struct Mode
    {
        LoopMode loop = LoopMode::none;
        Portion portion = Portion::tail;
        double portionValue = 0.25;     // tail e front: frazione dello slice in fondo o in testa; head e centre: ms
        bool snapPortion = true;        // aggancio dei bordi della porzione allo zero
        double dur16 = 4.0;             // durata della ripetizione (a colpo)
        double fadeMs = 10.0;           // dissolvenza al giro
        Retrigger retrigger = Retrigger::cut;
        EndMode end = EndMode::oneShot;
        double attackMs = 2.0, releaseMs = 30.0;
        bool keepVoice = false;
        // in giro da uno slice all'altro (riga 0, 1, 2, ...)
        std::vector<double> semis { 0.0 };
        std::vector<int> reverse { 0 };
        std::vector<double> gainDb { 0.0 };
    };

    enum class Division { none, equal8, equal16, attacks, attacksDense };

    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        Mode mode;
        Division division = Division::none;
    };

    Mode mode() { return {}; }

    Mode with (Mode m, LoopMode loop, Portion p, double value, double dur16, double fadeMs)
    {
        m.loop = loop; m.portion = p; m.portionValue = value; m.dur16 = dur16; m.fadeMs = fadeMs;
        return m;
    }

    const char* const gBase = "Basic";
    const char* const gStutter = "Stutters";
    const char* const gMicro = "Micro loops";
    const char* const gPulse = "Pulses";
    const char* const gReverse = "Reverse";
    const char* const gPitch = "Pitches";
    const char* const gDivide = "New split (rewrites the slices)";

    std::vector<Preset> makePresets()
    {
        std::vector<Preset> v;
        auto add = [&] (const char* g, const char* n, const char* d, Mode m) { v.push_back ({ g, n, d, m, Division::none }); };

        // ------------------------------------------------------------------ Base
        add (gBase, "Initial", "starting values of every slice: plays once, no repeat", mode());
        {
            Mode m; m.attackMs = 0.0; m.releaseMs = 10.0; m.gainDb = { 0.0, -14.0, -7.0, -14.0 };
            add (gBase, "Accented hits", "dry hits, one slice strong and the others weaker in rotation", m);
        }
        {
            Mode m; m.attackMs = 25.0; m.releaseMs = 250.0; m.retrigger = Retrigger::overlap;
            add (gBase, "Soft hits", "gentle attack and long tail, retriggers overlap", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::tail, 0.25, 4.0, 20.0);
            m.end = EndMode::followNote; m.releaseMs = 150.0;
            add (gBase, "Held with the note", "the last quarter of the slice repeats while you hold the key", m);
        }
        {
            Mode m = with (mode(), LoopMode::pingpong, Portion::tail, 0.4, 8.0, 30.0);
            m.releaseMs = 400.0; m.gainDb = { -4.5 };
            add (gBase, "Swinging tail", "the tail goes back and forth for half a bar and fades out slowly", m);
        }

        // ------------------------------------------------------------- Balbettii
        {
            Mode m = with (mode(), LoopMode::forward, Portion::head, 60.0, 2.0, 3.0);
            m.releaseMs = 20.0;
            add (gStutter, "60 ms stutter", "the first 60 ms repeat for two sixteenths", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::head, 30.0, 4.0, 2.0);
            m.attackMs = 0.0; m.releaseMs = 10.0; m.gainDb = { -2.5 };
            add (gStutter, "Machine gun", "the first 30 ms repeated densely for a beat", m);
        }
        {
            Mode m = with (mode(), LoopMode::pingpong, Portion::head, 90.0, 3.0, 5.0);
            m.releaseMs = 25.0;
            add (gStutter, "Ping-pong stutter", "the attack goes back and forth for three sixteenths", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::head, 45.0, 2.0, 3.0);
            m.releaseMs = 20.0; m.semis = { 0.0, 2.0, 4.0, 7.0, 9.0, 12.0 };
            add (gStutter, "Rising stutter", "short stutter, each slice one step higher", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::head, 70.0, 4.0, 3.0);
            m.end = EndMode::followNote; m.releaseMs = 60.0;
            add (gStutter, "Stutter with the note", "the attack repeats while you hold the key", m);
        }

        // ------------------------------------------------------------ Loop micro
        {
            Mode m = with (mode(), LoopMode::forward, Portion::centre, 8.0, 4.0, 1.0);
            m.snapPortion = false; m.releaseMs = 20.0; m.gainDb = { -2.0 };
            add (gMicro, "8 ms tone", "8 ms in the middle of the slice repeated: a low buzzing tone", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::centre, 3.0, 2.0, 0.5);
            m.snapPortion = false; m.releaseMs = 15.0; m.gainDb = { -3.0 };
            add (gMicro, "3 ms buzz", "3 ms repeated for two sixteenths: a high digital buzz", m);
        }
        {
            Mode m = with (mode(), LoopMode::pingpong, Portion::centre, 15.0, 6.0, 2.0);
            m.snapPortion = false; m.releaseMs = 40.0; m.gainDb = { -3.0 };
            add (gMicro, "Ping-pong grain", "15 ms back and forth: a still, grainy grain", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::centre, 5.0, 4.0, 1.0);
            m.snapPortion = false; m.end = EndMode::followNote; m.releaseMs = 80.0;
            add (gMicro, "Micro loop with the note", "5 ms repeated while you hold the key: a sustained tone", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::centre, 2.0, 1.0, 0.3);
            m.snapPortion = false; m.releaseMs = 8.0; m.semis = { 12.0 };
            add (gMicro, "Glass", "2 ms an octave up, for a sixteenth: a pitched click", m);
        }

        // ------------------------------------------------------------ Pulsazioni
        {
            Mode m = with (mode(), LoopMode::forward, Portion::head, 25.0, 0.25, 1.0);
            m.attackMs = 0.0; m.releaseMs = 3.0;
            add (gPulse, "Short pulses", "only the attack, just over 50 ms: short precise hits", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::head, 10.0, 0.5, 0.5);
            m.attackMs = 0.0; m.releaseMs = 2.0; m.gainDb = { 0.0, -6.0 };
            add (gPulse, "Dots", "10 ms of attack for half a sixteenth, strong and weak in rotation", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::whole, 0.0, 4.0, 5.0);
            m.releaseMs = 20.0; m.gainDb = { -2.5 };
            add (gPulse, "Repeated slice", "the whole slice repeats for a beat: it pulses at its own length", m);
        }
        {
            Mode m = with (mode(), LoopMode::pingpong, Portion::whole, 0.0, 8.0, 10.0);
            m.releaseMs = 60.0; m.gainDb = { -4.5 };
            add (gPulse, "Ping-pong beat", "the whole slice back and forth for half a bar", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::tail, 0.5, 8.0, 20.0);
            m.attackMs = 0.0; m.releaseMs = 600.0; m.retrigger = Retrigger::overlap; m.gainDb = { -5.0, -8.0 };
            add (gPulse, "Overlapping hits", "every hit repeats its second half for half a bar: the hits add up", m);
        }

        // ---------------------------------------------------------- Al contrario
        {
            Mode m; m.reverse = { 1 };
            add (gReverse, "All reversed", "every slice plays from end to start", m);
        }
        {
            Mode m; m.reverse = { 0, 1 }; m.attackMs = 0.0; m.releaseMs = 15.0;
            add (gReverse, "Every other one", "one slice forward and one reversed, in rotation", m);
        }
        {
            Mode m; m.reverse = { 1 }; m.attackMs = 150.0; m.releaseMs = 5.0;
            add (gReverse, "Suck-back", "reversed with a slow attack, ends abruptly", m);
        }
        {
            Mode m = with (mode(), LoopMode::pingpong, Portion::front, 0.3, 4.0, 15.0);
            m.reverse = { 1 }; m.releaseMs = 120.0; m.gainDb = { -3.0 };
            add (gReverse, "Reverse loop", "reversed to the end, then the last part swings back and forth for a beat", m);
        }
        {
            Mode m = with (mode(), LoopMode::forward, Portion::front, 0.2, 4.0, 20.0);
            m.reverse = { 1 }; m.end = EndMode::followNote; m.releaseMs = 200.0;
            add (gReverse, "Reverse with the note", "reversed to the end, then the last part repeats while you hold the key", m);
        }

        // ---------------------------------------------------------------- Altezze
        {
            Mode m; m.semis = { 0.0, 12.0, -12.0, 0.0 }; m.releaseMs = 40.0;
            add (gPitch, "Alternating octaves", "one slice normal, one an octave up, one down, in rotation", m);
        }
        {
            Mode m; m.semis = { 0.0, 7.0, 12.0, 19.0 }; m.releaseMs = 40.0;
            add (gPitch, "Rising fifths", "transposition 0, 7, 12 and 19 semitones in rotation (like tape)", m);
        }
        {
            Mode m; m.semis = { 0.0, 3.0, 7.0, 10.0 }; m.keepVoice = true; m.releaseMs = 40.0;
            add (gPitch, "Minor chord", "0, 3, 7 and 10 semitones in rotation, with the voice kept", m);
        }
        {
            Mode m; m.semis = { -12.0 }; m.attackMs = 5.0; m.releaseMs = 120.0;
            add (gPitch, "Slow tape", "an octave down and twice as slow, like slowed-down tape", m);
        }
        {
            Mode m; m.semis = { -5.0 }; m.keepVoice = true; m.releaseMs = 40.0;
            add (gPitch, "Lower voice", "five semitones down with the voice kept: the length does not change", m);
        }

        // ------------------------------------------------------- Nuova divisione
        v.push_back ({ gDivide, "Split into 8 parts", "8 equal slices over the whole sound, from C3 up", mode(), Division::equal8 });
        v.push_back ({ gDivide, "Split into 16 parts", "16 equal slices over the whole sound, from C3 up", mode(), Division::equal16 });
        v.push_back ({ gDivide, "Split at the attacks", "one slice per attack, like \"propose slices\" at 50%", mode(), Division::attacks });
        v.push_back ({ gDivide, "Dense attacks", "as above with sensitivity at 85%: shorter slices", mode(), Division::attacksDense });
        return v;
    }

    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p = makePresets();
        return p;
    }

    bool valid (int i) { return i >= 0 && i < (int) presets().size(); }

    template <typename T> T cycle (const std::vector<T>& v, size_t row) { return v.empty() ? T() : v[row % v.size()]; }

    // Modo di suonare su uno slice: tiene uid, tasto, inizio e fine.
    SliceDef shape (const SliceDef& src, const Mode& m, size_t row, const Snap& snap)
    {
        SliceDef d;
        d.uid = src.uid; d.key = src.key; d.startMs = src.startMs; d.endMs = src.endMs;
        const double len = std::max (0.0, d.endMs - d.startMs);
        auto sn = [&] (double ms) { return m.snapPortion && snap ? snap (ms) : ms; };
        switch (m.portion)
        {
            case Portion::tail:
                d.loopStartMs = sn (d.startMs + (1.0 - m.portionValue) * len);
                d.loopEndMs = d.endMs;
                break;
            case Portion::front:
                d.loopStartMs = d.startMs;
                d.loopEndMs = sn (d.startMs + m.portionValue * len);
                break;
            case Portion::head:
                d.loopStartMs = d.startMs;
                d.loopEndMs = sn (std::min (d.endMs, d.startMs + m.portionValue));
                break;
            case Portion::centre:
            {
                const double c = d.startMs + 0.5 * len, half = 0.5 * std::min (m.portionValue, len);
                d.loopStartMs = sn (c - half);
                d.loopEndMs = sn (c + half);
                break;
            }
            case Portion::whole:
                d.loopStartMs = d.startMs;
                d.loopEndMs = d.endMs;
                break;
        }
        d.loopStartMs = std::max (d.startMs, std::min (d.endMs, d.loopStartMs));
        d.loopEndMs = std::max (d.loopStartMs, std::min (d.endMs, d.loopEndMs));
        if (d.loopEndMs - d.loopStartMs < 1.0)   // agganciata troppo stretta: come lo slice nuovo
        {
            d.loopStartMs = snap ? snap (d.startMs + 0.75 * len) : d.startMs + 0.75 * len;
            d.loopEndMs = d.endMs;
            if (m.portion == Portion::centre || m.portion == Portion::head)
            {
                d.loopStartMs = d.startMs + std::max (0.0, 0.5 * len - 0.5 * m.portionValue);
                d.loopEndMs = std::min (d.endMs, d.loopStartMs + m.portionValue);
            }
        }
        d.loopMode = m.loop;
        d.loopDur16 = m.dur16;
        d.loopFadeMs = m.fadeMs;
        d.retrigger = m.retrigger;
        d.endMode = m.end;
        d.attackMs = m.attackMs;
        d.releaseMs = m.releaseMs;
        d.keepVoice = m.keepVoice;
        d.semis = cycle (m.semis, row);
        d.reverse = cycle (m.reverse, row) != 0;
        d.gainDb = cycle (m.gainDb, row);
        return d;
    }

    // Slice nuovo con i valori di partenza (come "aggiungi" e "proponi slice").
    SliceDef fresh (int key, double startMs, double endMs, const Snap& snap)
    {
        SliceDef s;
        s.key = key;
        s.startMs = startMs;
        s.endMs = endMs;
        s.loopStartMs = snap ? snap (s.startMs + 0.75 * (s.endMs - s.startMs)) : s.startMs + 0.75 * (s.endMs - s.startMs);
        s.loopEndMs = s.endMs;
        return s;
    }
}

int numPresets() { return (int) presets().size(); }
juce::String presetName (int i) { return valid (i) ? juce::String::fromUTF8 (presets()[(size_t) i].name) : juce::String(); }
juce::String presetGroup (int i) { return valid (i) ? juce::String::fromUTF8 (presets()[(size_t) i].group) : juce::String(); }
juce::String presetDescription (int i) { return valid (i) ? juce::String::fromUTF8 (presets()[(size_t) i].description) : juce::String(); }
bool rewritesSlices (int i) { return valid (i) && presets()[(size_t) i].division != Division::none; }

int presetIndex (const juce::String& name)
{
    for (int i = 0; i < numPresets(); ++i)
        if (presetName (i) == name) return i;
    // Nomi italiani dei preset fino al 7/12/2026: un progetto salvato prima mostra il nome inglese.
    static const char* legacy[][2] = {
        { "Base", "Basic" },
        { "Balbettii", "Stutters" },
        { "Loop micro", "Micro loops" },
        { "Pulsazioni", "Pulses" },
        { "Al contrario", "Reverse" },
        { "Altezze", "Pitches" },
        { "Nuova divisione (riscrive gli slice)", "New split (rewrites the slices)" },
        { "Iniziale", "Initial" },
        { "Colpi con accenti", "Accented hits" },
        { "Colpi morbidi", "Soft hits" },
        { "Tenuto con la nota", "Held with the note" },
        { "Coda che dondola", "Swinging tail" },
        { "Mitragliatrice", "Machine gun" },
        { "Balbettio avanti-indietro", "Ping-pong stutter" },
        { "Balbettio che sale", "Rising stutter" },
        { "Balbettio con la nota", "Stutter with the note" },
        { "Tono di 8 ms", "8 ms tone" },
        { "Ronzio di 3 ms", "3 ms buzz" },
        { "Granello avanti-indietro", "Ping-pong grain" },
        { "Micro loop con la nota", "Micro loop with the note" },
        { "Vetro", "Glass" },
        { "Impulsi corti", "Short pulses" },
        { "Puntini", "Dots" },
        { "Slice ripetuto", "Repeated slice" },
        { "Battito avanti-indietro", "Ping-pong beat" },
        { "Colpi sovrapposti", "Overlapping hits" },
        { "Tutto al contrario", "All reversed" },
        { "Uno sì uno no", "Every other one" },
        { "Risucchio", "Suck-back" },
        { "Al contrario in giro", "Reverse loop" },
        { "Al contrario con la nota", "Reverse with the note" },
        { "Ottave alterne", "Alternating octaves" },
        { "Quinte che salgono", "Rising fifths" },
        { "Accordo minore", "Minor chord" },
        { "Nastro lento", "Slow tape" },
        { "Voce più in basso", "Lower voice" },
        { "Dividi in 8 parti", "Split into 8 parts" },
        { "Dividi agli attacchi", "Split at the attacks" },
        { "Attacchi fitti", "Dense attacks" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

std::vector<SliceDef> applyMode (int index, const std::vector<SliceDef>& defs, const Snap& snap)
{
    if (! valid (index) || rewritesSlices (index)) return defs;
    const auto& m = presets()[(size_t) index].mode;
    std::vector<SliceDef> out;
    out.reserve (defs.size());
    for (size_t r = 0; r < defs.size(); ++r) out.push_back (shape (defs[r], m, r, snap));
    return out;
}

std::vector<SliceDef> divide (int index, const SampleData& sample, const Snap& snap)
{
    std::vector<SliceDef> out;
    if (! valid (index) || sample.length() <= 0) return out;
    const auto div = presets()[(size_t) index].division;
    const double len = sample.lengthMs();
    if (div == Division::equal8 || div == Division::equal16)
    {
        const int n = div == Division::equal8 ? 8 : 16;
        std::vector<double> edge ((size_t) n + 1);
        edge[0] = 0.0;
        edge[(size_t) n] = len;
        for (int k = 1; k < n; ++k) edge[(size_t) k] = snap ? snap (len * k / n) : len * k / n;
        for (int k = 0; k < n; ++k)
            if (edge[(size_t) k + 1] - edge[(size_t) k] >= minSliceMs)
                out.push_back (fresh (60 + (int) out.size(), edge[(size_t) k], edge[(size_t) k + 1], snap));
    }
    else if (div == Division::attacks || div == Division::attacksDense)
    {
        const auto pr = proposeSlices (sample, div == Division::attacks ? 0.5 : 0.85);
        for (const auto& p : pr)
        {
            const int key = 60 + (int) out.size();
            if ((int) out.size() >= maxSlices || key > 127) break;
            out.push_back (fresh (key, 1000.0 * (double) p.start / sample.sampleRate, 1000.0 * (double) p.end / sample.sampleRate, snap));
        }
    }
    return out;
}

void fillPresetBox (juce::ComboBox& box)
{
    box.clear (juce::dontSendNotification);
    juce::String group;
    for (int i = 0; i < numPresets(); ++i)
    {
        const auto g = presetGroup (i);
        if (g != group)
        {
            if (group.isNotEmpty())
                box.addSeparator();
            box.addSectionHeading (g);
            group = g;
        }
        box.addItem (presetName (i), i + 1);
    }
    box.setTextWhenNothingSelected (juce::String::fromUTF8 ("choose a preset"));
}

} // namespace frammentipresets
