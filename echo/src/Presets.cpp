#include "Presets.h"

#include <map>

namespace ecopresets
{

namespace
{
    enum { MS = 0, S16 = 1 };              // tempo in millisecondi o in sedicesimi
    constexpr float open = 20000.0f;       // tono aperto

    // Indici del selettore del tempo in sedicesimi (eco::syncValue16):
    //  0 1/32 (½/16)   1 terzina di sedicesimo (⅔/16)   2 1/16   3 terzina di croma (1⅓/16)
    //  4 1½/16   5 croma (2/16)   6 terzina di quarto (2⅔/16)   7 croma puntata (3/16)
    //  8 quarto (4/16)   9 terzina di minima (5⅓/16)   10 quarto puntato (6/16)
    //  11 minima (8/16)   12 minima puntata (12/16)   13 una battuta (16/16)
    struct Preset
    {
        const char* group;
        const char* name;
        const char* description;
        int   mode;
        float timeMs;
        int   sync;
        bool  head1, head2, head3;
        float feedback;     // %
        float wow;          // %
        float randomness;   // %
        float saturation;   // %
        float toneHz;       // 20000 = aperto
        // righe (nullptr: vuota, come all'inizio)
        const char* times;
        const char* heads;
    };

    // Valori scritti a mano e poi controllati suonandoli su chitarra, voce sintetica, batteria
    // e un seno puro, con il mix di partenza (30%): con un ingresso a -9 dBFS di picco nessun
    // preset supera -3 dBFS. L'indice 0 e' l'impostazione di partenza del plugin: non spostarlo.
    // Valori di partenza: tempo in sedicesimi, 3/16, 375 ms, testina 1, retroazione 40%,
    // wow 15%, casualita' 0, saturazione 25%, tono 4 kHz, righe vuote.
    const Preset presets[] = {
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", "the starting values: dotted eighth, one head, feedback at 40%",
          S16, 375.0f, 7, true, false, false, 40.0f, 15.0f, 0.0f, 25.0f, 4000.0f, nullptr, nullptr },
        { "Basic", "Eighth", "a repeat on every eighth, bright, dying out in a few bars",
          S16, 375.0f, 5, true, false, false, 35.0f, 10.0f, 0.0f, 20.0f, 6000.0f, nullptr, nullptr },
        { "Basic", "Quarter", "a repeat on every beat, with the starting tape colour",
          S16, 375.0f, 8, true, false, false, 40.0f, 12.0f, 0.0f, 25.0f, 4000.0f, nullptr, nullptr },
        { "Basic", "Quarter triplet", "quarter-triplet repeats over a song in four: the rhythm sways",
          S16, 375.0f, 6, true, false, false, 35.0f, 10.0f, 0.0f, 20.0f, 5000.0f, nullptr, nullptr },
        { "Basic", "Distant half note", "repeats on every half note, dark, coming back from afar",
          S16, 375.0f, 11, true, false, false, 45.0f, 15.0f, 0.0f, 25.0f, 3000.0f, nullptr, nullptr },
        { "Basic", "Three heads", "eighth, quarter and dotted quarter together: a dense, full echo",
          S16, 375.0f, 5, true, true, true, 30.0f, 12.0f, 0.0f, 25.0f, 4500.0f, nullptr, nullptr },

        // ------------------------------------------------------------------ Slap e singole
        { "Slap and singles", "Slapback", "a single repeat at 110 ms, warm: the rockabilly voice or guitar",
          MS, 110.0f, 7, true, false, false, 0.0f, 5.0f, 0.0f, 30.0f, 5000.0f, nullptr, nullptr },
        { "Slap and singles", "Tight slap", "one repeat at 70 ms, bright: widens without being heard as an echo",
          MS, 70.0f, 7, true, false, false, 0.0f, 3.0f, 0.0f, 15.0f, 8000.0f, nullptr, nullptr },
        { "Slap and singles", "Doubling", "32 ms with lots of wow: the sound doubles like a second take",
          MS, 32.0f, 7, true, false, false, 0.0f, 35.0f, 30.0f, 10.0f, 12000.0f, nullptr, nullptr },
        { "Slap and singles", "Single echo", "a single repeat after a beat, no tail",
          S16, 375.0f, 8, true, false, false, 0.0f, 10.0f, 0.0f, 20.0f, 3500.0f, nullptr, nullptr },
        { "Slap and singles", "Two echoes", "two repeats, after a dotted eighth and after a dotted quarter, then stop",
          S16, 375.0f, 7, true, true, false, 0.0f, 10.0f, 0.0f, 20.0f, 4000.0f, nullptr, nullptr },
        { "Slap and singles", "Bar echo", "the phrase comes back once, one bar later, darkened",
          S16, 375.0f, 13, true, false, false, 0.0f, 12.0f, 0.0f, 15.0f, 3000.0f, nullptr, nullptr },

        // ------------------------------------------------------------------ Rock
        { "Rock", "Rock dotted eighth", "dotted eighth with two heads and high saturation: the rhythm guitar doubles the notes",
          S16, 375.0f, 7, true, true, false, 40.0f, 5.0f, 0.0f, 45.0f, 7000.0f, nullptr, nullptr },
        { "Rock", "Dotted heads 1 and 3", "heads 1 and 3: repeats at 3/16 and 9/16 interlocking with the drums",
          S16, 375.0f, 7, true, false, true, 40.0f, 8.0f, 0.0f, 30.0f, 5000.0f, nullptr, nullptr },
        { "Rock", "Gallop", "heads 2 and 3 at one sixteenth: two close repeats, like a gallop",
          S16, 375.0f, 2, false, true, true, 25.0f, 5.0f, 0.0f, 30.0f, 5000.0f, nullptr, nullptr },
        { "Rock", "Rolling sixteenths", "one sixteenth with high feedback: every note rolls into a dark trail",
          S16, 375.0f, 2, true, false, false, 65.0f, 10.0f, 0.0f, 40.0f, 3000.0f, nullptr, nullptr },
        { "Rock", "Heavy triplets", "quarter triplet with two heads and saturation: a riff becomes a gallop ride",
          S16, 375.0f, 6, true, true, false, 35.0f, 8.0f, 0.0f, 45.0f, 4000.0f, nullptr, nullptr },

        // ------------------------------------------------------------------ Poliritmi
        { "Polyrhythms", "Three against four", "row 3 3 3 3 4: heads 1 and 2 alternate in groups of three sixteenths",
          S16, 375.0f, 7, true, false, false, 30.0f, 8.0f, 0.0f, 20.0f, 5000.0f, "3 3 3 3 4", "1 2 1 2 s" },
        { "Polyrhythms", "Five and six", "row 5 5 6 on the quarter: the bar splits into three unequal parts",
          S16, 375.0f, 8, true, false, false, 35.0f, 8.0f, 0.0f, 20.0f, 4500.0f, "5 5 6", "1 2 1+2" },
        { "Polyrhythms", "Clave", "row 3 3 4 2 4 on the eighth: the repeats follow a clave",
          S16, 375.0f, 5, true, false, false, 30.0f, 8.0f, 0.0f, 25.0f, 5000.0f, "3 3 4 2 4", "1 2 1 3 1+2" },
        { "Polyrhythms", "Heads in turn", "one step every beat and three head entries: the cycle lasts three beats over a bar in four",
          S16, 375.0f, 7, true, false, false, 35.0f, 10.0f, 0.0f, 25.0f, 4500.0f, "4", "1 2 3" },
        { "Polyrhythms", "Breath", "two beats with the heads and a half note without: the echo comes in and stops",
          S16, 375.0f, 8, true, false, false, 40.0f, 10.0f, 0.0f, 25.0f, 4000.0f, "4 4 8s", "1+2 3" },

        // ------------------------------------------------------------------ Nastro
        { "Tape", "Worn tape", "lots of wow, randomness and saturation: an old wobbling tape",
          S16, 375.0f, 8, true, false, false, 55.0f, 60.0f, 40.0f, 50.0f, 2500.0f, nullptr, nullptr },
        { "Tape", "Cassette", "280 ms with wow at max: the repeats go out of tune like a cassette",
          MS, 280.0f, 7, true, false, false, 40.0f, 80.0f, 60.0f, 40.0f, 3500.0f, nullptr, nullptr },
        { "Tape", "Dark and distant", "dotted quarter with two heads and the tone at 1.2 kHz: the repeats get lost in the dark",
          S16, 375.0f, 10, true, true, false, 70.0f, 30.0f, 20.0f, 20.0f, 1200.0f, nullptr, nullptr },
        { "Tape", "Saturated", "eighth with saturation at 85%: every pass gets a little dirtier",
          S16, 375.0f, 5, true, false, false, 50.0f, 10.0f, 0.0f, 85.0f, 5000.0f, nullptr, nullptr },
        { "Tape", "Self-oscillation", "feedback at 105%: the tape runs on its own, held by the limiter",
          S16, 375.0f, 7, true, false, false, 105.0f, 20.0f, 0.0f, 40.0f, 3000.0f, nullptr, nullptr },

        // ------------------------------------------------------------------ Glitch e pulsazioni
        { "Glitches and pulses", "Metallic thirty-seconds", "a thirty-second with no filter and no wow: a precise metallic trail",
          S16, 375.0f, 0, true, false, false, 70.0f, 0.0f, 0.0f, 0.0f, open, nullptr, nullptr },
        { "Glitches and pulses", "250 ms pulse", "250 ms clean and regular, off the song's grid",
          MS, 250.0f, 7, true, false, false, 50.0f, 0.0f, 0.0f, 0.0f, open, nullptr, nullptr },
        { "Glitches and pulses", "Comb", "23 ms with feedback at 85%: the echo becomes a pitch, like a comb filter",
          MS, 23.0f, 7, true, false, false, 85.0f, 0.0f, 0.0f, 0.0f, open, nullptr, nullptr },
        { "Glitches and pulses", "Click grid", "sixteenth with a dense row of heads and rests: the hits become scattered clicks",
          S16, 375.0f, 2, true, false, false, 20.0f, 0.0f, 0.0f, 10.0f, open, "1 1 2 1 3s 4 4s", "1 2 1+2 3 s" },
        { "Glitches and pulses", "Stammer", "thirty-second on only in the first steps of the bar: the attack stammers",
          S16, 375.0f, 0, true, false, false, 30.0f, 0.0f, 0.0f, 15.0f, 12000.0f, "1/2 1/2 1/2 1/2 2 4s 8s", nullptr },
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
        { "Croma", "Eighth" },
        { "Quarto", "Quarter" },
        { "Terzina di quarto", "Quarter triplet" },
        { "Minima lontana", "Distant half note" },
        { "Tre testine", "Three heads" },
        { "Slap e singole", "Slap and singles" },
        { "Slap stretto", "Tight slap" },
        { "Raddoppio", "Doubling" },
        { "Una sola eco", "Single echo" },
        { "Due echi", "Two echoes" },
        { "Eco in battuta", "Bar echo" },
        { "Croma puntata rock", "Rock dotted eighth" },
        { "Testine 1 e 3 puntate", "Dotted heads 1 and 3" },
        { "Galoppo", "Gallop" },
        { "Sedicesimi rotolanti", "Rolling sixteenths" },
        { "Terzine pesanti", "Heavy triplets" },
        { "Poliritmi", "Polyrhythms" },
        { "Tre contro quattro", "Three against four" },
        { "Cinque e sei", "Five and six" },
        { "Testine a turno", "Heads in turn" },
        { "Respiro", "Breath" },
        { "Nastro", "Tape" },
        { "Nastro consumato", "Worn tape" },
        { "Cassetta", "Cassette" },
        { "Scuro e lontano", "Dark and distant" },
        { "Saturo", "Saturated" },
        { "Autooscillazione", "Self-oscillation" },
        { "Glitch e pulsazioni", "Glitches and pulses" },
        { "Trentaduesimi metallici", "Metallic thirty-seconds" },
        { "Pettine", "Comb" },
        { "Griglia di click", "Click grid" },
        { "Balbuzie", "Stammer" }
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
    const char* t = which == times ? p->times : p->heads;
    return t != nullptr ? juce::String::fromUTF8 (t) : defaultText;
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Ogni preset scrive tutti i parametri del suono.
    std::map<juce::String, float> target;
    target["timeMode"]   = (float) preset->mode;
    target["timeMs"]     = preset->timeMs;
    target["time16"]     = (float) preset->sync;
    target["head1"]      = preset->head1 ? 1.0f : 0.0f;
    target["head2"]      = preset->head2 ? 1.0f : 0.0f;
    target["head3"]      = preset->head3 ? 1.0f : 0.0f;
    target["feedback"]   = preset->feedback;
    target["wow"]        = preset->wow;
    target["randomness"] = preset->randomness;
    target["saturation"] = preset->saturation;
    target["tone"]       = preset->toneHz;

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

} // namespace ecopresets
