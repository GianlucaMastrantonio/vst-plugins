#include "Presets.h"
#include "SoundParams.h"

#include <functional>
#include <map>

namespace impulsi
{

namespace
{
    struct Override { const char* id; float value; };
    struct Preset
    {
        const char* group;
        const char* name;
        const char* seq[3];          // Impulsi, deboli, forti
        int quantize;                // Risposta: 0 spenta, 1 1/8, 2 1/16, 3 1/32
        const char* description;
        std::initializer_list<Override> values;
    };

    // Valori scritti a mano e poi controllati suonandoli: ogni preset suonato a
    // sedicesimi a 120 bpm sta fra -6 e -3 dBFS di picco prima del limitatore.
    // Gli indici 0..3 sono i preset della 0.2 e 0.3 (Iniziale e i tre rock): non spostarli.
    const Preset presets[] = {
        // ------------------------------------------------------------------ Base
        { "Basic", "Initial", { "click ping click sub", "click ping click digital", "sub ping" }, 0,
          "the plugin's starting values", {} },

        // ------------------------------------------------------------------ Rock
        { "Rock", "Rock, high pings", { "ping click click click", "click", "ping" }, 0,
          "pings at 9.5 kHz and short clicks over guitars and drums",
          { { "tune", 0 }, { "saturation", 20 },
            { "ping_pitch", 9500 }, { "ping_dur", 70 }, { "ping_chr", 3 }, { "ping_level", -4 }, { "ping_pan", 0.3f },
            { "click_pitch", 11000 }, { "click_dur", 6 }, { "click_chr", 0.3f }, { "click_level", -6 }, { "click_pan", -0.3f } } },
        { "Rock", "Rock, clicks on the eighths", { "click", "click", "click ping" }, 1,
          "hard clicks at 8 kHz, in Response quantized to the eighths",
          { { "tune", 0 }, { "saturation", 30 },
            { "click_pitch", 8000 }, { "click_dur", 12 }, { "click_chr", 0.45f }, { "click_level", -3 },
            { "ping_pitch", 12000 }, { "ping_dur", 40 }, { "ping_level", -10 }, { "ping_pan", 0.2f } } },
        { "Rock", "Rock, ping and noise", { "ping noise noise noise", "rumore", "ping" }, 0,
          "a ping at 7 kHz and three noise hits at 9 kHz",
          { { "tune", 0 }, { "saturation", 15 },
            { "ping_pitch", 7000 }, { "ping_dur", 110 }, { "ping_chr", 5 }, { "ping_level", -5 }, { "ping_pan", -0.25f },
            { "rumore_pitch", 9000 }, { "rumore_dur", 18 }, { "rumore_chr", 0.2f }, { "rumore_level", -4 }, { "rumore_pan", 0.25f } } },
        { "Rock", "Rock, click hi-hat", { "click click click noise", "click", "rumore" }, 2,
          "clicks at 9 kHz like a closed hi-hat, noise like an open hi-hat",
          { { "tune", 0 }, { "saturation", 25 },
            { "click_pitch", 9000 }, { "click_dur", 4 }, { "click_chr", 0.15f }, { "click_level", 0 }, { "click_pan", 0.2f },
            { "rumore_pitch", 11000 }, { "rumore_dur", 45 }, { "rumore_chr", 0.7f }, { "rumore_level", -3 }, { "rumore_pan", 0.2f } } },
        { "Rock", "Rock, sub and click", { "sub click click click", "click", "sub" }, 2,
          "a sub hit at 52 Hz and three clicks, to put under the kick",
          { { "tune", 0 }, { "saturation", 20 },
            { "sub_pitch", 52 }, { "sub_dur", 300 }, { "sub_chr", 18 }, { "sub_level", 0 },
            { "click_pitch", 7000 }, { "click_dur", 5 }, { "click_chr", 0.2f }, { "click_level", 0 } } },
        { "Rock", "Rock, dirty burst", { "burst . click .", "click", "burst" }, 2,
          "saturated bursts at 60 Hz, with a click in between",
          { { "tune", 0 }, { "saturation", 20 },
            { "raffica_dur", 120 }, { "raffica_pitch", 60 }, { "raffica_chr", 0.85f }, { "raffica_level", 0 },
            { "click_pitch", 10000 }, { "click_dur", 5 }, { "click_chr", 0.2f }, { "click_level", 0 } } },
        { "Rock", "Rock, offbeat ping", { ". ping . ping", ". ping", "ping" }, 1,
          "pings at 11 kHz only on the weak beats, in Response on the eighths",
          { { "tune", 0 }, { "saturation", 15 },
            { "ping_pitch", 11000 }, { "ping_dur", 60 }, { "ping_chr", 4 }, { "ping_level", -3.5 }, { "ping_pan", 0.35f } } },

        // ------------------------------------------------------------------ Seni puri
        { "Pure sines", "10 kHz sine", { "ping . . .", "ping", "ping" }, 0,
          "a pure sine at 10 kHz, fixed, every four notes",
          { { "tune", 0 },
            { "ping_pitch", 10000 }, { "ping_dur", 400 }, { "ping_chr", 0 }, { "ping_level", -2.5 } } },
        { "Pure sines", "Sines on the chord", { "ping", "ping", "ping" }, 0,
          "very long pure sines tuned to the notes: the chord notes stay suspended",
          { { "tune", 1 },
            { "ping_dur", 2000 }, { "ping_chr", 0 }, { "ping_level", -7 } } },
        { "Pure sines", "Long sine and sub", { "ping . sub .", "ping", "sub ping" }, 0,
          "a tuned sine and a sub at 52 Hz alternating",
          { { "tune", 1 },
            { "ping_dur", 1500 }, { "ping_chr", 0 }, { "ping_level", -7 },
            { "sub_pitch", 52 }, { "sub_dur", 1200 }, { "sub_chr", 0 }, { "sub_level", -2 } } },
        { "Pure sines", "Bright bells", { "ping ping . ping", "ping", "ping" }, 0,
          "tuned sines starting seven semitones up and dropping at once, like little bells",
          { { "tune", 1 },
            { "ping_dur", 600 }, { "ping_chr", 7 }, { "ping_level", -1.5 } } },
        { "Pure sines", "Sine rain", { "ping", "ping", "ping click" }, 0,
          "high sines changing pitch and position on every note",
          { { "tune", 0 }, { "randomness", 60 },
            { "ping_pitch", 6000 }, { "ping_dur", 200 }, { "ping_chr", 0 }, { "ping_level", -5 }, { "ping_weight", 100 },
            { "click_pitch", 12000 }, { "click_dur", 2 }, { "click_level", -9 }, { "click_weight", 20 },
            { "sub_weight", 0 }, { "rumore_weight", 0 }, { "digitale_weight", 0 }, { "raffica_weight", 0 } } },
        { "Pure sines", "Intermittent sines", { "ping . ping ping . . ping .", "ping .", "ping" }, 0,
          "short sines at 7.8 kHz with the rests making the rhythm",
          { { "tune", 0 },
            { "ping_pitch", 7800 }, { "ping_dur", 90 }, { "ping_chr", 0 }, { "ping_level", -4 }, { "ping_pan", -0.3f } } },

        // ------------------------------------------------------------------ Click e glitch
        { "Clicks and glitches", "Dry clicks", { "click", "click", "click" }, 2,
          "one-millisecond clicks at 3 kHz, dry like a woodblock",
          { { "tune", 0 },
            { "click_pitch", 3000 }, { "click_dur", 1 }, { "click_chr", 0.1f }, { "click_level", 0 } } },
        { "Clicks and glitches", "Resonant clicks", { "click click . click", "click", "click" }, 0,
          "clicks resonating at 2.5 kHz, almost a note",
          { { "tune", 0 },
            { "click_pitch", 2500 }, { "click_dur", 60 }, { "click_chr", 0.85f }, { "click_level", -1 } } },
        { "Clicks and glitches", "Digital glitch", { "digital . digital digital", "digitale", "digitale" }, 2,
          "short dirty digital hits at 3 kHz",
          { { "tune", 0 },
            { "digitale_pitch", 3000 }, { "digitale_dur", 25 }, { "digitale_chr", 0.9f }, { "digitale_level", 0 } } },
        { "Clicks and glitches", "Random glitches", { "click digital . noise", "click digital", "noise burst" }, 0,
          "click, digital and noise chosen at random on every note",
          { { "tune", 0 }, { "randomness", 70 },
            { "click_pitch", 10000 }, { "click_dur", 3 }, { "click_level", -3 }, { "click_weight", 60 },
            { "digitale_pitch", 2000 }, { "digitale_dur", 30 }, { "digitale_chr", 0.8f }, { "digitale_level", -3 }, { "digitale_weight", 60 },
            { "rumore_pitch", 9000 }, { "rumore_dur", 8 }, { "rumore_chr", 0.3f }, { "rumore_level", -3 }, { "rumore_weight", 40 },
            { "ping_pitch", 9000 }, { "ping_dur", 30 }, { "ping_level", -5 }, { "ping_weight", 20 },
            { "raffica_pitch", 400 }, { "raffica_dur", 40 }, { "raffica_level", -5 }, { "raffica_weight", 30 },
            { "sub_weight", 0 } } },
        { "Clicks and glitches", "Binary code", { "digital digital . digital . digital digital .", "digitale", "digital digital" }, 2,
          "clean digital beeps at 8 kHz, in groups",
          { { "tune", 0 },
            { "digitale_pitch", 8000 }, { "digitale_dur", 15 }, { "digitale_chr", 0.2f }, { "digitale_level", 0 } } },
        { "Clicks and glitches", "Dust", { "noise . noise . . noise . .", "rumore", "noise click" }, 0,
          "grains of noise at 12 kHz scattered across the stereo field",
          { { "tune", 0 }, { "randomness", 30 },
            { "rumore_pitch", 12000 }, { "rumore_dur", 2 }, { "rumore_chr", 0.9f }, { "rumore_level", 0 }, { "rumore_weight", 100 },
            { "click_pitch", 12000 }, { "click_dur", 1 }, { "click_level", -1.5 }, { "click_weight", 50 },
            { "ping_weight", 0 }, { "sub_weight", 0 }, { "digitale_weight", 0 }, { "raffica_weight", 0 } } },

        // ------------------------------------------------------------------ Bassi
        { "Lows", "Sub 52 Hz", { "sub . . .", "sub", "sub" }, 0,
          "a long sub at 52 Hz, almost no drop",
          { { "tune", 0 },
            { "sub_pitch", 52 }, { "sub_dur", 900 }, { "sub_chr", 2 }, { "sub_level", -1.5 } } },
        { "Lows", "Electronic kick", { "sub . . .", ". . . sub", "sub" }, 2,
          "just a kick: sub with a two-octave drop on every beat, in Response on the strong hits and every four weak ones",
          { { "tune", 0 }, { "saturation", 10 },
            { "sub_pitch", 48 }, { "sub_dur", 220 }, { "sub_chr", 24 }, { "sub_level", 0 } } },
        { "Lows", "Heartbeat", { "sub . sub . . . . .", "sub", "sub" }, 0,
          "two close sub hits, like a heartbeat",
          { { "tune", 0 },
            { "sub_pitch", 45 }, { "sub_dur", 400 }, { "sub_chr", 8 }, { "sub_level", -0.5 } } },
        { "Lows", "Sine bass", { "ping", "ping", "ping" }, 0,
          "sines tuned to the notes and saturated, with low notes it becomes a bass you can hear even over the guitars",
          { { "tune", 1 }, { "saturation", 22 },
            { "ping_dur", 450 }, { "ping_chr", 0 }, { "ping_level", 0 } } },
        { "Lows", "Dull thud", { "sub noise . .", "rumore", "sub" }, 0,
          "sub at 38 Hz and a puff of low noise",
          { { "tune", 0 },
            { "sub_pitch", 38 }, { "sub_dur", 500 }, { "sub_chr", 6 }, { "sub_level", -0.5 },
            { "rumore_pitch", 200 }, { "rumore_dur", 60 }, { "rumore_chr", 0.2f }, { "rumore_level", -5.5 } } },

        // ------------------------------------------------------------------ Raffiche
        { "Bursts", "Slow burst", { "burst . . .", "burst", "burst" }, 0,
          "14 clicks per second for almost a second",
          { { "tune", 0 },
            { "raffica_pitch", 14 }, { "raffica_dur", 800 }, { "raffica_chr", 0.7f }, { "raffica_level", 0 } } },
        { "Bursts", "Buzz", { "burst", "burst", "burst" }, 0,
          "dark burst at 140 Hz, it becomes a buzz",
          { { "tune", 0 },
            { "raffica_pitch", 140 }, { "raffica_dur", 300 }, { "raffica_chr", 0.35f }, { "raffica_level", 0 } } },
        { "Bursts", "Engine", { "burst burst", "burst", "burst" }, 0,
          "long saturated burst at 45 Hz",
          { { "tune", 0 }, { "saturation", 12 },
            { "raffica_pitch", 45 }, { "raffica_dur", 600 }, { "raffica_chr", 0.5f }, { "raffica_level", 0 } } },
        { "Bursts", "Click train", { "burst", "burst", "burst" }, 0,
          "very bright click trains at 25 Hz, half a second long, one per note",
          { { "tune", 0 },
            { "raffica_pitch", 25 }, { "raffica_dur", 500 }, { "raffica_chr", 1 }, { "raffica_level", 0 } } },
        { "Bursts", "Burst and ping", { "burst ping . ping", "ping", "burst" }, 0,
          "short burst at 80 Hz and ping at 9 kHz",
          { { "tune", 0 },
            { "raffica_pitch", 80 }, { "raffica_dur", 120 }, { "raffica_chr", 0.8f }, { "raffica_level", 0 },
            { "ping_pitch", 9000 }, { "ping_dur", 80 }, { "ping_chr", 2 }, { "ping_level", 0 } } },
    };
    constexpr int presetCount = (int) (sizeof (presets) / sizeof (presets[0]));

    // Parametri che un preset rimette ai valori iniziali prima di applicarsi.
    void forEachSoundParam (const std::function<void (const juce::String&)>& f)
    {
        for (int s = 0; s < numSounds; ++s)
            for (const char* what : { "dur", "pitch", "chr", "level", "pan", "weight" })
                f (paramId (s, what));
        for (const char* id : { "randomness", "tune", "saturation" })
            f (id);
    }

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
        { "Rock, ping acuti", "Rock, high pings" },
        { "Rock, click sulle crome", "Rock, clicks on the eighths" },
        { "Rock, ping e rumore", "Rock, ping and noise" },
        { "Rock, hi-hat di click", "Rock, click hi-hat" },
        { "Rock, sub e click", "Rock, sub and click" },
        { "Rock, raffica sporca", "Rock, dirty burst" },
        { "Rock, ping in levare", "Rock, offbeat ping" },
        { "Seni puri", "Pure sines" },
        { "Seni sull'accordo", "Sines on the chord" },
        { "Seno lungo e sub", "Long sine and sub" },
        { "Campane chiare", "Bright bells" },
        { "Pioggia di seni", "Sine rain" },
        { "Seni a intermittenza", "Intermittent sines" },
        { "Click e glitch", "Clicks and glitches" },
        { "Click secchi", "Dry clicks" },
        { "Click risonanti", "Resonant clicks" },
        { "Glitch digitale", "Digital glitch" },
        { "colpi digitali corti e sporchi a 3 kHz", "short dirty digital hits at 3 kHz" },
        { "Errori casuali", "Random glitches" },
        { "Codice binario", "Binary code" },
        { "bip digitali a 8 kHz, puliti, a gruppi", "clean digital beeps at 8 kHz, in groups" },
        { "Polvere", "Dust" },
        { "Bassi", "Lows" },
        { "Cassa elettronica", "Electronic kick" },
        { "Battito", "Heartbeat" },
        { "Basso di seni", "Sine bass" },
        { "Colpo sordo", "Dull thud" },
        { "Raffiche", "Bursts" },
        { "Raffica lenta", "Slow burst" },
        { "Ronzio", "Buzz" },
        { "Motore", "Engine" },
        { "Treno di click", "Click train" },
        { "Raffica e ping", "Burst and ping" }
    };
    for (const auto& l : legacy)
        if (name == juce::String::fromUTF8 (l[0]))
            return presetIndex (juce::String::fromUTF8 (l[1]));
    return -1;
}

juce::String presetSequence (int index, int which)
{
    const auto* p = find (index);
    if (p == nullptr) p = &presets[0];
    return juce::String (p->seq[juce::jlimit (0, 2, which)]);
}

void applyPresetParameters (juce::AudioProcessorValueTreeState& apvts, int index, bool risposta)
{
    const auto* preset = find (index);
    if (preset == nullptr)
        return;

    // Valori finali: prima i valori iniziali, poi quelli del preset.
    std::map<juce::String, float> target;
    forEachSoundParam ([&] (const juce::String& id)
    {
        if (auto* p = apvts.getParameter (id))
            target[id] = p->getDefaultValue();
    });
    if (risposta)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter ("quantize")))
            target["quantize"] = p->convertTo0to1 ((float) preset->quantize);
    for (const auto& o : preset->values)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (o.id)))
            target[o.id] = p->convertTo0to1 (o.value);

    for (const auto& [id, value] : target)
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
            setWithGesture (*p, value);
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
    if (state.hasProperty ("preset"))
        return state.getProperty ("preset").toString();
    if (state.hasProperty ("program"))   // stati fino alla 0.3: 0..3 erano Iniziale e i tre rock
    {
        const int old = (int) state.getProperty ("program");
        if (juce::isPositiveAndBelow (old, 4))
            return presetName (old);
    }
    return {};
}

void storePresetName (juce::ValueTree& state, const juce::String& name)
{
    state.setProperty ("preset", name, nullptr);
    state.removeProperty ("program", nullptr);
}

} // namespace impulsi
