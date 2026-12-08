#include "Presets.h"

#include <map>

namespace rafficapresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int interval;         // indice di Interval: 0 = 1/16 ... 4 = 1 battuta, 5 = 2 battute, 6 = 4 battute
        int offset;           // sedicesimi
        int total;            // lunghezza totale, sedicesimi
        int mode;             // 0 = Pattern, 1 = Curva
        int patternEnd;       // 0 = Ripeti, 1 = Segnale normale
        const char* pattern;  // pattern (resta anche nel modo Curva)
        float curveStart;     // prima fetta, sedicesimi (modo Curva)
        float curveEnd;       // ultima fetta, sedicesimi (modo Curva)
        int shape;            // 0 = Lineare, 1 = Esponenziale
        float fadeMs;         // dissolvenza
    };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: at mid-bar the start of the third beat repeats in slices of 3, 3 and 2 sixteenths",
          4, 8, 8, 0, 0, "3 3 2", 4.0f, 0.5f, 1, 2.0f },
        { "Basic", "Sixteenth stutter", "in the last beat of every bar the first sixteenth repeats four times",
          4, 12, 4, 0, 0, "1", 4.0f, 0.5f, 1, 2.0f },
        { "Basic", "Just once", "every four bars the first bar repeats, getting shorter, just once, then the song comes back",
          6, 0, 64, 0, 1, "4 4 2 2 1 1 1 1", 4.0f, 0.5f, 1, 2.0f },
        // ------------------------------------------------------------------ Rock
        { "Rock", "End-of-bar roll", "the last beat of every bar becomes a roll accelerating from sixteenths to sixty-fourths",
          4, 12, 4, 1, 0, "3 3 2", 1.0f, 0.25f, 1, 2.0f },
        { "Rock", "Half-bar fill", "the second half of every bar becomes a fill accelerating from eighths to sixty-fourths",
          4, 8, 8, 1, 0, "3 3 2", 2.0f, 0.25f, 1, 2.0f },
        { "Rock", "Dotted", "the whole bar repeats its start in slices of 3 sixteenths and closes with two eighths: a 3 against 4",
          4, 0, 16, 0, 0, "3 3 3 3 2 2", 4.0f, 0.5f, 1, 2.0f },
        { "Rock", "Offbeat triplets", "the second beat of every half bar becomes three sixteenth triplets equal to the first",
          3, 4, 4, 0, 0, "2t", 4.0f, 0.5f, 1, 2.0f },
        // ------------------------------------------------------------------ Al contrario e pause
        { "Reverse and rests", "Mirrored bar", "every two bars the second bar is the first one played backwards",
          5, 0, 32, 0, 0, "16 16r", 4.0f, 0.5f, 1, 3.0f },
        { "Reverse and rests", "Stutter with rests", "every half bar the attack repeats in sixteenths and thirty-seconds separated by rests, then a silent eighth",
          3, 0, 8, 0, 0, "1 1s 1 1s 1/2 1/2s 1/2 1/2s 2s", 4.0f, 0.5f, 1, 1.0f },
        // ------------------------------------------------------------------ Microsuoni
        { "Microsounds", "Thirty-second clicks", "the bar becomes every other thirty-second of its first attack: dry clicks in time",
          4, 0, 16, 0, 0, "1/2 1/2s", 4.0f, 0.5f, 1, 1.0f },
        { "Microsounds", "Buzz", "the last two sixteenths of every half bar crumble into slices from 1/64 to 1/128: a buzz pitched by the tempo",
          3, 6, 2, 1, 0, "3 3 2", 0.25f, 0.125f, 1, 0.5f },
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
        { "Stutter a sedicesimi", "Sixteenth stutter" },
        { "Una volta e basta", "Just once" },
        { "Rullo a fine battuta", "End-of-bar roll" },
        { "Fill di mezza battuta", "Half-bar fill" },
        { "Puntato", "Dotted" },
        { "Terzine in levare", "Offbeat triplets" },
        { "Al contrario e pause", "Reverse and rests" },
        { "Battuta allo specchio", "Mirrored bar" },
        { "Balbettio con pause", "Stutter with rests" },
        { "Microsuoni", "Microsounds" },
        { "Clic a trentaduesimi", "Thirty-second clicks" },
        { "Ronzio", "Buzz" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetPattern (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->pattern) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri della cattura e della raffica.
    std::map<juce::String, float> target;
    target["interval"]    = (float) preset->interval;
    target["offset"]      = (float) preset->offset;
    target["totalLength"] = (float) preset->total;
    target["mode"]        = (float) preset->mode;
    target["patternEnd"]  = (float) preset->patternEnd;
    target["curveStart"]  = preset->curveStart;
    target["curveEnd"]    = preset->curveEnd;
    target["shape"]       = (float) preset->shape;
    target["fade"]        = preset->fadeMs;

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

} // namespace rafficapresets
