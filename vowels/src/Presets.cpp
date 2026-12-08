#include "Presets.h"

#include <map>

namespace vocalipresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        const char* times;    // riga dei tempi
        const char* vowels;   // riga delle vocali
        float voice;          // da -100 a +100
        float sharpness;      // nettezza, %
        float glide;          // scivolata, % del passo
    };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: five vowels in 4 4 2 2 4, with the u gliding in",
          "4 4 2 2 4", "a o i ~u e", 0.0f, 50.0f, 100.0f },
        { "Basic", "Always moving", "a new vowel every half bar, always gliding: the filter never stands still",
          "8", "~a ~e ~i ~o ~u", 0.0f, 50.0f, 100.0f },
        { "Basic", "Wah on the beat", "on every beat a u that glides open into an a: a talking wah in time",
          "4", "u ~a", 0.0f, 60.0f, 100.0f },
        { "Basic", "Three against two", "two vowels against three equal times: the rows line up again every two cycles",
          "4 4 4", "a i", 0.0f, 55.0f, 100.0f },
        // ------------------------------------------------------------------ Voci
        { "Voices", "Child", "the starting vowels with the formants raised towards a child's",
          "4 4 2 2 4", "a o i ~u e", 50.0f, 50.0f, 100.0f },
        { "Voices", "Giant", "the starting vowels with the formants lowered and narrow: a huge dark voice",
          "4 4 2 2 4", "a o i ~u e", -60.0f, 80.0f, 100.0f },
        { "Voices", "Impossible voice", "formants an octave up, three eighths and three triplets: no real voice speaks like this",
          "2 2 2 2t 2t 2t", "i a ~u", 100.0f, 60.0f, 100.0f },
        // ------------------------------------------------------------------ Rock
        { "Rock", "Talking guitar", "five vowels in eighths with one step without filter: the guitar says a e i o u",
          "2 2 2 1s 1", "a e i o u", 0.0f, 65.0f, 100.0f },
        { "Rock", "Singing drums", "u, a, i, e in sixteenths and eighths on drums: each hit takes a vowel",
          "1 1 2", "u a i e", 0.0f, 70.0f, 100.0f },
        // ------------------------------------------------------------------ Microsuoni
        { "Microsounds", "Whistle", "very narrow high formants alternating in sixteenths: the sound becomes a pitched whistle",
          "1", "i u", 80.0f, 100.0f, 100.0f },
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
        { "Sempre in movimento", "Always moving" },
        { "Uà a quarti", "Wah on the beat" },
        { "Tre contro due", "Three against two" },
        { "Voci", "Voices" },
        { "Bambino", "Child" },
        { "Gigante", "Giant" },
        { "Voce impossibile", "Impossible voice" },
        { "Chitarra parlante", "Talking guitar" },
        { "Batteria che canta", "Singing drums" },
        { "Microsuoni", "Microsounds" },
        { "Fischio", "Whistle" }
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

juce::String presetVowels (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->vowels) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del filtro.
    std::map<juce::String, float> target;
    target["voce"]     = preset->voice;
    target["nettezza"] = preset->sharpness;
    target["glide"]    = preset->glide;
    applyTargets (apvts, target);
}

} // namespace vocalipresets
