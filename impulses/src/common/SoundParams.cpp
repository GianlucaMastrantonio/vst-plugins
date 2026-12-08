#include "SoundParams.h"
#include "ParamNames.h"

namespace impulsi
{

namespace
{
    const char* parts[5] = { "dur", "pitch", "chr", "level", "pan" };

    juce::NormalisableRange<float> rangeFor (const Range& r)
    {
        juce::NormalisableRange<float> nr ((float) r.lo, (float) r.hi);
        if (r.logScale)
            nr.setSkewForCentre ((float) (r.centre > 0.0 ? r.centre : std::sqrt (r.lo * r.hi)));
        return nr;
    }

    juce::String sectionName (int s)
    {
        juce::String n (displayName (s));
        return n.substring (0, 1).toUpperCase() + n.substring (1);
    }

    juce::String decimals (float v, int)
    {
        const float a = std::abs (v);
        return juce::String (v, a >= 100.0f ? 0 : (a >= 10.0f ? 1 : 2));
    }
}

juce::String paramId (int sound, const char* what)
{
    return juce::String (spec (sound).name) + "_" + what;
}

void addSoundParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    using namespace juce;
    for (int s = 0; s < numSounds; ++s)
    {
        const auto& sp = spec (s);
        const String section = sectionName (s);
        const Range* ranges[3] = { &sp.dur, &sp.pitch, &sp.chr };
        // Nomi per l'host (dalla 0.4): al massimo 14 caratteri, vedi ParamNames.h.
        const StringArray commands { sp.dur.label, sp.pitch.label, sp.chr.label, "level", "pan", "weight" };
        const bool shortSection = paramnames::sectionNeedsShort (section, commands);
        auto nameOf = [&] (int i) { return paramnames::name (section, commands[i], shortSection); };
        for (int i = 0; i < 3; ++i)
        {
            const Range& r = *ranges[i];
            layout.add (std::make_unique<AudioParameterFloat> (
                ParameterID { paramId (s, parts[i]), 1 }, nameOf (i), rangeFor (r), (float) r.def,
                AudioParameterFloatAttributes().withLabel (r.unit).withStringFromValueFunction (decimals)));
        }
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { paramId (s, "level"), 1 }, nameOf (3), NormalisableRange<float> (-60.0f, 0.0f), -6.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decimals)));
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { paramId (s, "pan"), 1 }, nameOf (4), NormalisableRange<float> (-1.0f, 1.0f), 0.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction (decimals)));
        layout.add (std::make_unique<AudioParameterFloat> (
            ParameterID { paramId (s, "weight"), 1 }, nameOf (5), NormalisableRange<float> (0.0f, 100.0f), 50.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 0); })));
    }
}

void addRandomParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    using namespace juce;
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "randomness", 1 }, paramnames::name (juce::String::fromUTF8 ("Randomness")), NormalisableRange<float> (0.0f, 100.0f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (v, 0); })));
    // Scelta a due voci invece di un booleano: lo stato si ripristina identico in tutti gli host.
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "tune", 1 }, "Tune", StringArray { "Off", "On" }, 1));
}

void addStartParameters (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    using namespace juce;
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, "Start", StringArray { "Off", "On" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, paramnames::name ("Start quantize"),
                                                        StringArray { "None", "1/16", "1 bar" }, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, "Reference", StringArray { "Song", "Start" }, 0));
}

void addSaturationParameter (juce::AudioProcessorValueTreeState::ParameterLayout& layout)
{
    using namespace juce;
    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "saturation", 1 }, "Saturation", NormalisableRange<float> (0.0f, 100.0f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (v, 0); })));
}

juce::String startNote (bool run, int startQuant, bool refStart, const char* events)
{
    const juce::String ev = juce::String::fromUTF8 (events);
    if (! run)
        return juce::String::fromUTF8 ("Start off: ") + ev + juce::String::fromUTF8 (" do not play, sounds already started finish on their own.");
    const char* q = startQuant == 0 ? "immediately" : startQuant == 1 ? "from the next sixteenth" : "from the next bar";
    return juce::String::fromUTF8 ("Start on: when switched on it plays ") + q
           + juce::String::fromUTF8 (refStart ? ", with the sequence from the top." : ", with the sequence where it would have got to in the song.");
}

void SoundParamReader::init (juce::AudioProcessorValueTreeState& apvts)
{
    for (int s = 0; s < numSounds; ++s)
    {
        for (int i = 0; i < 5; ++i)
            p[(size_t) s][(size_t) i] = apvts.getRawParameterValue (paramId (s, parts[i]));
        w[(size_t) s] = apvts.getRawParameterValue (paramId (s, "weight"));
    }
    randomness = apvts.getRawParameterValue ("randomness");
    tune = apvts.getRawParameterValue ("tune");
}

void SoundParamReader::read (Settings& out) const
{
    for (int s = 0; s < numSounds; ++s)
    {
        auto& o = out.s[(size_t) s];
        o.durMs   = p[(size_t) s][0]->load();
        o.pitch   = p[(size_t) s][1]->load();
        o.chr     = p[(size_t) s][2]->load();
        o.levelDb = p[(size_t) s][3]->load();
        o.pan     = p[(size_t) s][4]->load();
        out.weights[(size_t) s] = w[(size_t) s]->load();
    }
    out.randomness = randomness->load() / 100.0;
    out.tune = tune->load() > 0.5f;
}

SequenceSlot::SequenceSlot (juce::AudioProcessorValueTreeState& state, juce::Identifier property, juce::String defaultText)
    : apvts (state), prop (property), def (defaultText)
{
    setText (def);
}

bool SequenceSlot::setText (const juce::String& text)
{
    Sequence parsed;
    if (! parseSequence (text.toStdString(), parsed))
        return false;
    ui = parsed;
    apvts.state.setProperty (prop, text.trim(), nullptr);
    {
        const juce::SpinLock::ScopedLockType l (lock);
        pending = parsed;
    }
    dirty = true;
    return true;
}

juce::String SequenceSlot::getText() const
{
    return apvts.state.getProperty (prop, def).toString();
}

void SequenceSlot::restoreFromState()
{
    if (! setText (getText()))
        setText (def);
}

void SequenceSlot::pushTo (Engine& engine, int slot)
{
    if (! dirty.load())
        return;
    const juce::SpinLock::ScopedTryLockType l (lock);
    if (l.isLocked())
    {
        engine.setSequence (slot, pending);
        dirty = false;
    }
}

} // namespace impulsi
