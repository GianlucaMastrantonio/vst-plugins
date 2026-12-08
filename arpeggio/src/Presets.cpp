#include "Presets.h"

#include <map>
#include <vector>

namespace arpeggio
{

namespace
{
    // Una riga di testo: tempi, altezze, accenti, durata, offset.
    struct R { const char* times; const char* pitches; const char* accents; const char* durations; const char* offset; };
    struct V { const char* id; float value; };

    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int mode;                    // 0 per nota, 1 ordine
        std::vector<R> rows;         // righe del modo per nota (le altre restano quelle di partenza)
        const char* order;           // riga dell'ordine: ordine (nullptr = quella di partenza)
        R orderRow;                  // riga dell'ordine: le altre colonne
        std::vector<V> values;       // controlli del giro diversi dai valori di partenza
    };

    const R noRow { "", "", "", "", "" };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo. Le distanze della
    // trasposizione sono in semitoni (con Resta nella scala acceso diventano gradi).
    const Preset presets[] = {
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the eight starting rows: a polyrhythm you can hear with any chord",
          0, {}, nullptr, noRow, {} },
        { "Basic", "Rising sixteenths", "the held notes from lowest to highest, in sixteenths, accent on the beat",
          1, {}, "up", R { "1", "0", "> . . .", "70", "0" }, {} },
        { "Basic", "Eighths up and down", "up and down in eighths, each note almost as long as the step",
          1, {}, "up-down", R { "2", "0", "> -", "85", "0" }, {} },
        { "Basic", "Falling triplets", "from highest to lowest in triplet eighths",
          1, {}, "down", R { "2t", "0", "> . .", "60", "0" }, {} },
        { "Basic", "Chord on the beat", "the whole chord on every beat, short, the first of the bar strong",
          1, {}, "chord", R { "4", "0", "> - - -", "45", "0" }, {} },

        // ------------------------------------------------------------------ Pulsazioni
        { "Pulses", "High dots", "very short sixteenths two octaves up, like little pings",
          1, {}, "up", R { "1", "24", "> . - .", "8", "0" }, {} },
        { "Pulses", "3/16 beat", "the chord an octave up every three sixteenths, against the bar",
          1, {}, "chord", R { "3", "12", ">", "12", "0" }, {} },
        { "Pulses", "Code", "a broken rhythm with holes, like a coded signal",
          1, {}, "up", R { "1 1 2 1 1s 2s", "12", "> . - .", "25", "0" }, {} },
        { "Pulses", "Wave", "each note a sixteenth after the previous one, two octaves up: a wave every six sixteenths",
          0, { R { "6", "24", ">", "12", "0" }, R { "1s 5", "24", ".", "12", "0" },
               R { "2s 4", "24", ".", "12", "0" }, R { "3s 3", "24", ".", "12", "0" } }, nullptr, noRow,
          { { "massimo", 4 } } },
        { "Pulses", "Slow pings", "a short ping every six sixteenths, alternating between two octaves",
          1, {}, "up", R { "6", "24 12", "> .", "5", "0" }, {} },
        { "Pulses", "Pulse and sub", "the lowest note holds the beat an octave down, the others pulse in sixteenths",
          0, { R { "4", "-12", ">", "95", "0" }, R { "1", "12", "> . . .", "15", "0" },
               R { "1", "12", ". > . .", "15", "0" }, R { "1", "12", ". . > .", "15", "0" } }, nullptr, noRow,
          { { "massimo", 4 } } },

        // ------------------------------------------------------------------ Poliritmi
        { "Polyrhythms", "Three against four", "the lowest on the beats, the second every three sixteenths, the third every six an octave up",
          0, { R { "4", "0", ">", "90", "0" }, R { "3", "0", "> . . .", "40", "0" },
               R { "6", "12", ">", "30", "0" } }, nullptr, noRow, { { "massimo", 3 } } },
        { "Polyrhythms", "Five and seven", "four rows at 4, 5, 7 and 3 sixteenths that meet again only after many bars",
          0, { R { "4", "0", ">", "80", "0" }, R { "5", "0", "> .", "40", "0" },
               R { "7", "12", ">", "35", "0" }, R { "3", "12", ". . -", "20", "0" } }, nullptr, noRow, { { "massimo", 4 } } },
        { "Polyrhythms", "Phases", "eighths on every note, with pitch cycles of 5, 6, 7 and 8 sliding against each other",
          0, { R { "2", "0 12 7 12 0", "> . - . .", "50", "0" }, R { "2", "0 7 12 7 0 5", "- . > . - .", "50", "0" },
               R { "2", "12 0 7 0 12 7 5", ". - . > . - .", "50", "0" }, R { "2", "0 12 0 7 12 0 5 7", "- . . > . . - .", "50", "0" } },
          nullptr, noRow, { { "massimo", 4 } } },
        { "Polyrhythms", "Clave on the chord", "the 3-2 clave on the lowest, the beats, the offbeats an octave up and one held note per bar",
          0, { R { "3 3 4 2 4", "0", "> - - > -", "60", "0" }, R { "4", "0", "-", "90", "0" },
               R { "2s 2", "12", ".", "30", "0" }, R { "16", "0", "-", "100", "0" } }, nullptr, noRow, { { "massimo", 4 } } },
        { "Polyrhythms", "Triplets against eighths", "triplet eighths against straight eighths, a slow triplet on top and a bass in half bars",
          0, { R { "2t", "0", "> . .", "60", "0" }, R { "2", "0", "> .", "50", "0" },
               R { "4t", "12", "> . .", "40", "0" }, R { "8", "-12", ">", "95", "0" } }, nullptr, noRow, { { "massimo", 4 } } },

        // ------------------------------------------------------------------ Rock
        { "Rock", "Driving eighths", "eighths root, third, fifth and third, accents on the downbeat, staccato",
          1, {}, "1 2 3 2", R { "2", "0", "> - > -", "55", "0" }, {} },
        { "Rock", "Gallop", "the gallop eighth and two sixteenths, rising",
          1, {}, "up", R { "2 1 1", "0", "> . .", "60", "0" }, {} },
        { "Rock", "Strum", "on every chord a fast strum from the bottom, one note every thirty-second, then silence until the next chord",
          1, {}, "up", R { "1/2", "0", "-", "~", "0" }, { { "ripartenza", 1 }, { "ripetizioni", 1 } } },
        { "Rock", "Eighth strums", "a very fast strum from the bottom on every eighth, with the first note stronger",
          1, {}, "up", R { "1/4", "0", "> . . .", "~", "0" },
          { { "ripartenza", 2 }, { "ripartiOgni", 2 }, { "ripartiUnita", 1 }, { "ripetizioni", 1 } } },
        { "Rock", "Fifths riff", "only the lowest note, with a riff on root, fifth and octave",
          1, {}, "1", R { "2 2 1 1 2", "0 0 7 12 0", "> - - - .", "60", "0" }, {} },
        { "Rock", "Staccato chords", "the whole chord on the 3, 3 and 2 sixteenths rhythm, short and strong",
          1, {}, "chord", R { "3 3 2", "0", ">", "35", "0" }, {} },

        // ------------------------------------------------------------------ Ordine e caso
        { "Order and chance", "Converge and diverge", "from the outside towards the centre and back, in sixteenths",
          1, {}, "converge diverge", R { "1", "0", "> . - .", "70", "0" }, {} },
        { "Order and chance", "One three two four", "the order 1 3 2 4 in triplet eighths",
          1, {}, "1 3 2 4", R { "2t", "0", "> . -", "60", "0" }, {} },
        { "Order and chance", "Fixed random", "a random order chosen once and then repeated, alternating between two octaves",
          1, {}, "random-fixed", R { "1", "0 12", "> . . -", "50", "0" }, {} },
        { "Order and chance", "Half random", "in eighths, each step random half of the time and never the same note twice in a row",
          1, {}, "random-new", R { "2", "0", "> -", "70", "0" }, { { "casualita", 50 } } },
        { "Order and chance", "As played", "the notes in the order you press them, two sixteenths and an eighth",
          1, {}, "played", R { "1 1 2", "0", "> . -", "65", "0" }, {} },

        // ------------------------------------------------------------------ Movimento
        { "Movement", "Octave climb", "rising sixteenths that go up an octave every cycle, twice, then from the top",
          1, {}, "up", R { "1", "0", "> . . .", "70", "0" }, { { "traspPassi", 2 }, { "traspDistanza", 12 } } },
        { "Movement", "Falling fifths", "falling triplets that go down a fifth every cycle, three times, then from the top",
          1, {}, "down", R { "2t", "0", "> . .", "60", "0" }, { { "traspPassi", 3 }, { "traspDistanza", -7 } } },
        { "Movement", "Fade over two bars", "up and down in sixteenths fading to silence, from the top every two bars",
          1, {}, "up-down", R { "1", "0", "> . - .", "70", "0" },
          { { "ripartenza", 2 }, { "ripartiOgni", 2 }, { "velTempo", 28 }, { "velArrivo", 1 }, { "velRiparte", 1 } } },
        { "Movement", "Grow over four bars", "triplets across two octaves growing to the max over four bars, then from the top",
          1, {}, "up", R { "2t", "0 12", "- . .", "60", "0" },
          { { "ripartenza", 2 }, { "ripartiOgni", 4 }, { "velTempo", 64 }, { "velArrivo", 127 }, { "velRiparte", 1 } } },
        { "Movement", "Eighth swing", "up and down in eighths with 60 percent swing",
          1, {}, "up-down", R { "2", "0", "> .", "70", "0" }, { { "swing", 60 }, { "swingSu", 0 } } },
        { "Movement", "Two cycles and silence", "every bar two rising cycles in sixteenths across two octaves, then silence until the next bar",
          1, {}, "up", R { "1", "0 12", "> . . .", "70", "0" }, { { "ripartenza", 2 }, { "ripartiOgni", 1 }, { "ripetizioni", 2 } } },
    };
    constexpr int presetCount = (int) (sizeof (presets) / sizeof (presets[0]));

    const Preset* find (int index)
    {
        return juce::isPositiveAndBelow (index, presetCount) ? &presets[index] : nullptr;
    }

    const char* field (const R& r, int col)
    {
        switch (col)
        {
            case 0: return r.times;
            case 1: return r.pitches;
            case 2: return r.accents;
            case 3: return r.durations;
            case 5: return r.offset;
            default: return "";
        }
    }

    void setWithGesture (juce::RangedAudioParameter& p, float normalised)
    {
        if (std::abs (p.getValue() - normalised) < 1.0e-7f)
            return;
        p.beginChangeGesture();
        p.setValueNotifyingHost (normalised);
        p.endChangeGesture();
    }
}

int numPresets() { return presetCount; }

juce::String presetName (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->name) : juce::String();
}

juce::String presetGroup (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->group) : juce::String();
}

juce::String presetDescription (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->description) : juce::String();
}

int presetIndex (const juce::String& name)
{
    for (int i = 0; i < presetCount; ++i)
        if (juce::String::fromUTF8 (presets[i].name) == name)
            return i;
    // Nomi italiani dei preset fino al 7/12/2026: un progetto salvato prima mostra il nome inglese.
    static const char* legacy[][2] = {
        { "Base", "Basic" },
        { "Iniziale", "Initial" },
        { "Sedicesimi in salita", "Rising sixteenths" },
        { "Ottavi su e giù", "Eighths up and down" },
        { "Terzine in discesa", "Falling triplets" },
        { "Accordo a quarti", "Chord on the beat" },
        { "Pulsazioni", "Pulses" },
        { "Punti acuti", "High dots" },
        { "Codice", "Code" },
        { "Ondata", "Wave" },
        { "Ping lenti", "Slow pings" },
        { "Pulsazione e sub", "Pulse and sub" },
        { "Poliritmi", "Polyrhythms" },
        { "Tre contro quattro", "Three against four" },
        { "Cinque e sette", "Five and seven" },
        { "Fasi", "Phases" },
        { "Clave sull'accordo", "Clave on the chord" },
        { "Terzine contro crome", "Triplets against eighths" },
        { "Ottavi spinti", "Driving eighths" },
        { "Galoppo", "Gallop" },
        { "Pennata", "Strum" },
        { "Pennate a ottavi", "Eighth strums" },
        { "Riff di quinte", "Fifths riff" },
        { "Accordi staccati", "Staccato chords" },
        { "Ordine e caso", "Order and chance" },
        { "Converge e diverge", "Converge and diverge" },
        { "Uno tre due quattro", "One three two four" },
        { "Caso fisso", "Fixed random" },
        { "Caso a metà", "Half random" },
        { "Come suonate", "As played" },
        { "Movimento", "Movement" },
        { "Sale di ottava", "Octave climb" },
        { "Scende per quinte", "Falling fifths" },
        { "Sfuma in due battute", "Fade over two bars" },
        { "Cresce in quattro battute", "Grow over four bars" },
        { "Swing a ottavi", "Eighth swing" },
        { "Due giri e silenzio", "Two cycles and silence" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

bool presetText (int index, int row, int col, juce::String& out)
{
    const auto* p = find (index);
    if (p == nullptr) return false;
    if (row == 8)
    {
        if (p->order == nullptr) return false;
        out = juce::String::fromUTF8 (col == 4 ? p->order : field (p->orderRow, col));
        return true;
    }
    if (col == 4 || row < 0 || row >= (int) p->rows.size()) return false;
    out = juce::String::fromUTF8 (field (p->rows[(size_t) row], col));
    return true;
}

const juce::StringArray& presetParameterIds()
{
    static const juce::StringArray ids { "modo", "numera", "riassegna", "massimo",
                                         "ripartenza", "ripartiOgni", "ripartiUnita", "ripetizioni",
                                         "traspPassi", "traspDistanza", "swing", "swingSu",
                                         "velTempo", "velArrivo", "velRiparte", "casualita" };
    return ids;
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Prima tutti i parametri del pattern ai valori di partenza, poi quelli del preset:
    // i valori finali si calcolano prima e solo dopo si scrivono.
    std::map<juce::String, float> target;
    for (const auto& id : presetParameterIds())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
            target[id] = p->getDefaultValue();
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter ("modo")))
        target["modo"] = p->convertTo0to1 ((float) preset->mode);
    for (const auto& v : preset->values)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (v.id)))
            target[v.id] = p->convertTo0to1 (v.value);

    for (const auto& [id, value] : target)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
            setWithGesture (*p, value);
}

void fillPresetBox (juce::ComboBox& box)
{
    box.clear (juce::dontSendNotification);
    juce::String group;
    for (int i = 0; i < presetCount; ++i)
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

juce::String presetNameFromState (const juce::ValueTree& state)
{
    return state.getProperty ("preset").toString();
}

void storePresetName (juce::ValueTree& state, const juce::String& name)
{
    state.setProperty ("preset", name, nullptr);
}

} // namespace arpeggio
