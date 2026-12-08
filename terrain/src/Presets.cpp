#include "Presets.h"

#include <map>

namespace terrenopresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        const char* times;      // riga dei tempi
        const char* terrains;   // riga dei terreni
        int   terrain;          // terreno con il pattern spento, 0..5
        float depth;            // Profondita', %
        float walkDb;           // Cammino, dB
        float shape[6];         // controlli di forma, %: Onde, Gradini, Creste, Spirale, Rumore, Collina
        float rotationDeg;
        float shiftX, shiftY;   // -1..1
        int   ySource;          // 0 ritardo, 1 inviluppo
        float delayMs;
        int   stereo;           // 0 canali separati, 1 coordinate
        float spreadDeg;        // Allarga
        int   pattern;          // 0 spento, 1 acceso
        float fadeMs;           // Dissolvenza
    };

    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    // Gradini: numero di gradini = 2 + 22 * forma, quindi 6 gradini = 18,2 %, 16 gradini = 63,6 %.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: Waves at medium density, pattern off",
          "4 4 8", "1 3 5~", 0, 70.0f, 0.0f, { 40, 30, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 0, 3.0f },
        { "Basic", "Almost clean", "Slope with a low hill: a light colour heard mostly on the strong hits",
          "4 4 8", "1 3 5~", 5, 60.0f, 0.0f, { 40, 30, 50, 40, 40, 50 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 0, 3.0f },
        { "Basic", "Broken bells", "dense waves and very short delay: metallic FM-like timbres, different for every note",
          "4 4 8", "1 3 5~", 0, 90.0f, 3.0f, { 85, 30, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 0.3f, 0, 0.0f, 0, 3.0f },
        // ------------------------------------------------------------------ Chitarra
        { "Guitar", "Ridge fuzz", "sharp ridges and high Path: a broken fuzz with harsh overtones",
          "4 4 8", "1 3 5~", 2, 100.0f, 6.0f, { 40, 30, 80, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.5f, 0, 0.0f, 0, 3.0f },
        { "Guitar", "Bit ladder", "six steps: a stepped bitcrusher following your touch",
          "4 4 8", "1 3 5~", 1, 100.0f, 3.0f, { 40, 18.2f, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 0.5f, 0, 0.0f, 0, 3.0f },
        { "Guitar", "Dense steps", "sixteen steps: a fine grain heard mostly on held notes",
          "4 4 8", "1 3 5~", 1, 80.0f, 0.0f, { 40, 63.6f, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 0, 3.0f },
        { "Guitar", "Dynamic spiral", "the spiral changes a lot with volume: the harder you play, the more the timbre turns",
          "4 4 8", "1 3 5~", 3, 90.0f, 6.0f, { 40, 30, 50, 50, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 2.0f, 0, 0.0f, 0, 3.0f },
        { "Guitar", "Dirty noise", "fixed fine-grained noise: a dirty timbre but always the same",
          "4 4 8", "1 3 5~", 4, 70.0f, 3.0f, { 40, 30, 50, 40, 70, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 0, 3.0f },
        { "Guitar", "Flowing timbre", "the second coordinate comes from the envelope: the timbre flows slowly as the note swells and fades",
          "4 4 8", "1 3 5~", 4, 90.0f, 6.0f, { 40, 30, 50, 40, 30, 60 }, 0.0f, 0.0f, 0.0f, 1, 1.0f, 0, 0.0f, 0, 3.0f },
        // ------------------------------------------------------------------ Stereo
        { "Stereo", "Wide waves", "Widen at 40 degrees: the same timbre, slightly different left and right",
          "4 4 8", "1 3 5~", 0, 70.0f, 0.0f, { 50, 30, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 40.0f, 0, 3.0f },
        { "Stereo", "Stereo as coordinates", "the left and right channels are the two coordinates: a centred sound walks along the diagonal, a wide one explores the whole terrain",
          "4 4 8", "1 3 5~", 3, 80.0f, 3.0f, { 40, 30, 50, 30, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 1, 0.0f, 0, 3.0f },
        // ------------------------------------------------------------------ Pattern
        { "Pattern", "Terrains on the beat", "a different terrain on every beat: Waves, Steps, Ridges and Noise",
          "4", "1 2 3 5", 0, 90.0f, 3.0f, { 40, 30, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 1, 3.0f },
        { "Pattern", "Slow blends", "one bar per terrain: each terrain glides in from the previous one, in a continuous loop (it starts from Spiral, the menu terrain)",
          "16", "1~ 3~ 5~ 4~", 3, 90.0f, 3.0f, { 40, 30, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 1, 3.0f },
        { "Pattern", "Sixteenth ridges", "ridges switching on every other sixteenth",
          "1 1s", "3", 2, 100.0f, 6.0f, { 40, 30, 70, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 1, 1.0f },
        { "Pattern", "Three three two", "three sixteenths of Steps, three of Ridges, one of Spiral and one gliding back to Steps",
          "3 3 1 1", "2 3 4 2~", 1, 100.0f, 3.0f, { 40, 30, 50, 40, 40, 60 }, 0.0f, 0.0f, 0.0f, 0, 1.0f, 0, 0.0f, 1, 3.0f },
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
        { "Quasi pulito", "Almost clean" },
        { "Campane rotte", "Broken bells" },
        { "Chitarra", "Guitar" },
        { "Fuzz a creste", "Ridge fuzz" },
        { "Scala di bit", "Bit ladder" },
        { "Gradini fitti", "Dense steps" },
        { "Spirale dinamica", "Dynamic spiral" },
        { "Rumore sporco", "Dirty noise" },
        { "Timbro che scorre", "Flowing timbre" },
        { "Onde larghe", "Wide waves" },
        { "Stereo come coordinate", "Stereo as coordinates" },
        { "Terreni a quarti", "Terrains on the beat" },
        { "Sfumature lente", "Slow blends" },
        { "Creste a sedicesimi", "Sixteenth ridges" },
        { "Tre tre due", "Three three two" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetTimes (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->times) : juce::String();
}

juce::String presetTerrains (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->terrains) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono.
    std::map<juce::String, float> target;
    target["terrain"]     = (float) preset->terrain;
    target["depth"]       = preset->depth;
    target["walk"]        = preset->walkDb;
    target["shapeWaves"]  = preset->shape[0];
    target["shapeSteps"]  = preset->shape[1];
    target["shapeRidges"] = preset->shape[2];
    target["shapeSpiral"] = preset->shape[3];
    target["shapeNoise"]  = preset->shape[4];
    target["shapeHill"]   = preset->shape[5];
    target["rotation"]    = preset->rotationDeg;
    target["shiftX"]      = preset->shiftX;
    target["shiftY"]      = preset->shiftY;
    target["ySource"]     = (float) preset->ySource;
    target["delay"]       = preset->delayMs;
    target["stereo"]      = (float) preset->stereo;
    target["spread"]      = preset->spreadDeg;
    target["pattern"]     = (float) preset->pattern;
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

} // namespace terrenopresets
