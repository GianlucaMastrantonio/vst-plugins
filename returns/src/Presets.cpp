#include "Presets.h"

#include <map>

namespace ritornipresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        const char* pattern;
        float decay;        // %
        float feedback;     // %
        float darkness;     // %
        float fadeMs;       // dissolvenza dei pezzi al contrario
        float drift;        // ms a battuta
        int driftReturn;    // battute, 0 = mai
        float wear;         // %
        int wearNoise;      // 0 = no, 1 = si'
        int wearHoles;      // 0 = no, 1 = si'
        float randomness;   // %
    };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: three echoes in 3 3 2 dying out in a few cycles",
          "3 3 2", 25.0f, 30.0f, 30.0f, 4.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        { "Basic", "Dotted eighth", "the classic rock delay: an echo every three sixteenths coming back quieter and darker every cycle",
          "3", 0.0f, 45.0f, 35.0f, 4.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        { "Basic", "Triplets", "three echoes in triplet eighths over one beat, then the cycle restarts quieter",
          "2t 2t 2t", 20.0f, 30.0f, 30.0f, 4.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        { "Basic", "Hole in the middle", "two echoes per cycle with a rest in between, darker and darker cycle after cycle",
          "3 3s 2", 40.0f, 50.0f, 60.0f, 4.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        // ------------------------------------------------------------------ Al contrario
        { "Reverse", "Quarter reverse", "the classic reverse delay: every beat comes back reversed, with the tail swelling into the beat",
          "4r", 0.0f, 45.0f, 20.0f, 6.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        { "Reverse", "Back and forth", "one normal echo and two reversed in different pieces: the phrase wraps around itself",
          "3 2r 3r", 15.0f, 35.0f, 30.0f, 4.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        { "Reverse", "Reverse waves", "two reversed echoes in half-bar pieces, long and dark: the sound arrives swelling",
          "8r 8r", 10.0f, 60.0f, 55.0f, 12.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        // ------------------------------------------------------------------ Rock
        { "Rock", "Fading roll", "eight sixteenth echoes falling and darkening: every hit becomes a dying roll",
          "1 1 1 1 1 1 1 1", 35.0f, 0.0f, 40.0f, 4.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
        // ------------------------------------------------------------------ Nastro
        { "Tape", "Drifting tape", "half-bar echoes drifting away from the tempo by 15 ms per bar and snapping back every 8 bars",
          "4 4", 20.0f, 35.0f, 35.0f, 4.0f, 15.0f, 8, 0.0f, 1, 1, 0.0f },
        { "Tape", "Worn loop", "two echoes per cycle, at 6 and 8 sixteenths, and a feedback that adds tape noise and holes every cycle: with Freeze input the loop crumbles",
          "6 2", 30.0f, 45.0f, 50.0f, 4.0f, 0.0f, 0, 45.0f, 1, 1, 0.0f },
        // ------------------------------------------------------------------ Microsuoni
        { "Microsounds", "Thirty-second grains", "eight thirty-second echoes, bright and without darkening: an attack becomes a rain of grains in time",
          "1/2 1/2 1/2 1/2 1/2 1/2 1/2 1/2", 40.0f, 20.0f, 0.0f, 1.0f, 0.0f, 0, 0.0f, 1, 1, 0.0f },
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
        { "Croma puntata", "Dotted eighth" },
        { "Terzine", "Triplets" },
        { "Buco nel mezzo", "Hole in the middle" },
        { "Al contrario", "Reverse" },
        { "Reverse a quarti", "Quarter reverse" },
        { "Avanti e indietro", "Back and forth" },
        { "Onde al contrario", "Reverse waves" },
        { "Rullo che svanisce", "Fading roll" },
        { "Nastro", "Tape" },
        { "Nastro che deriva", "Drifting tape" },
        { "Loop consumato", "Worn loop" },
        { "Microsuoni", "Microsounds" },
        { "Granelli a trentaduesimi", "Thirty-second grains" }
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

    // Ogni preset scrive tutti i parametri delle eco.
    std::map<juce::String, float> target;
    target["decay"]       = preset->decay;
    target["feedback"]    = preset->feedback;
    target["darkness"]    = preset->darkness;
    target["fade"]        = preset->fadeMs;
    target["drift"]       = preset->drift;
    target["driftReturn"] = (float) preset->driftReturn;
    target["wear"]        = preset->wear;
    target["wearNoise"]   = (float) preset->wearNoise;
    target["wearHoles"]   = (float) preset->wearHoles;
    target["randomness"]  = preset->randomness;
    applyTargets (apvts, target);
}

} // namespace ritornipresets
