#include "Presets.h"

#include <map>

namespace risonanzepresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        const char* times;    // riga dei tempi
        const char* chords;   // riga delle note
        int kind;             // 0 = Corda, 1 = Campana
        float decayS;         // decadimento, secondi
        float bright;         // brillantezza, %
        int onChange;         // 0 = Lascia suonare, 1 = Smorza
        float glide;          // scivolata, % del passo
    };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: string, a note, a chord, a glide and a fifth",
          "4 4 2 2 4", "A2 C3+E3+A3 ~G2 E3+B3", 0, 2.0f, 50.0f, 0, 50.0f },
        { "Basic", "Bass from the drums", "short dark string damped at every change: the drums become a bass line",
          "4 4 2 2 4", "A1 C2 G1 E1", 0, 0.6f, 30.0f, 1, 50.0f },
        { "Basic", "Chords per bar", "a four-note chord per bar, A minor, F, C and G, overlapping a little",
          "16", "A2+E3+A3+C4 F2+C3+F3+A3 C3+G3+C4+E4 G2+D3+G3+B3", 0, 4.0f, 45.0f, 0, 50.0f },
        // ------------------------------------------------------------------ Rock
        { "Rock", "Power fifths", "bright string power chords on every beat, E, G, A and C: the guitar doubles itself on fifths",
          "4", "E2+B2 G2+D3 A2+E3 C3+G3", 0, 1.0f, 70.0f, 1, 50.0f },
        { "Rock", "Drone in D", "D, A and D always on and long: everything coming in feeds a drone",
          "16", "D2+A2+D3", 0, 12.0f, 40.0f, 0, 50.0f },
        // ------------------------------------------------------------------ Campane
        { "Bells", "Long bells", "bells lasting eight seconds, one note every half bar: E, B, A and F#",
          "8", "E3 B3 A3 F#3", 1, 8.0f, 60.0f, 0, 50.0f },
        { "Bells", "Music box", "short high little bells in eighths, in the high register",
          "2", "E5 B4 G5 D5 A4 E5 C5 B4", 1, 1.2f, 80.0f, 0, 50.0f },
        // ------------------------------------------------------------------ Scivolate
        { "Glides", "Octave siren", "the same string glides up an octave over the whole beat and then starts again",
          "4", "A2 ~A3", 0, 3.0f, 50.0f, 0, 100.0f },
        // ------------------------------------------------------------------ Microsuoni
        { "Microsounds", "High sines", "string with almost no harmonics, so almost a sine, in the high register: three sixteenths and a rest",
          "1 1 1 1s", "A5 E6 B5", 0, 0.4f, 0.0f, 1, 50.0f },
        { "Microsounds", "Comb", "50 ms decay: the resonance becomes a tuned comb filter changing note on every sixteenth",
          "1", "A4 E5 A5 C6", 0, 0.05f, 90.0f, 1, 50.0f },
        // TABELLA-FINE
    };
    constexpr int presetCount = (int) (sizeof (presets) / sizeof (presets[0]));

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

    void applyTargets (juce::AudioProcessorValueTreeState& apvts, const std::map<juce::String, float>& target)
    {
        for (const auto& [id, value] : target)
            if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
                setWithGesture (*p, p->convertTo0to1 (value));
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
        { "Basso dalla batteria", "Bass from the drums" },
        { "La1 Do2 Sol1 Mi1", "A1 C2 G1 E1" },
        { "Accordi a battuta", "Chords per bar" },
        { "Quinte potenti", "Power fifths" },
        { "Bordone in Re", "Drone in D" },
        { "Campane", "Bells" },
        { "Campane lunghe", "Long bells" },
        { "Mi3 Si3 La3 Fa#3", "E3 B3 A3 F#3" },
        { "Carillon", "Music box" },
        { "Mi5 Si4 Sol5 Re5 La4 Mi5 Do5 Si4", "E5 B4 G5 D5 A4 E5 C5 B4" },
        { "Scivolate", "Glides" },
        { "Sirena d'ottava", "Octave siren" },
        { "La2 ~La3", "A2 ~A3" },
        { "Microsuoni", "Microsounds" },
        { "Seni acuti", "High sines" },
        { "La5 Mi6 Si5", "A5 E6 B5" },
        { "Pettine", "Comb" },
        { "La4 Mi5 La5 Do6", "A4 E5 A5 C6" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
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

juce::String presetTimes (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->times) : juce::String();
}

juce::String presetChords (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->chords) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri della risonanza.
    std::map<juce::String, float> target;
    target["kind"]     = (float) preset->kind;
    target["decay"]    = preset->decayS;
    target["bright"]   = preset->bright;
    target["onChange"] = (float) preset->onChange;
    target["glide"]    = preset->glide;
    applyTargets (apvts, target);
}

} // namespace risonanzepresets
