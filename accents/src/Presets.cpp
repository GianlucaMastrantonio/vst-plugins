#include "Presets.h"

#include <array>
#include <map>

namespace accenti
{

namespace
{
    // Attacco (dB), coda (dB), lunghezza (ms, 0 = libera) di un simbolo.
    struct S { float attack, tail, length; };

    struct Preset
    {
        const char* group;
        const char* name;
        const char* times;
        const char* accents;
        const char* description;
        std::array<S, 3> shapes;     // > forte, . debole, - normale
        float attackMs;              // durata dell'attacco
    };

    // Valori scritti a mano e poi controllati suonandoli su batteria e chitarra: con un
    // ingresso a -9 dBFS di picco ogni preset resta sotto -2 dBFS (Accenti non ha un
    // limitatore). L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "2", "> . - .",
          "the plugin's starting values",
          { S { 6, 0, 0 }, S { -6, -3, 0 }, S { 0, 0, 0 } }, 15 },
        { "Basic", "One stands out", "4", "> - - -",
          "the first beat of the bar pushes, the others stay as they are",
          { S { 5, 1, 0 }, S { -6, -3, 0 }, S { 0, -1, 0 } }, 15 },
        { "Basic", "Two and four", "4", "- > - >",
          "second and fourth beats forward, like a pushing snare",
          { S { 5, 2, 0 }, S { -6, -3, 0 }, S { -2, -2, 0 } }, 12 },
        { "Basic", "Offbeat", "2", ". >",
          "the offbeat eighths push, the downbeat ones pull back",
          { S { 5, 1, 0 }, S { -5, -3, 0 }, S { 0, 0, 0 } }, 12 },
        { "Basic", "Soft", "4", "-",
          "all attacks softened and the tail a little more present, no pattern",
          { S { 6, 0, 0 }, S { -6, -3, 0 }, S { -8, 3, 0 } }, 30 },

        // ------------------------------------------------------------------ Batteria
        { "Drums", "Open and closed hi-hat", "2", "> .",
          "alternating eighths: one long and open, one closed after 60 ms",
          { S { 3, 2, 0 }, S { -4, -8, 60 }, S { 0, 0, 0 } }, 8 },
        { "Drums", "Dry hits", "2", ">",
          "attack forward and room turned off: every hit becomes dry",
          { S { 5, -14, 0 }, S { -6, -3, 0 }, S { 0, 0, 0 } }, 10 },
        { "Drums", "Squashed drums", "2", "- >",
          "attacks lowered and tails raised, stronger on the offbeat: the drums pump",
          { S { -4, 5, 0 }, S { -6, -3, 0 }, S { -10, 3, 0 } }, 5 },
        { "Drums", "Tresillo", "3 3 2", "> - -",
          "accents on 3, 3 and 2 sixteenths, the rhythm that breaks the bar in three",
          { S { 5, 1, 0 }, S { -6, -3, 0 }, S { -3, -3, 0 } }, 12 },
        { "Drums", "Rising rolls", "1", "- - - - - - - - - - - - . . . >",
          "low sixteenths for three beats of the bar, then the last hits grow",
          { S { 5, 1, 0 }, S { -2, -1, 0 }, S { -8, -4, 0 } }, 10 },

        // ------------------------------------------------------------------ Gate e tagli
        { "Gates and cuts", "Sixteenth gate", "1", "> . . .",
          "every hit closed after 40 or 60 ms, the fourth a little longer",
          { S { 3, 0, 60 }, S { -2, -3, 40 }, S { 0, 0, 0 } }, 6 },
        { "Gates and cuts", "Triplet cuts", "2t", "> . .",
          "triplet eighths: the first hit stays full, the other two closed after 30 ms",
          { S { 4, 1, 0 }, S { -4, -8, 30 }, S { 0, 0, 0 } }, 6 },
        { "Gates and cuts", "Offbeat hole", "2 2 2 2s", "> - -",
          "the last eighth of every half bar is silent",
          { S { 4, 0, 0 }, S { -6, -3, 0 }, S { -1, -2, 0 } }, 12 },
        { "Gates and cuts", "Sixteenth tremolo", "1 1s", "-",
          "one sixteenth plays and one doesn't: square tremolo in time",
          { S { 6, 0, 0 }, S { -6, -3, 0 }, S { 0, 0, 0 } }, 15 },
        { "Gates and cuts", "Silent half bar", "8 4 4s", "> -",
          "the first half bar passes whole, then an accented beat and a silent beat",
          { S { 4, 0, 0 }, S { -6, -3, 0 }, S { -2, -3, 150 } }, 12 },

        // ------------------------------------------------------------------ Poliritmi
        { "Polyrhythms", "Three against four", "3", "> . -",
          "three-sixteenth steps turning against the bar, the weak one closed after 50 ms",
          { S { 5, 1, 0 }, S { -4, -8, 50 }, S { 0, -1, 0 } }, 12 },
        { "Polyrhythms", "Five accents", "2", "> . . - .",
          "five accents on the eighths: the strong one, with raised tail, lands in a different place each time",
          { S { 4, 4, 0 }, S { -5, -3, 0 }, S { 0, -1, 0 } }, 12 },
        { "Polyrhythms", "Seven sixteenths", "2 2 3", "> - . -",
          "seven-sixteenth times and four accents drifting apart, the normal ones closed after 120 ms",
          { S { 5, 0, 0 }, S { -6, -3, 0 }, S { -3, -6, 120 } }, 12 },
        { "Polyrhythms", "Clave", "3 3 4 2 4", "> - - > -",
          "the 3-2 clave over the rhythm: two strong long hits, three hits closed after 80 ms",
          { S { 5, 2, 0 }, S { -6, -3, 0 }, S { -2, -6, 80 } }, 8 },
        { "Polyrhythms", "Triplets and eighth", "2t 2t 2t 2", "> . -",
          "three triplet eighths and one eighth, with three rotating accents",
          { S { 4, 1, 0 }, S { -5, -3, 0 }, S { 0, -1, 0 } }, 12 },

        // ------------------------------------------------------------------ Glitch
        { "Glitch", "Dry clicks", "1", ">",
          "only the attack click of each hit remains, closed after 12 ms",
          { S { 5, -24, 12 }, S { -6, -3, 0 }, S { 0, 0, 0 } }, 1 },
        { "Glitch", "Micro cuts", "1/2 1/2 1 2s", "> . -",
          "half sixteenths, hits closed after 8 or 30 ms and one silent step",
          { S { 4, -18, 15 }, S { -6, -24, 8 }, S { 0, -12, 30 } }, 3 },
        { "Glitch", "Eighth pulses", "2", "> -",
          "every hit reduced to a pulse with a little body: 60 ms on the downbeat, 25 ms on the offbeat",
          { S { 5, -12, 60 }, S { -6, -3, 0 }, S { 0, -12, 25 } }, 3 },
        { "Glitch", "Vanished attacks", "4", "-",
          "the attack disappears and the body of the sound remains, swelling as if reversed",
          { S { 6, 0, 0 }, S { -6, -3, 0 }, S { -18, 3, 0 } }, 80 },
        { "Glitch", "Broken glitch", "1 1s 1 1 1s 1s 1 1", "> - . >",
          "sixteenths with irregular holes and short closed tails",
          { S { 5, -10, 35 }, S { -6, -14, 20 }, S { 0, -8, 50 } }, 4 },

        // ------------------------------------------------------------------ Chitarra
        { "Guitar", "Forward strum", "2", "> -",
          "downbeat strums harder and longer, offbeat ones softer and closed after 150 ms",
          { S { 4, 1, 0 }, S { -6, -3, 0 }, S { -3, -4, 150 } }, 20 },
        { "Guitar", "Palm mute", "2", "-",
          "every strum closed after 90 ms, like with the palm on the strings",
          { S { 6, 0, 0 }, S { -6, -3, 0 }, S { 2, -10, 90 } }, 15 },
        { "Guitar", "Staccato arpeggio", "1", "> - . -",
          "staccato arpeggio notes: 120, 90 and 60 ms depending on the accent",
          { S { 3, -6, 120 }, S { -3, -10, 60 }, S { 0, -8, 90 } }, 10 },
        { "Guitar", "Long chords", "4", "-",
          "slightly softer attack and raised tail: chords ring longer",
          { S { 6, 0, 0 }, S { -6, -3, 0 }, S { -2, 6, 0 } }, 40 },
        { "Guitar", "Jerks", "4 2 2", "> . .",
          "a strong long beat, then two weak eighths closed after 80 ms",
          { S { 6, 0, 0 }, S { -8, -6, 80 }, S { 0, 0, 0 } }, 12 },
    };
    constexpr int presetCount = (int) (sizeof (presets) / sizeof (presets[0]));

    const char* symbolIds[3] = { "strong", "weak", "normal" };

    void setWithGesture (juce::RangedAudioParameter& p, float normalised)
    {
        if (std::abs (p.getValue() - normalised) < 1.0e-7f)
            return;
        p.beginChangeGesture();
        p.setValueNotifyingHost (normalised);
        p.endChangeGesture();
    }

    const Preset* find (int index)
    {
        return juce::isPositiveAndBelow (index, presetCount) ? &presets[index] : nullptr;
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
        { "Uno in evidenza", "One stands out" },
        { "Due e quattro", "Two and four" },
        { "Controtempo", "Offbeat" },
        { "Morbido", "Soft" },
        { "Batteria", "Drums" },
        { "Charleston aperto e chiuso", "Open and closed hi-hat" },
        { "Colpi secchi", "Dry hits" },
        { "Batteria schiacciata", "Squashed drums" },
        { "Rullate in crescendo", "Rising rolls" },
        { "Gate e tagli", "Gates and cuts" },
        { "Gate a sedicesimi", "Sixteenth gate" },
        { "Tagli in terzina", "Triplet cuts" },
        { "Buco in levare", "Offbeat hole" },
        { "Tremolo a sedicesimi", "Sixteenth tremolo" },
        { "Mezza battuta muta", "Silent half bar" },
        { "Poliritmi", "Polyrhythms" },
        { "Tre contro quattro", "Three against four" },
        { "Cinque accenti", "Five accents" },
        { "Sette sedicesimi", "Seven sixteenths" },
        { "Terzine e croma", "Triplets and eighth" },
        { "Click secchi", "Dry clicks" },
        { "Microtagli", "Micro cuts" },
        { "Impulsi a croma", "Eighth pulses" },
        { "Attacchi spariti", "Vanished attacks" },
        { "Glitch spezzato", "Broken glitch" },
        { "Chitarra", "Guitar" },
        { "Pennata in avanti", "Forward strum" },
        { "Arpeggio staccato", "Staccato arpeggio" },
        { "Accordi lunghi", "Long chords" },
        { "Strappi", "Jerks" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetTimes (int index)
{
    const auto* p = find (index);
    return juce::String::fromUTF8 ((p != nullptr ? p : &presets[0])->times);
}

juce::String presetAccents (int index)
{
    const auto* p = find (index);
    return juce::String::fromUTF8 ((p != nullptr ? p : &presets[0])->accents);
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono: i tre simboli e la durata dell'attacco.
    std::map<juce::String, float> target;
    for (int i = 0; i < 3; ++i)
    {
        const juce::String id (symbolIds[i]);
        const auto& s = preset->shapes[(size_t) i];
        target["attacco_" + id] = s.attack;
        target["coda_" + id] = s.tail;
        target["lunghezza_" + id] = s.length;
    }
    target["durataAttacco"] = preset->attackMs;

    for (const auto& [id, value] : target)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
            setWithGesture (*p, p->convertTo0to1 (value));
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

} // namespace accenti
