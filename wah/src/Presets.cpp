#include "Presets.h"

#include <map>

namespace wahpresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int mode;              // posizioni: 0 = 0-100, 1 = Note, 2 = Segue la nota
        const char* times;     // riga dei tempi
        const char* levels;    // riga delle posizioni 0-100
        const char* notes;     // riga delle note
        const char* accents;   // riga degli accenti
        float closedHz;        // chiuso
        float openHz;          // aperto
        float resonance;       // %
        float accent;          // %
        float glide;           // scivolata, % del passo
        float ratio;           // rapporto (Segue la nota)
        int curveOn;           // curva per nota
        float curveMs;         // durata curva
        float curveDepth;      // profondita' curva, ottave
        const char* curve;     // punti della curva
    };

    constexpr const char* startCurve = "0:0 0.15:1 1:0.4";

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: closed, a glide up to open, then 40 and 80, with three accents",
          0, "2 2 1 1 2", "0 100~ 40 80", "A2 E3~ C4 G3", "> - .", 350.0f, 2200.0f, 45.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        { "Basic", "Eighth chops", "the classic choppy wah: closed and open on every eighth, no accents",
          0, "2", "0 100", "A2 E3~ C4 G3", "-", 350.0f, 2200.0f, 45.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        { "Basic", "Slow response", "the pedal glides back and forth on every beat, soft: good for vocals",
          0, "4", "20~ 80~", "A2 E3~ C4 G3", "-", 350.0f, 2200.0f, 30.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        // ------------------------------------------------------------------ Rock
        { "Rock", "Acid", "sixteenths with glides and accents on a high resonance: a TB-303 style filter",
          0, "1 1 1 1 2", "10 60~ 25 90~ 15", "A2 E3~ C4 G3", "> - - . >", 350.0f, 2200.0f, 80.0f, 70.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        { "Rock", "Foot on every note", "at every attack the peak rises quickly and then falls slowly, like a foot pressing the pedal on every note",
          0, "4", "80", "A2 E3~ C4 G3", "-", 350.0f, 2200.0f, 50.0f, 60.0f, 100.0f, 2.0f, 1, 300.0f, 2.0f, startCurve },
        { "Rock", "Triplet wah", "three triplet eighths and one straight eighth, accent on the first: a wah limping in time",
          0, "2t 2t 2t 2", "0 70 30 100", "A2 E3~ C4 G3", "> - - -", 350.0f, 2200.0f, 55.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        // ------------------------------------------------------------------ Note
        { "Notes", "Melody over the chord", "the peak tunes to A3, E4, C5 and G4 with high resonance: a melody over any chord",
          1, "4", "0 100~ 40 80", "A3 E4 C5 G4", "-", 350.0f, 2200.0f, 85.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        { "Notes", "Constant colour", "the peak follows the played note an octave up: the same colour all over the neck (10 ms latency)",
          2, "4", "0 100~ 40 80", "A2 E3~ C4 G3", "-", 350.0f, 2200.0f, 60.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
        // ------------------------------------------------------------------ Microsuoni
        { "Microsounds", "Sixteenth whistles", "resonance at max on high notes changing every sixteenth: the sound becomes a row of pitched whistles",
          1, "1", "0 100~ 40 80", "E6 B5 G6 D6", "> . . .", 350.0f, 2200.0f, 100.0f, 60.0f, 100.0f, 2.0f, 0, 300.0f, 2.0f, startCurve },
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
        { "Scatti a crome", "Eighth chops" },
        { "Risposta lenta", "Slow response" },
        { "Piede su ogni nota", "Foot on every note" },
        { "Wah in terzine", "Triplet wah" },
        { "Note", "Notes" },
        { "Melodia sopra l'accordo", "Melody over the chord" },
        { "La3 Mi4 Do5 Sol4", "A3 E4 C5 G4" },
        { "Colore costante", "Constant colour" },
        { "Microsuoni", "Microsounds" },
        { "Fischi a sedicesimi", "Sixteenth whistles" },
        { "Mi6 Si5 Sol6 Re6", "E6 B5 G6 D6" }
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

juce::String presetTimes (int index)   { const auto* p = find (index); return p != nullptr ? juce::String::fromUTF8 (p->times)   : juce::String(); }
juce::String presetLevels (int index)  { const auto* p = find (index); return p != nullptr ? juce::String::fromUTF8 (p->levels)  : juce::String(); }
juce::String presetNotes (int index)   { const auto* p = find (index); return p != nullptr ? juce::String::fromUTF8 (p->notes)   : juce::String(); }
juce::String presetAccents (int index) { const auto* p = find (index); return p != nullptr ? juce::String::fromUTF8 (p->accents) : juce::String(); }
juce::String presetCurve (int index)   { const auto* p = find (index); return p != nullptr ? juce::String::fromUTF8 (p->curve)   : juce::String(); }

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del filtro.
    std::map<juce::String, float> target;
    target["mode"]       = (float) preset->mode;
    target["closed"]     = preset->closedHz;
    target["open"]       = preset->openHz;
    target["resonance"]  = preset->resonance;
    target["accent"]     = preset->accent;
    target["glide"]      = preset->glide;
    target["ratio"]      = preset->ratio;
    target["curveOn"]    = (float) preset->curveOn;
    target["curveMs"]    = preset->curveMs;
    target["curveDepth"] = preset->curveDepth;
    applyTargets (apvts, target);
}

} // namespace wahpresets
