#include "Presets.h"

#include <map>

namespace spettropresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int photoOn;          // fotografie: 0 = spenta, 1 = accesa
        float photoMix;       // %
        float photoGlide;     // passaggio, %
        const char* times;    // riga dei tempi
        int strongOn;         // armoniche piu' forti
        int strongN;          // quante
        int chordOn;          // accordo spettrale
        float chordAmount;    // %
        const char* chord;    // accordo
        int stretchOn;        // stiramento
        float stretch;        // %, da -100 a +100
    };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Fotografie
        { "Snapshots", "Initial", "the starting values: a snapshot on every beat, with a short transition",
          1, 100.0f, 25.0f, "4", 0, 8, 0, 100.0f, "C Eb G Bb", 0, 30.0f },
        { "Snapshots", "Freeze frame per bar", "a snapshot on the first beat held for the whole bar: the sound stops and restarts every bar",
          1, 100.0f, 10.0f, "16", 0, 8, 0, 100.0f, "C Eb G Bb", 0, 30.0f },
        { "Snapshots", "Shots in 3 3 2", "snapshots at 3, 3 and 2 sixteenths with a hard change: the sound moves forward in jerks on a dotted rhythm",
          1, 100.0f, 0.0f, "3 3 2", 0, 8, 0, 100.0f, "C Eb G Bb", 0, 30.0f },
        { "Snapshots", "Slow fades", "a snapshot every half bar rising slowly while the old one fades: a pad following the sound",
          1, 100.0f, 100.0f, "8", 0, 8, 0, 100.0f, "C Eb G Bb", 0, 30.0f },
        // ------------------------------------------------------------------ Seni
        { "Sines", "Pure sines", "only the three strongest components remain: the sound becomes a few pure glassy sines",
          0, 100.0f, 25.0f, "4", 1, 3, 0, 100.0f, "C Eb G Bb", 0, 30.0f },
        { "Sines", "Stepped sines", "four sines captured on every eighth and held with a hard change: a grid of still tones",
          1, 100.0f, 0.0f, "2", 1, 4, 0, 100.0f, "C Eb G Bb", 0, 30.0f },
        // ------------------------------------------------------------------ Accordi
        { "Chords", "Choir in C minor", "everything coming in moves to the notes of C minor seventh: guitar or noise sing the chord",
          0, 100.0f, 25.0f, "4", 0, 8, 1, 100.0f, "C Eb G Bb", 0, 30.0f },
        { "Chords", "Open fifths", "every component goes to D or A, in all octaves: an open, powerful sound, no third",
          0, 100.0f, 25.0f, "4", 0, 8, 1, 100.0f, "D A", 0, 30.0f },
        // ------------------------------------------------------------------ Metallo
        { "Metal", "Bell", "the twelve strongest components stretched by 40%: the harmonics spread and the sound becomes a bell",
          0, 100.0f, 25.0f, "4", 1, 12, 0, 100.0f, "C Eb G Bb", 1, 40.0f },
        { "Metal", "Dark", "the harmonics squeeze by 30%: the sound becomes darker and closed",
          0, 100.0f, 25.0f, "4", 0, 8, 0, 100.0f, "C Eb G Bb", 1, -30.0f },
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
        { "Fotografie", "Snapshots" },
        { "Iniziale", "Initial" },
        { "Do Mib Sol Sib", "C Eb G Bb" },
        { "Fermo immagine a battuta", "Freeze frame per bar" },
        { "Scatti in 3 3 2", "Shots in 3 3 2" },
        { "Dissolvenze lente", "Slow fades" },
        { "Seni", "Sines" },
        { "Seni puri", "Pure sines" },
        { "Seni a scatti", "Stepped sines" },
        { "Accordi", "Chords" },
        { "Coro in Do minore", "Choir in C minor" },
        { "Quinte vuote", "Open fifths" },
        { "Re La", "D A" },
        { "Metallo", "Metal" },
        { "Campana", "Bell" },
        { "Cupo", "Dark" }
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

juce::String presetChord (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->chord) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri delle quattro sezioni.
    std::map<juce::String, float> target;
    target["photoOn"]     = (float) preset->photoOn;
    target["photoMix"]    = preset->photoMix;
    target["photoGlide"]  = preset->photoGlide;
    target["strongOn"]    = (float) preset->strongOn;
    target["strongN"]     = (float) preset->strongN;
    target["chordOn"]     = (float) preset->chordOn;
    target["chordAmount"] = preset->chordAmount;
    target["stretchOn"]   = (float) preset->stretchOn;
    target["stretch"]     = preset->stretch;
    applyTargets (apvts, target);
}

} // namespace spettropresets
