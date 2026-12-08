#include "Presets.h"

#include <map>

namespace granipresets
{

namespace
{
    // Modo: 0 = Nuvola, 1 = Pattern. Forma: 0 = morbida, 1 = tagliente. Direzione: 0 = avanti,
    // 1 = indietro. Nel modo Nuvola le righe non contano: il preset rimette quelle di partenza.
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int   mode;
        float density;      // grani al secondo (Nuvola)
        float sizeMs;
        int   legato;
        int   shape;
        float positionMs;   // indietro, si somma alla riga delle posizioni
        float pitchSt;      // si somma alla riga delle altezze
        int   direction;
        float randomness;   // %
        const char* times;
        const char* pitches;
        const char* positions;
    };

    #define RIGHE_DI_PARTENZA "2 1 1 2r 2s", "0 7 12", "0 2 4"

    // Valori scritti a mano e poi controllati suonandoli su chitarra, voce sintetica,
    // batteria e un seno puro: con un ingresso a -9 dBFS di picco e Originale e Grani ai
    // valori di partenza (0 e -3 dB) nessun preset supera -3 dBFS.
    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: 80 ms grains in a 2 1 1 2r 2s rhythm, in octave and fifth",
          1, 20.0f, 80.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, RIGHE_DI_PARTENZA },
        { "Basic", "Granular echo", "on every beat a 120 ms grain taken one beat back: an echo made of grains",
          1, 20.0f, 120.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "4", "0", "4" },
        { "Basic", "Eighth octaves", "on every eighth a grain an octave up, in unison or an octave down",
          1, 20.0f, 90.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "2", "12 0 -12", "0 1 2" },
        { "Basic", "Triplets in fourths", "60 ms grains in triplet eighths on root, fourth and fifth",
          1, 20.0f, 60.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "2t", "0 5 7", "0" },
        { "Basic", "Long legato grains", "legato half-bar grains taken one bar back: the past flowing underneath",
          1, 20.0f, 400.0f, 1, 0, 0.0f, 0.0f, 0, 0.0f, "8", "0", "16" },
        // ------------------------------------------------------------------ Rock
        { "Rock", "Sixteenth stutter", "on every sixteenth a sharp 70 ms grain taken one sixteenth back",
          1, 20.0f, 70.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "1", "0", "1" },
        { "Rock", "Octave over the guitars", "sharp grains an octave up on every sixteenth: a shimmering guitar",
          1, 20.0f, 60.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "1", "12", "0 1" },
        { "Rock", "Final roll", "three full beats, then the last beat breaks into thirty-second grains",
          1, 20.0f, 30.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "4 4 4 1/2 1/2 1/2 1/2 1/2 1/2 1/2 1/2", "0", "0" },
        { "Rock", "Dotted eighth", "legato grains in 3 3 2, in unison and an octave up: the riff takes on a dotted feel",
          1, 20.0f, 120.0f, 1, 0, 0.0f, 0.0f, 0, 0.0f, "3 3 2", "0 12", "0" },
        { "Rock", "Power fifths", "legato eighth grains a fifth up and a fourth down: a power chord made of grains",
          1, 20.0f, 150.0f, 1, 0, 0.0f, 0.0f, 0, 0.0f, "2", "7 -5", "0" },
        { "Rock", "Offbeat reverse", "on the offbeat of every beat a reversed 150 ms grain, taken an eighth back",
          1, 20.0f, 150.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "2s 2r", "0", "2" },
        // ------------------------------------------------------------------ Nuvole
        { "Clouds", "Thin cloud", "twelve 40 ms grains per second, 200 ms back, little randomness: a light halo",
          0, 12.0f, 40.0f, 0, 0, 200.0f, 0.0f, 0, 20.0f, RIGHE_DI_PARTENZA },
        { "Clouds", "High cloud", "small grains an octave up, thirty per second: a high veil over the sound",
          0, 30.0f, 25.0f, 0, 0, 100.0f, 12.0f, 0, 30.0f, RIGHE_DI_PARTENZA },
        { "Clouds", "Dust", "sixty sharp 6 ms grains per second: a rain of clicks taken from the sound",
          0, 60.0f, 6.0f, 0, 1, 50.0f, 0.0f, 0, 50.0f, RIGHE_DI_PARTENZA },
        { "Clouds", "Long fog", "400 ms grains taken a second and a half back, eight per second: a slow trail",
          0, 8.0f, 400.0f, 0, 0, 1500.0f, 0.0f, 0, 40.0f, RIGHE_DI_PARTENZA },
        { "Clouds", "Reverse cloud", "reversed 200 ms grains, 800 ms back: the sound goes backwards in a cloud",
          0, 15.0f, 200.0f, 0, 0, 800.0f, 0.0f, 1, 25.0f, RIGHE_DI_PARTENZA },
        { "Clouds", "Swarm", "a hundred 15 ms grains per second two octaves up, lots of randomness: a dense high swarm",
          0, 100.0f, 15.0f, 0, 0, 30.0f, 24.0f, 0, 60.0f, RIGHE_DI_PARTENZA },
        // ------------------------------------------------------------------ Click e pulsazioni
        { "Clicks and pulses", "Sixteenth clicks", "on every sixteenth a sharp 5 ms grain: a row of clicks taken from the sound",
          1, 20.0f, 5.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "1", "0", "0" },
        { "Clicks and pulses", "Eighth pulses", "on every eighth, that is every 250 ms at 120 bpm, a 5 ms grain three octaves up: a high beat",
          1, 20.0f, 5.0f, 0, 1, 0.0f, 12.0f, 0, 0.0f, "2", "24", "0 1/2" },
        { "Clicks and pulses", "Pulse in three", "sharp 30 ms grains every three sixteenths, an octave down, in unison and an octave up: a three against four",
          1, 20.0f, 30.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "3", "-12 0 12", "0 1 2" },
        { "Clicks and pulses", "Thirty-seconds", "12 ms grains on every thirty-second, taken a little further back each time",
          1, 20.0f, 12.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "1/2", "0 0 12 0", "0 1/2 1 3/2" },
        { "Clicks and pulses", "Shifted pulse", "40 ms grains in 3 3 3 3 2 2, an octave down and a fifth up: a limping dark beat",
          1, 20.0f, 40.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "3 3 3 3 2 2", "-12 7", "0 3" },
        // ------------------------------------------------------------------ Altezze
        { "Pitches", "Minor arpeggio", "on every sixteenth a legato grain on the notes of a minor seventh chord, up and down",
          1, 20.0f, 60.0f, 1, 0, 0.0f, 0.0f, 0, 0.0f, "1", "0 3 7 10 12 10 7 3", "0" },
        { "Pitches", "Falling scale", "eight sixteenth grains descending a minor scale, from the octave to the root",
          1, 20.0f, 70.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "1", "12 10 8 7 5 3 2 0", "0" },
        { "Pitches", "Cluster", "eighth grains a semitone up and down: a cluster of close notes",
          1, 20.0f, 120.0f, 1, 0, 0.0f, 0.0f, 0, 0.0f, "2", "0 1 -1 2", "0 1" },
        { "Pitches", "Grain bass", "legato quarter grains one and two octaves down: a bass taken from the sound",
          1, 20.0f, 300.0f, 1, 0, 0.0f, 0.0f, 0, 0.0f, "4", "-12 -24", "0" },
        { "Pitches", "Rising fourths", "sixteenth-triplet grains rising fourth by fourth",
          1, 20.0f, 50.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "1t", "0 5 10 15 20 15 10 5", "0" },
        // ------------------------------------------------------------------ Al contrario
        { "Reverse", "Long reverse", "a reversed 500 ms grain every half bar, taken half a bar back",
          1, 20.0f, 500.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "8r", "0", "8" },
        { "Reverse", "Sixteenth reverse", "on every sixteenth a reversed 120 ms grain: the sound rewinds",
          1, 20.0f, 120.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "1r", "0", "1" },
        { "Reverse", "Back and forth", "on every sixteenth a forward grain an octave down and a reversed one an octave up",
          1, 20.0f, 80.0f, 0, 1, 0.0f, 0.0f, 0, 0.0f, "1 1r", "-12 12", "1" },
        { "Reverse", "Octave reverse", "on every beat a reversed 250 ms grain an octave up, taken one beat back",
          1, 20.0f, 250.0f, 0, 0, 0.0f, 0.0f, 0, 0.0f, "4r", "12", "4" },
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
        { "Eco granulare", "Granular echo" },
        { "Ottave a croma", "Eighth octaves" },
        { "Terzine in quarta", "Triplets in fourths" },
        { "Grani lunghi legati", "Long legato grains" },
        { "Stutter a sedicesimi", "Sixteenth stutter" },
        { "Ottava sopra le chitarre", "Octave over the guitars" },
        { "Rullata finale", "Final roll" },
        { "Croma puntata", "Dotted eighth" },
        { "Quinte potenti", "Power fifths" },
        { "Contrario in levare", "Offbeat reverse" },
        { "Nuvole", "Clouds" },
        { "Nuvola sottile", "Thin cloud" },
        { "Nuvola alta", "High cloud" },
        { "Polvere", "Dust" },
        { "Nebbia lunga", "Long fog" },
        { "Nuvola al contrario", "Reverse cloud" },
        { "Sciame", "Swarm" },
        { "Click e pulsazioni", "Clicks and pulses" },
        { "Click a sedicesimi", "Sixteenth clicks" },
        { "Impulsi a croma", "Eighth pulses" },
        { "Pulsazione in tre", "Pulse in three" },
        { "Trentaduesimi", "Thirty-seconds" },
        { "Pulsazione sfasata", "Shifted pulse" },
        { "Altezze", "Pitches" },
        { "Arpeggio minore", "Minor arpeggio" },
        { "Scala che scende", "Falling scale" },
        { "Grappolo", "Cluster" },
        { "Basso di grani", "Grain bass" },
        { "Quarte che salgono", "Rising fourths" },
        { "Al contrario", "Reverse" },
        { "Contrario lungo", "Long reverse" },
        { "Contrario a sedicesimi", "Sixteenth reverse" },
        { "Avanti e indietro", "Back and forth" },
        { "Contrario in ottava", "Octave reverse" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetLine (int index, int line)
{
    const auto* p = find (index);
    if (p == nullptr)
        return {};
    switch (juce::jlimit (0, 2, line))
    {
        case 0:  return juce::String::fromUTF8 (p->times);
        case 1:  return juce::String::fromUTF8 (p->pitches);
        default: return juce::String::fromUTF8 (p->positions);
    }
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono.
    std::map<juce::String, float> target;
    target["mode"]       = (float) preset->mode;
    target["density"]    = preset->density;
    target["size"]       = preset->sizeMs;
    target["legato"]     = (float) preset->legato;
    target["shape"]      = (float) preset->shape;
    target["position"]   = preset->positionMs;
    target["pitch"]      = preset->pitchSt;
    target["direction"]  = (float) preset->direction;
    target["randomness"] = preset->randomness;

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

} // namespace granipresets
