#include "Presets.h"

#include <map>

namespace nastropresets
{

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        const char* times;    // riga dei tempi
        const char* speeds;   // riga delle velocita'
        float glide;          // scivolata, % del passo
        float glideMinMs;     // scivolata minima
        float fadeMs;         // dissolvenza ai cambi di passo, 0 = taglio netto
    };

    // Valori scritti a mano e poi controllati suonandoli su chitarra, voce sintetica,
    // batteria e un seno puro, nel modo Insert e con il livello del nastro a 0 dB: con un
    // ingresso a -9 dBFS di picco nessun preset supera -3 dBFS.
    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: brake, restart, octave up and half speed reversed",
          "4 2 2 4 4", "1 0~ 1~ 2 0.5r", 100.0f, 20.0f, 3.0f },
        { "Basic", "Octave every beat", "one beat at normal speed and one at double, an octave up",
          "4", "1 2", 100.0f, 20.0f, 3.0f },
        { "Basic", "Half bar down", "half a bar normal and half at half speed, an octave down",
          "8", "1 0.5", 100.0f, 20.0f, 3.0f },
        { "Basic", "Shifted rows", "times in 3 3 2 and four different speeds: the two rows meet again every two bars",
          "3 3 2", "1 0.5 2 1r", 100.0f, 20.0f, 3.0f },
        { "Basic", "Breath", "every half bar the tape glides down a fourth and then back up",
          "8", "1 0.75~ 1~", 100.0f, 20.0f, 3.0f },
        // ------------------------------------------------------------------ Frenate e ripartenze
        { "Brakes and restarts", "End-of-bar brake", "three normal beats, then the last beat brakes to a stop",
          "12 4", "1 0~", 100.0f, 20.0f, 3.0f },
        { "Brakes and restarts", "One-bar brake", "one normal bar and one that slows down little by little to silence",
          "16", "1 0~", 100.0f, 20.0f, 3.0f },
        { "Brakes and restarts", "Brake and restart", "half a bar braking and half restarting from a stop",
          "8", "0~ 1~", 100.0f, 20.0f, 3.0f },
        { "Brakes and restarts", "Stop every beat", "on every beat the last sixteenth brakes: a tape stumbling in time",
          "3 1", "1 0~", 100.0f, 20.0f, 3.0f },
        { "Brakes and restarts", "Restart from stop", "one beat stopped, then the tape restarts and reaches the right speed in just over a beat",
          "4 12", "0 1~", 40.0f, 20.0f, 3.0f },
        { "Brakes and restarts", "Eighth brake", "on every eighth one normal sixteenth and one braking: a tape stutter",
          "1", "1 0~", 100.0f, 20.0f, 3.0f },
        // ------------------------------------------------------------------ Altezze
        { "Pitches", "Eighth octave down", "one normal eighth and one at half speed, an octave down",
          "2", "1 0.5", 100.0f, 20.0f, 3.0f },
        { "Pitches", "Octave jumps", "on every sixteenth the tape jumps between normal, octave up and octave down",
          "1", "1 2 0.5 2", 100.0f, 20.0f, 3.0f },
        { "Pitches", "Fifth and fourth", "on every eighth normal, a fifth up, a fourth down and normal again",
          "2", "1 1.5 0.75 1", 100.0f, 20.0f, 3.0f },
        { "Pitches", "Octave glissando", "on alternate beats the tape glides up an octave, then drops back at once",
          "4", "1 2~", 100.0f, 20.0f, 3.0f },
        { "Pitches", "Two octaves", "one beat two octaves up, one normal, one two octaves down and one normal",
          "4", "4 1 0.25 1", 100.0f, 20.0f, 3.0f },
        // ------------------------------------------------------------------ Rock
        { "Rock", "Dotted eighth octaves", "steps in 3 3 2 normal, octave up and normal: the riff takes on a dotted feel",
          "3 3 2", "1 2 1", 100.0f, 20.0f, 3.0f },
        { "Rock", "Tape roll", "four sixteenths an octave up, two normal beats and a brake on the last beat",
          "1 1 1 1 4 4 4", "2 2 2 2 1 1 0~", 100.0f, 20.0f, 3.0f },
        { "Rock", "Double accent", "three normal beats and the last beat an octave up, in two eighths",
          "4 4 4 2 2", "1 1 1 2 2", 100.0f, 20.0f, 3.0f },
        { "Rock", "Stop and go", "three full eighths and one silent with a hard cut: a gate made with tape",
          "6 2s", "1", 100.0f, 20.0f, 0.0f },
        // ------------------------------------------------------------------ Al contrario
        { "Reverse", "Reverse beats", "one beat forward and one reversed: the sound goes backwards in time",
          "4", "1 1r", 100.0f, 20.0f, 3.0f },
        { "Reverse", "Slow reverse", "half a bar normal and half reversed at half speed, an octave down",
          "8", "1 0.5r", 100.0f, 20.0f, 3.0f },
        { "Reverse", "Fast reverse", "one normal eighth and one reversed at double speed, an octave up",
          "2", "1 2r", 100.0f, 20.0f, 3.0f },
        { "Reverse", "Rewind", "three normal beats, then the tape stops and rewinds, speeding up",
          "12 4", "1 2r~", 100.0f, 20.0f, 3.0f },
        // ------------------------------------------------------------------ Pulsazioni e tagli
        { "Pulses and cuts", "Sixteenth gate", "every other sixteenth, hard cut: the tape becomes a gate",
          "1 1s", "1", 100.0f, 20.0f, 0.0f },
        { "Pulses and cuts", "Eighth pulses", "on every eighth, that is every 250 ms at 120 bpm, a thirty-second of sound and then silence",
          "1/2 3/2s", "1", 100.0f, 20.0f, 0.0f },
        { "Pulses and cuts", "High dotted beat", "every three sixteenths one sixteenth an octave up, hard cut",
          "1 2s", "2", 100.0f, 20.0f, 0.0f },
        { "Pulses and cuts", "High and low dots", "on every sixteenth a thirty-second, alternating two octaves up and two octaves down",
          "1/2 1/2s", "4 0.25", 100.0f, 20.0f, 0.0f },
        { "Pulses and cuts", "Micro brakes", "on every thirty-second the tape brakes and restarts: a buzz vibrating in time",
          "1/2", "1 0~", 100.0f, 0.0f, 1.0f },
        // ------------------------------------------------------------------ Nastro storto
        { "Warped tape", "Slow wow", "every half bar the speed sways slightly up and down: a badly tensioned tape",
          "8", "0.97~ 1.03~", 100.0f, 20.0f, 3.0f },
        { "Warped tape", "Fast flutter", "on every thirty-second the speed trembles slightly: the wobble of a worn tape",
          "1/2", "0.985~ 1.015~", 100.0f, 0.0f, 3.0f },
        { "Warped tape", "Siren", "on every beat the tape glides down to an octave below and then up to an octave above",
          "4", "0.5~ 2~", 100.0f, 20.0f, 3.0f },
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
        { "Ottava ogni quarto", "Octave every beat" },
        { "Metà battuta sotto", "Half bar down" },
        { "Righe sfasate", "Shifted rows" },
        { "Respiro", "Breath" },
        { "Frenate e ripartenze", "Brakes and restarts" },
        { "Frenata a fine battuta", "End-of-bar brake" },
        { "Frenata di una battuta", "One-bar brake" },
        { "Frenata e ripartenza", "Brake and restart" },
        { "Stop a ogni quarto", "Stop every beat" },
        { "Ripartenza da fermo", "Restart from stop" },
        { "Freno a croma", "Eighth brake" },
        { "Altezze", "Pitches" },
        { "Ottava sotto a croma", "Eighth octave down" },
        { "Salti d'ottava", "Octave jumps" },
        { "Quinta e quarta", "Fifth and fourth" },
        { "Glissato in ottava", "Octave glissando" },
        { "Due ottave", "Two octaves" },
        { "Croma puntata a ottave", "Dotted eighth octaves" },
        { "Rullo a nastro", "Tape roll" },
        { "Accento doppio", "Double accent" },
        { "Al contrario", "Reverse" },
        { "Contrario a quarti", "Reverse beats" },
        { "Contrario lento", "Slow reverse" },
        { "Contrario veloce", "Fast reverse" },
        { "Riavvolgimento", "Rewind" },
        { "Pulsazioni e tagli", "Pulses and cuts" },
        { "Gate a sedicesimi", "Sixteenth gate" },
        { "Impulsi a croma", "Eighth pulses" },
        { "Battito puntato acuto", "High dotted beat" },
        { "Puntini alto e basso", "High and low dots" },
        { "Microfreni", "Micro brakes" },
        { "Nastro storto", "Warped tape" },
        { "Wow lento", "Slow wow" },
        { "Flutter veloce", "Fast flutter" },
        { "Sirena", "Siren" }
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

juce::String presetSpeeds (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->speeds) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del movimento.
    std::map<juce::String, float> target;
    target["glide"]    = preset->glide;
    target["glideMin"] = preset->glideMinMs;
    target["fade"]     = preset->fadeMs;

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

} // namespace nastropresets
