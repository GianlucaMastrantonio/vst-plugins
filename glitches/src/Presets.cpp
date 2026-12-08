#include "Presets.h"

#include <map>

namespace erroripresets
{

namespace
{
    // Passo della griglia: 0 = 1/16, 1 = 1/32, 2 = 1/64.
    // Pesi in %: salto, loop, buco, bit, nessuno (contano solo con la casualita').
    // Durate di loop, buco e bit in passi della griglia; il salto dura scatti x frammento.
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int   grid;
        float randomness;     // %
        float fadeMs;         // 0 = tagli netti
        float weights[5];     // %
        float skipFragMs;
        int   skipRepeats;
        float loopFragMs;
        float loopSteps;
        float holeSteps;
        float bitSteps;
        float bitAmount;      // %
        const char* sequence;
    };

    // Valori scritti a mano e poi controllati suonandoli su chitarra, batteria, voce
    // sintetica e un seno puro: con un ingresso a -9 dBFS di picco nessun preset supera
    // -3 dBFS. Il preset non tocca Originale ed Errori (0 dB di partenza).
    // L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    const Preset presets[] = {
        // TABELLA-INIZIO
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: skip, hole, loop and bit in eight sixteenth steps",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "skip - - hole loop - bit -" },
        { "Basic", "One skip per bar", "a CD skipping just once, on the third beat: it jumps back 150 ms twice",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 150.0f, 2, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "- - - - - - - - skip - - - - - - -" },
        { "Basic", "Skipping CD", "90 ms skips repeated three times, three per bar, like a scratched disc",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 90.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "skip - - - - - skip - - - skip - - - - -" },
        { "Basic", "Loops on the beat", "on every beat a 25 ms fragment repeated for a sixteenth",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 25.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "loop - - -" },
        { "Basic", "Offbeat bits", "on the offbeat of every beat the sound loses bits for a sixteenth",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "- - bit -" },
        { "Basic", "Offbeat holes", "a sixteenth of silence on the offbeat of every beat: a rhythmic gate",
          0, 0.0f, 2.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 1.0f, 1.0f, 60.0f,
          "- - hole -" },
        // ------------------------------------------------------------------ Click e microtagli
        { "Clicks and micro cuts", "Micro cuts", "hard 1/64 cuts on a thirty-second grid, no fade: every cut clicks",
          1, 0.0f, 0.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "hole - - - - - hole - - hole - - - - - -" },
        { "Clicks and micro cuts", "Sixteenth clicks", "on every sixteenth an 8 ms hole with no fade: a row of regular clicks",
          2, 0.0f, 0.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.25f, 1.0f, 60.0f,
          "hole - - -" },
        { "Clicks and micro cuts", "Punctuation", "a few very short cuts and bits scattered over a bar on a 1/64 grid",
          2, 0.0f, 0.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 0.5f, 80.0f,
          "hole - - - - - bit - - - - - - - - - - - - - - - hole - - - - - - - - - - - - - - - - - hole - - - - - bit - - - - - - - - - - - hole - - - - -" },
        { "Clicks and micro cuts", "Digital grain", "short dense bits on a 1/64 grid: the sound turns grainy",
          2, 0.0f, 0.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 0.5f, 85.0f,
          "bit - bit - - bit - -" },
        { "Clicks and micro cuts", "Dust", "random micro cuts and very short bits, like dust on the signal",
          1, 40.0f, 0.0f, { 0.0f, 0.0f, 60.0f, 20.0f, 100.0f }, 40.0f, 3, 20.0f, 1.0f, 0.25f, 0.5f, 70.0f,
          "-" },
        // ------------------------------------------------------------------ Rock
        { "Rock", "End-of-bar stutter", "the last beat of the bar gets stuck on a 30 ms fragment",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 30.0f, 4.0f, 0.5f, 1.0f, 60.0f,
          "- - - - - - - - - - - - loop - - -" },
        { "Rock", "Loop roll", "the last beat becomes a roll: a new loop on every thirty-second",
          1, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 30.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "- - - - - - - - - - - - - - - - - - - - - - - - loop loop loop loop loop loop loop loop" },
        { "Rock", "Sixteenth gate", "every other sixteenth: the guitar becomes a square tremolo",
          0, 0.0f, 2.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 1.0f, 1.0f, 60.0f,
          "- hole" },
        { "Rock", "Broken riff", "120 ms skips and a hole: the riff breaks twice per bar",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 120.0f, 2, 20.0f, 1.0f, 1.0f, 1.0f, 60.0f,
          "- - - - skip - - - - - - - skip - hole -" },
        { "Rock", "Broken drums", "loop, hole and skip wedged into the bar: a broken groove",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 60.0f, 2, 40.0f, 1.0f, 1.0f, 1.0f, 60.0f,
          "- - loop - - hole - - - - loop - skip - - -" },
        { "Rock", "Double hit", "on the second sixteenth of every beat the last 120 ms come back: every hit on the beat repeats",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 120.0f, 1, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "- skip - -" },
        // ------------------------------------------------------------------ Loop e balbettii
        { "Loops and stutters", "Stutter", "a 12 ms fragment repeated for two sixteenths, twice per bar",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 12.0f, 2.0f, 0.5f, 1.0f, 60.0f,
          "- - loop - - - - - - - loop - - - - -" },
        { "Loops and stutters", "Buzz", "a 5 ms loop that becomes a buzzing note, on the last sixteenth of every beat",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 5.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "- - - loop - - - loop" },
        { "Loops and stutters", "Frozen note", "at the start of the bar 50 ms frozen for half a bar",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 50.0f, 8.0f, 0.5f, 1.0f, 60.0f,
          "loop - - - - - - - - - - - - - - -" },
        { "Loops and stutters", "1/64 grains", "on every eighth an 8 ms loop a sixteenth long, on a 1/64 grid: a metallic grain",
          2, 0.0f, 0.5f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 8.0f, 4.0f, 0.5f, 1.0f, 60.0f,
          "loop - - - - - - -" },
        { "Loops and stutters", "Long jump", "once per bar the disc jumps back 200 ms four times",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 200.0f, 4, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "skip - - - - - - - - - - - - - - -" },
        // ------------------------------------------------------------------ Bit e degrado
        { "Bits and decay", "Light bits", "the sound loses a few bits continuously: a light, constant dirt",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 2.0f, 30.0f,
          "bit - bit -" },
        { "Bits and decay", "Destroyed bits", "twice per bar two sixteenths with maximum degradation",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 2.0f, 100.0f,
          "bit - - - - - - - bit - - - - - - -" },
        { "Bits and decay", "Broken radio", "strong bits in a three plus three plus two rhythm, like a crackling radio",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 75.0f,
          "bit - - bit - - bit -" },
        { "Bits and decay", "Eight bit", "every other beat at low resolution, in whole blocks",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 4.0f, 55.0f,
          "bit - - - - - - -" },
        { "Bits and decay", "Bits on the tail", "at the end of the bar three heavily degraded sixteenths",
          0, 0.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 3.0f, 90.0f,
          "- - - - - - - - - - - - - bit - -" },
        // ------------------------------------------------------------------ Caso
        { "Random", "Light random", "about one step in six becomes a glitch chosen by the weights",
          0, 25.0f, 1.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 50.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "- - - -" },
        { "Random", "Dense random", "on a thirty-second grid more than half the steps become a glitch chosen by the weights",
          1, 70.0f, 0.5f, { 30.0f, 30.0f, 10.0f, 30.0f, 20.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "-" },
        { "Random", "Random skips", "only skips, now and then, of variable length",
          0, 30.0f, 1.0f, { 100.0f, 0.0f, 0.0f, 0.0f, 100.0f }, 70.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "-" },
        { "Random", "Total glitch", "almost every thirty-second is a random glitch, no fade",
          1, 100.0f, 0.0f, { 25.0f, 25.0f, 25.0f, 25.0f, 10.0f }, 40.0f, 3, 20.0f, 1.0f, 0.5f, 1.0f, 60.0f,
          "-" },
        { "Random", "Random holes", "about one step in six disappears for a sixteenth, like a signal coming and going",
          0, 35.0f, 1.0f, { 0.0f, 0.0f, 100.0f, 0.0f, 100.0f }, 40.0f, 3, 20.0f, 1.0f, 1.0f, 1.0f, 60.0f,
          "-" },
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
        { "Un salto per battuta", "One skip per bar" },
        { "CD che salta", "Skipping CD" },
        { "Loop sui quarti", "Loops on the beat" },
        { "Bit sui levare", "Offbeat bits" },
        { "Buchi in levare", "Offbeat holes" },
        { "Click e microtagli", "Clicks and micro cuts" },
        { "Microtagli", "Micro cuts" },
        { "Click a sedicesimi", "Sixteenth clicks" },
        { "Punteggiatura", "Punctuation" },
        { "Grana digitale", "Digital grain" },
        { "Polvere", "Dust" },
        { "Stutter di fine battuta", "End-of-bar stutter" },
        { "Rullata di loop", "Loop roll" },
        { "Gate a sedicesimi", "Sixteenth gate" },
        { "Riff spezzato", "Broken riff" },
        { "Batteria spezzata", "Broken drums" },
        { "Doppio colpo", "Double hit" },
        { "Loop e balbettii", "Loops and stutters" },
        { "Balbettio", "Stutter" },
        { "Ronzio", "Buzz" },
        { "Nota congelata", "Frozen note" },
        { "Scatto lungo", "Long jump" },
        { "Bit e degrado", "Bits and decay" },
        { "Bit leggeri", "Light bits" },
        { "Bit distrutti", "Destroyed bits" },
        { "Radio rotta", "Broken radio" },
        { "Otto bit", "Eight bit" },
        { "Bit sulla coda", "Bits on the tail" },
        { "Caso", "Random" },
        { "Caso leggero", "Light random" },
        { "Caso fitto", "Dense random" },
        { "Salti a caso", "Random skips" },
        { "Glitch totale", "Total glitch" },
        { "Buchi a caso", "Random holes" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetSequence (int index)
{
    const auto* p = find (index);
    return p != nullptr ? juce::String::fromUTF8 (p->sequence) : juce::String();
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono.
    std::map<juce::String, float> target;
    target["grid"]        = (float) preset->grid;
    target["randomness"]  = preset->randomness;
    target["fade"]        = preset->fadeMs;
    target["wSkip"]       = preset->weights[0];
    target["wLoop"]       = preset->weights[1];
    target["wHole"]       = preset->weights[2];
    target["wBits"]       = preset->weights[3];
    target["wNone"]       = preset->weights[4];
    target["skipFrag"]    = preset->skipFragMs;
    target["skipRepeats"] = (float) preset->skipRepeats;
    target["loopFrag"]    = preset->loopFragMs;
    target["loopLen"]     = preset->loopSteps;
    target["holeLen"]     = preset->holeSteps;
    target["bitLen"]      = preset->bitSteps;
    target["bitAmount"]   = preset->bitAmount;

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

} // namespace erroripresets
