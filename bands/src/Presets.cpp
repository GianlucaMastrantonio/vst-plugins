#include "Presets.h"

#include <array>
#include <map>

namespace bande
{

namespace
{
    using Times = std::array<const char*, 16>;

    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int bands;              // 8 o 16
        bool manual;            // frequenze a mano
        float fmin, fmax;       // Hz
        float depth;            // %
        const char* centers;    // frequenze a mano (nullptr: testo di partenza)
        Times times;            // righe dei tempi (nullptr: riga di partenza)
        // Attacco, rilascio e volume: un valore per tutte le righe, oppure un valore per riga
        // separati da spazi (le righe che mancano tengono il testo di partenza).
        // nullptr: testi di partenza.
        const char* attack;
        const char* release;
        const char* volume;
    };

    constexpr float F0 = 60.0f, F1 = 16000.0f;

    // Valori scritti a mano e poi controllati suonandoli su batteria, chitarra e un mix:
    // con un ingresso a -9 dBFS di picco nessun preset supera -3 dBFS (il limitatore, a
    // -1 dBFS, non lavora). L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the plugin's starting values: slow low bands, fast high bands",
          8, false, F0, F1, 100.0f, nullptr, {}, nullptr, nullptr, nullptr },
        { "Basic", "Slow breath",
          "each band opens slowly in its own long cycle, the spectrum breathes",
          8, false, F0, F1, 85.0f, nullptr,
          { "16", "12", "20", "10", "14", "18", "24", "22" }, "400", "1800", "+5" },
        { "Basic", "Eighth tremolo",
          "all bands together on every eighth: a soft tremolo over the whole spectrum",
          8, false, F0, F1, 100.0f, nullptr,
          { "2", "2", "2", "2", "2", "2", "2", "2" }, "5", "120", "+1" },
        { "Basic", "Odd and even",
          "odd bands on the beats, even ones on the offbeat: the spectrum alternates in eighths",
          8, false, F0, F1, 100.0f, nullptr,
          { "2 2s", "2s 2", "2 2s", "2s 2", "2 2s", "2s 2", "2 2s", "2s 2" }, "2", "150", "+3" },
        { "Basic", "Sixteenth highs",
          "lows and mids always open, the four high bands in sixteenths",
          8, false, F0, F1, 100.0f, nullptr,
          { "", "", "", "", "1", "1", "1", "1" }, "1", "70", "0" },

        // ------------------------------------------------------------------ Rock
        { "Rock", "Hi-hat from guitars",
          "sixteen bands: only the four above 5 kHz beat, in eighths, sixteenths and thirty-seconds, and act as a hi-hat",
          16, false, F0, F1, 100.0f, nullptr,
          { "", "", "", "", "", "", "", "", "", "", "", "", "2", "1", "1/2 1/2 1", "1 1/2 1/2" }, "0,5", "40",
          "0 0 0 0 0 0 0 0 0 0 0 0 +4 +4 +4 +4" },
        { "Rock", "Breathing lows",
          "the two low bands swell on every beat and fall, the rest stays full",
          8, false, F0, F1, 80.0f, nullptr,
          { "4", "4", "", "", "", "", "", "" }, "60", "300", "+1 +1 0" },
        { "Rock", "Offbeat pump",
          "the whole spectrum opens on the offbeat and pulls back on the beat, like tempo-synced compression",
          8, false, F0, F1, 70.0f, nullptr,
          { "2s 2", "2s 2", "2s 2", "2s 2", "2s 2", "2s 2", "2s 2", "2s 2" }, "50", "180", "+6" },
        { "Rock", "Choppy guitar",
          "the four mid bands cut on 3, 3 and 2 sixteenths, lows and highs full",
          8, false, F0, F1, 100.0f, nullptr,
          { "", "", "3 3 2", "3 3 2", "3 3 2", "3 3 2", "", "" }, "1", "90", "0 0 +2 +2 +2 +2 0 0" },
        { "Rock", "Wall on the beat",
          "sixteen bands hitting together on every beat, with a little body between hits",
          16, false, F0, F1, 90.0f, nullptr,
          { "4", "4", "4", "4", "4", "4", "4", "4", "4", "4", "4", "4", "4", "4", "4", "4" }, "0,5", "180", "+3" },

        // ------------------------------------------------------------------ Poliritmi
        { "Polyrhythms", "Three against four",
          "every other band in steps of three sixteenths, the others in steps of four",
          8, false, F0, F1, 100.0f, nullptr,
          { "3", "4", "3", "4", "3", "4", "3", "4" }, "2", "120", "+2" },
        { "Polyrhythms", "Prime cycles",
          "each band with a different cycle, 2, 3, 5, 7, 11, 13 sixteenths: they rarely line up again",
          8, false, F0, F1, 100.0f, nullptr,
          { "2", "3", "5", "7", "11", "13", "2 3", "5 3" }, "2", "100", "+2" },
        { "Polyrhythms", "Cycle ladder",
          "sixteen bands with cycles from 2 to 17 sixteenths, from low to high",
          16, false, F0, F1, 100.0f, nullptr,
          { "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17" }, "1", "80", "+3" },
        { "Polyrhythms", "Triplets on top",
          "low bands in beats and straight eighths, high bands in triplets",
          8, false, F0, F1, 100.0f, nullptr,
          { "4", "2", "4 2 2", "2 2 4", "2t", "4t", "2t 2t 2t 2", "1t 1t 1t 1" }, "2", "90", "+2" },
        { "Polyrhythms", "Five and seven",
          "the four low bands in cycles of five sixteenths, the high ones in cycles of seven",
          8, false, F0, F1, 100.0f, nullptr,
          { "5", "5", "5", "5", "3 4", "3 4", "4 3", "4 3" }, "2", "140", "+2" },

        // ------------------------------------------------------------------ Movimento
        { "Movement", "Rising ladder",
          "one band at a time on every eighth, from low to high, every bar",
          8, false, F0, F1, 100.0f, nullptr,
          { "2 14s", "2s 2 12s", "4s 2 10s", "6s 2 8s", "8s 2 6s", "10s 2 4s", "12s 2 2s", "14s 2" }, "3", "220", "+5" },
        { "Movement", "Falling ladder",
          "one band at a time on every eighth, from high to low, every bar",
          8, false, F0, F1, 100.0f, nullptr,
          { "14s 2", "12s 2 2s", "10s 2 4s", "8s 2 6s", "6s 2 8s", "4s 2 10s", "2s 2 12s", "2 14s" }, "3", "220", "+7" },
        { "Movement", "From the centre",
          "the middle bands open first, then gradually those towards the edges, every beat",
          8, false, F0, F1, 100.0f, nullptr,
          { "12s 2 2s", "8s 2 6s", "4s 2 10s", "2 14s", "2 14s", "4s 2 10s", "8s 2 6s", "12s 2 2s" }, "3", "300", "+4" },
        { "Movement", "Slow rotation",
          "over two bars a slow wave moves from band to band, from low to high, over an open background",
          16, false, F0, F1, 85.0f, nullptr,
          { "2 30s", "2s 2 28s", "4s 2 26s", "6s 2 24s", "8s 2 22s", "10s 2 20s", "12s 2 18s", "14s 2 16s",
            "16s 2 14s", "18s 2 12s", "20s 2 10s", "22s 2 8s", "24s 2 6s", "26s 2 4s", "28s 2 2s", "30s 2" },
          "200", "1500", "+7" },
        { "Movement", "High and low",
          "the low half of the spectrum on one and three, the high half on two and four",
          8, false, F0, F1, 100.0f, nullptr,
          { "4 4s", "4 4s", "4 4s", "4 4s", "4s 4", "4s 4", "4s 4", "4s 4" }, "3", "250", "+3" },

        // ------------------------------------------------------------------ Click e righe
        { "Clicks and lines", "Spectral clicks",
          "the four low bands muted, the others reduced to 8 ms clicks with different rhythms",
          16, false, 200.0f, F1, 100.0f, nullptr,
          { "1", "1", "1", "1", "1", "1 1s", "1/2 1/2 1s", "1s 1", "2", "1 1s 1s", "1/2 1s",
            "1 1/2 1/2 1s", "1s 1/2 1/2", "1", "2 1s", "1/2 1/2" },
          "0,5", "8", "mute mute mute mute +9 +9 +9 +9 +9 +9 +9 +9 +9 +9 +9 +9" },
        { "Clicks and lines", "Click pulse",
          "the whole spectrum reduced to a dry hit every eighth, every 250 ms at 120 bpm",
          8, false, F0, F1, 100.0f, nullptr,
          { "2", "2", "2", "2", "2", "2", "2", "2" }, "0,5", "25", "+6" },
        { "Clicks and lines", "Thin lines",
          "sixteen narrow bands, every other one: fixed lines of sound remain, like a comb",
          16, false, 400.0f, 12000.0f, 100.0f, nullptr,
          { "", "", "", "", "", "", "", "", "", "", "", "", "", "", "", "" },
          "2", "200", "mute +5 mute +5 mute +5 mute +5 mute +5 mute +5 mute +5 mute +5" },
        { "Clicks and lines", "Manual chord",
          "bands centred on the notes of C minor seventh, rising and falling over two bars",
          8, true, F0, F1, 100.0f, "131 156 196 233 262 311 392 466",
          { "2 28s 2", "2s 2 24s 2 2s", "4s 2 20s 2 4s", "6s 2 16s 2 6s", "8s 2 12s 2 8s", "10s 2 8s 2 10s",
            "12s 2 4s 2 12s", "14s 2 2 14s" },
          "5", "350", "+2" },
        { "Clicks and lines", "Sixteenth rain",
          "sixteen bands, each with a few scattered sixteenths and its own cycle: drops that never repeat the same",
          16, false, F0, F1, 100.0f, nullptr,
          { "1 2s", "1s 1 1s 1 3s", "2s 1 2s", "1 4s", "3s 1 1s", "1s 1 2s 1 2s", "4s 1 2s", "1 1s 1 3s",
            "2s 1 4s", "1 5s", "3s 1 2s 1 1s", "1s 1 5s", "5s 1 1s", "1 2s 1 4s", "2s 1 1s 1 3s", "6s 1" },
          "0,5", "30", "+8" },

        // ------------------------------------------------------------------ Glitch
        { "Glitch", "Micro cuts",
          "half sixteenths moved from band to band and closed in 20 ms",
          8, false, F0, F1, 100.0f, nullptr,
          { "1/2 1/2 1 2s", "1 1/2 1/2 2s", "2s 1/2 1/2 1", "1/2 1 1/2 2s", "2s 1 1/2 1/2", "1/2 1/2 1/2 1/2 2s",
            "1 2s 1/2 1/2", "1/2 1s 1/2 2s" },
          "0,5", "20", "+4" },
        { "Glitch", "Holes in the spectrum",
          "three bands muted and the others open: a still filter that empties the spectrum in three places",
          8, false, F0, F1, 100.0f, nullptr,
          { "", "", "", "", "", "", "", "" }, "2", "200", "+2 mute +2 +2 mute +2 mute +2" },
        { "Glitch", "Stutter",
          "the whole spectrum opened and closed in thirty-seconds, a fast stutter",
          8, false, F0, F1, 100.0f, nullptr,
          { "1/2", "1/2", "1/2", "1/2", "1/2", "1/2", "1/2", "1/2" }, "0,5", "12", "+3" },
        { "Glitch", "Only the tips",
          "of every sixteenth only 4 ms tips remain in sixteen bands: the sound becomes a grain of clicks",
          16, false, F0, F1, 100.0f, nullptr,
          { "1", "1", "1", "1", "1", "1", "1", "1", "1", "1", "1", "1", "1", "1", "1", "1" },
          "0,5", "4", "+6" },
        { "Glitch", "Spectrum in pieces",
          "sixteen bands with long pieces and irregular holes: the spectrum always reassembles differently",
          16, false, F0, F1, 100.0f, nullptr,
          { "3s 1", "1 2s", "5s 1 2s", "2 1s 1 4s", "1s 1", "4s 2", "1 1 3s", "2s 1 1s 1",
            "7s 1", "1 6s", "3s 2 1s", "1s 1 1s 1 2s", "6s 2", "2 3s", "1 1s 1 5s", "4s 1 1s 1 1s" },
          "5", "250", "+4" },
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

    // Valore della riga row da un testo "uno per tutte" oppure "uno per riga".
    juce::String perRow (const char* text, int row, const juce::String& defaultText)
    {
        if (text == nullptr)
            return defaultText;
        const auto tokens = juce::StringArray::fromTokens (juce::String::fromUTF8 (text), " ", "");
        if (tokens.size() == 1)
            return tokens[0];
        return row < tokens.size() ? tokens[row] : defaultText;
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
        { "Respiro lento", "Slow breath" },
        { "Tremolo a croma", "Eighth tremolo" },
        { "Pari e dispari", "Odd and even" },
        { "Alti a sedicesimi", "Sixteenth highs" },
        { "Charleston dalle chitarre", "Hi-hat from guitars" },
        { "Bassi che respirano", "Breathing lows" },
        { "Pompa in levare", "Offbeat pump" },
        { "Chitarra a scatti", "Choppy guitar" },
        { "Muro a quarti", "Wall on the beat" },
        { "Poliritmi", "Polyrhythms" },
        { "Tre contro quattro", "Three against four" },
        { "Cicli primi", "Prime cycles" },
        { "Scala di cicli", "Cycle ladder" },
        { "Terzine sopra", "Triplets on top" },
        { "Cinque e sette", "Five and seven" },
        { "Movimento", "Movement" },
        { "Scala che sale", "Rising ladder" },
        { "Scala che scende", "Falling ladder" },
        { "Dal centro", "From the centre" },
        { "Rotazione lenta", "Slow rotation" },
        { "Alto e basso", "High and low" },
        { "Click e righe", "Clicks and lines" },
        { "Click spettrali", "Spectral clicks" },
        { "Pulsazione di click", "Click pulse" },
        { "Righe sottili", "Thin lines" },
        { "Accordo a mano", "Manual chord" },
        { "Pioggia di sedicesimi", "Sixteenth rain" },
        { "Microtagli", "Micro cuts" },
        { "Buchi nello spettro", "Holes in the spectrum" },
        { "Balbettio", "Stutter" },
        { "Solo le punte", "Only the tips" },
        { "Spettro a pezzi", "Spectrum in pieces" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetCellText (int index, int row, int cell, const juce::String& defaultText)
{
    const auto* p = find (index);
    if (p == nullptr || ! juce::isPositiveAndBelow (row, 16))
        return defaultText;
    switch (cell)
    {
        case 0:  { const char* t = p->times[(size_t) row]; return t != nullptr ? juce::String::fromUTF8 (t) : defaultText; }
        case 1:  return perRow (p->attack, row, defaultText);
        case 2:  return perRow (p->release, row, defaultText);
        case 3:  return perRow (p->volume, row, defaultText);
        default: return defaultText;
    }
}

juce::String presetCentersText (int index, const juce::String& defaultText)
{
    const auto* p = find (index);
    return p != nullptr && p->centers != nullptr ? juce::String::fromUTF8 (p->centers) : defaultText;
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono.
    std::map<juce::String, float> target;
    target["bands"] = preset->bands == 16 ? 1.0f : 0.0f;
    target["dist"]  = preset->manual ? 1.0f : 0.0f;
    target["fmin"]  = preset->fmin;
    target["fmax"]  = preset->fmax;
    target["depth"] = preset->depth;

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

} // namespace bande
