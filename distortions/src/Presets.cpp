#include "Presets.h"

#include <map>

namespace distpresets
{

namespace
{
    enum { H = 0, X = 1, F = 2, P = 3 };   // armoniche, crossover, ripiegamento, fase
    constexpr float open = 20000.0f;       // tono aperto

    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int   type;
        float amount;        // %
        float thresholdDb;   // crossover
        int   folds;         // ripiegamento
        float symmetry;      // ripiegamento, %
        float colourHz;      // fase
        float toneHz;        // 20000 = aperto
        bool  pattern;       // quantita' a pattern
        bool  follow;        // segue la nota
        float curveMs;
        // testi (nullptr: testo di partenza)
        const char* harmonics;
        const char* times;
        const char* amounts;
        const char* curve;
    };

    // Valori scritti a mano e poi controllati suonandoli su chitarra, basso, batteria e un
    // seno puro, con la compensazione accesa (come all'inizio): con un ingresso a -9 dBFS
    // di picco nessun preset supera -3 dBFS. L'indice 0 e' l'impostazione di partenza del
    // plugin: non spostarlo. Valori di partenza: quantita' 50, soglia -30 dB, 2 pieghe,
    // simmetria 0, colore 300 Hz, curva 400 ms, tono aperto.
    const Preset presets[] = {
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: second and third harmonic at half amount",
          H, 50.0f, -30.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Basic", "Warm octave", "only the second harmonic, a little: the sound warms up without getting dirty",
          H, 35.0f, -30.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, "2", nullptr, nullptr, nullptr },
        { "Basic", "Even harmonics", "second, fourth and sixth harmonic: a sweet open sound, like a tube",
          H, 50.0f, -30.0f, 2, 0.0f, 300.0f, 12000.0f, false, false, 400.0f, "2 4:-3 6:-9", nullptr, nullptr, nullptr },
        { "Basic", "Square odds", "falling odd harmonics and tone at 9 kHz: a sine gets close to a square wave",
          H, 28.0f, -30.0f, 2, 0.0f, 300.0f, 9000.0f, false, false, 400.0f, "3:-3 5:-9 7:-13 9:-17", nullptr, nullptr, nullptr },
        { "Basic", "Light phase", "the sound moves its own delay a little: bent timbre without saturating",
          P, 35.0f, -30.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },

        // ------------------------------------------------------------------ Seni puri
        { "Pure sines", "Bell on the sine", "fifth, seventh and ninth harmonic: a sine becomes a glass bell",
          H, 60.0f, -30.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, "5:-6 7:-8 9:-12", nullptr, nullptr, nullptr },
        { "Pure sines", "Harmonic organ", "the harmonics from the second to the eighth like the stops of an organ",
          H, 22.0f, -30.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, "2:-3 3:-5 4:-9 6:-12 8:-15", nullptr, nullptr, nullptr },
        { "Pure sines", "Crumbling sine", "strong crossover: the zero crossings break, the sine becomes grainy",
          X, 100.0f, -18.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Pure sines", "Folded sine", "three symmetric folds: high shiny harmonics grow from the sine",
          F, 45.0f, -30.0f, 3, 0.0f, 300.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Pure sines", "Wobbling sine", "phase with very low colour: the pitch sways slowly, like tape",
          P, 80.0f, -30.0f, 2, 0.0f, 15.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },

        // ------------------------------------------------------------------ Rock
        { "Rock", "Thick guitar", "strong third harmonic, a little second and fifth, tone at 8 kHz: full rhythm guitar",
          H, 30.0f, -30.0f, 2, 0.0f, 300.0f, 8000.0f, false, false, 400.0f, "2:-8 3:-3 5:-9", nullptr, nullptr, nullptr },
        { "Rock", "Biting bass", "one asymmetric fold and tone at 2.5 kHz: the bass growls and cuts through the guitars",
          F, 35.0f, -30.0f, 1, 30.0f, 300.0f, 2500.0f, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Rock", "Folded fuzz", "four slightly asymmetric folds and tone at 5 kHz: a hard fuzz",
          F, 80.0f, -30.0f, 4, 25.0f, 300.0f, 5000.0f, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Rock", "Fat drums", "second and fourth harmonic and tone at 3.5 kHz on the drums: fuller, darker hits",
          H, 45.0f, -30.0f, 2, 0.0f, 300.0f, 3500.0f, false, false, 400.0f, "2:-2 4:-8", nullptr, nullptr, nullptr },
        { "Rock", "Crumbling chords", "crossover: the attacks pass clean, the chord tails break up",
          X, 85.0f, -26.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Rock", "Dirty octave", "one very asymmetric fold: the octave rises and the sound gets dirty like an octaver",
          F, 60.0f, -30.0f, 1, 60.0f, 300.0f, 8000.0f, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },

        // ------------------------------------------------------------------ Ritmi
        { "Rhythms", "Eighths on and off", "odd harmonics on one eighth, nothing on the next",
          H, 42.0f, -30.0f, 2, 0.0f, 300.0f, open, true, false, 400.0f, "3:-2 5:-8", "2", "100 0", nullptr },
        { "Rhythms", "Rising sixteenths", "folds growing on every sixteenth in a cycle of five: it shifts across the bar",
          F, 40.0f, -30.0f, 3, 0.0f, 300.0f, open, true, false, 400.0f, nullptr, "1", "0 25 50 75 100", nullptr },
        { "Rhythms", "Fold triplets", "five folds in triplet eighths: strong, half, nothing",
          F, 80.0f, -30.0f, 5, 0.0f, 300.0f, open, true, false, 400.0f, nullptr, "2t 2t 2t", "100 40 0", nullptr },
        { "Rhythms", "Glide over the bar", "over one bar the harmonic glides up from clean to full, then starts again",
          H, 60.0f, -30.0f, 2, 0.0f, 300.0f, open, true, false, 400.0f, "2:-3 3:-4 5:-10", "16", "0 100~", nullptr },
        { "Rhythms", "Clean on the downbeat", "the downbeat of every beat stays clean, the second eighth is distorted",
          H, 45.0f, -30.0f, 2, 0.0f, 300.0f, open, true, false, 400.0f, "2 3:-3", "2s 2", "100", nullptr },
        { "Rhythms", "Three three two", "crossover on 3, 3 and 2 sixteenths with three different amounts",
          X, 100.0f, -20.0f, 2, 0.0f, 300.0f, open, true, false, 400.0f, nullptr, "3 3 2", "100 30 70", nullptr },

        // ------------------------------------------------------------------ Click e glitch
        { "Clicks and glitches", "Fine grain", "crossover with low threshold: a grain of clicks stays on the dying sounds",
          X, 100.0f, -40.0f, 2, 0.0f, 300.0f, open, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Clicks and glitches", "Asymmetric folds", "eight very asymmetric folds: a digital sound all edges",
          F, 100.0f, -30.0f, 8, 80.0f, 300.0f, 9000.0f, false, false, 400.0f, nullptr, nullptr, nullptr, nullptr },
        { "Clicks and glitches", "Broken thirty-seconds", "folds in thirty-seconds with holes: the sound jerks like a broken file",
          F, 100.0f, -30.0f, 6, 40.0f, 300.0f, open, true, false, 400.0f, nullptr, "1/2", "100 0 60 0 100 30", nullptr },
        { "Clicks and glitches", "Trembling phase", "full phase on alternate sixteenths: the timbre trembles in time",
          P, 100.0f, -30.0f, 2, 0.0f, 2000.0f, open, true, false, 400.0f, nullptr, "1", "100 0", nullptr },
        { "Clicks and glitches", "Harmonic whistles", "seventh and ninth harmonic in bursts: high whistles over the sound",
          H, 60.0f, -30.0f, 2, 0.0f, 300.0f, open, true, false, 400.0f, "7:-3 9:-6", "1/2 1/2 1", "100 0 50", nullptr },

        // ------------------------------------------------------------------ Segue la nota
        { "Follows the note", "Dirty attack", "at every attack the sound starts distorted and cleans up in 300 ms",
          H, 60.0f, -30.0f, 2, 0.0f, 300.0f, open, false, true, 300.0f, "2:-3 3:-4 5:-10", nullptr, nullptr, "0:1 0.15:0.3 1:0" },
        { "Follows the note", "Breaking tail", "the attack stays clean, the tail crumbles more and more in just over a second",
          X, 100.0f, -24.0f, 2, 0.0f, 300.0f, open, false, true, 1200.0f, nullptr, nullptr, nullptr, "0:0 0.5:0.3 1:1" },
        { "Follows the note", "Swelling note", "five slightly asymmetric folds arriving after the attack: the note opens while it plays",
          F, 75.0f, -30.0f, 5, 20.0f, 300.0f, open, false, true, 600.0f, nullptr, nullptr, nullptr, "0:0 0.3:1 1:1" },
        { "Follows the note", "Phase breath", "the phase rises and falls over two seconds on every held note",
          P, 90.0f, -30.0f, 2, 0.0f, 120.0f, open, false, true, 2000.0f, nullptr, nullptr, nullptr, "0:0 0.5:1 1:0" },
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
        { "Ottava calda", "Warm octave" },
        { "Armoniche pari", "Even harmonics" },
        { "Dispari quadre", "Square odds" },
        { "Fase leggera", "Light phase" },
        { "Seni puri", "Pure sines" },
        { "Campana sul seno", "Bell on the sine" },
        { "Organo di armoniche", "Harmonic organ" },
        { "Seno sgretolato", "Crumbling sine" },
        { "Seno ripiegato", "Folded sine" },
        { "Seno che oscilla", "Wobbling sine" },
        { "Chitarra spessa", "Thick guitar" },
        { "Basso con morso", "Biting bass" },
        { "Fuzz ripiegato", "Folded fuzz" },
        { "Batteria grassa", "Fat drums" },
        { "Accordi che si sgretolano", "Crumbling chords" },
        { "Ottava sporca", "Dirty octave" },
        { "Ritmi", "Rhythms" },
        { "Crome accese e spente", "Eighths on and off" },
        { "Sedicesimi in salita", "Rising sixteenths" },
        { "Terzine di pieghe", "Fold triplets" },
        { "Scivolata in battuta", "Glide over the bar" },
        { "Pulito sul battere", "Clean on the downbeat" },
        { "Tre tre due", "Three three two" },
        { "Click e glitch", "Clicks and glitches" },
        { "Grana fine", "Fine grain" },
        { "Pieghe asimmetriche", "Asymmetric folds" },
        { "Trentaduesimi rotti", "Broken thirty-seconds" },
        { "Fase che trema", "Trembling phase" },
        { "Fischi di armoniche", "Harmonic whistles" },
        { "Segue la nota", "Follows the note" },
        { "Attacco sporco", "Dirty attack" },
        { "Coda che si rompe", "Breaking tail" },
        { "Nota che si gonfia", "Swelling note" },
        { "Respiro di fase", "Phase breath" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetText (int index, Text which, const juce::String& defaultText)
{
    const auto* p = find (index);
    if (p == nullptr)
        return defaultText;
    const char* t = which == harmonics ? p->harmonics
                  : which == times ? p->times
                  : which == amounts ? p->amounts
                  : p->curve;
    return t != nullptr ? juce::String::fromUTF8 (t) : defaultText;
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono.
    std::map<juce::String, float> target;
    target["type"]       = (float) preset->type;
    target["amount"]     = preset->amount;
    target["threshold"]  = preset->thresholdDb;
    target["folds"]      = (float) preset->folds;
    target["symmetry"]   = preset->symmetry;
    target["colour"]     = preset->colourHz;
    target["tone"]       = preset->toneHz;
    target["amountMode"] = preset->pattern ? 1.0f : 0.0f;
    target["follow"]     = preset->follow ? 1.0f : 0.0f;
    target["curveMs"]    = preset->curveMs;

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

} // namespace distpresets
