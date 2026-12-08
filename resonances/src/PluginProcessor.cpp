#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes  = "4 4 2 2 4";
    const char* defaultChords = "A2 C3+E3+A3 ~G2 E3+B3";
    constexpr float levelOff = -60.0f;   // in fondo alla corsa i livelli sono spenti

    double levelGain (float db) { return db <= levelOff + 0.01f ? 0.0 : juce::Decibels::decibelsToGain ((double) db); }
}

juce::AudioProcessorValueTreeState::ParameterLayout RisonanzeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return String (v, 1) + " dB"; };
    const auto level   = [] (float v, int) { return v <= levelOff + 0.01f ? String ("off") : String (v, 1) + " dB"; };
    const auto seconds = [] (float v, int)
    {
        if (v < 1.0f) return String (roundToInt (v * 1000.0f)) + " ms";
        return String (v, v < 10.0f ? 2 : 1) + " s";
    };
    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };

    // Dalla 0.4 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "kind", 1 }, name ("Type"), StringArray { "String", "Bell" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, name ("Decay"), skewed (0.02f, 20.0f, 1.5f), 2.0f,
                                                  AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction (seconds)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bright", 1 }, name ("Brightness"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "onChange", 1 }, name ("On note change"), StringArray { "Let ring", "Damp" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, name ("Glide"), NormalisableRange<float> (1.0f, 100.0f, 0.1f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, name ("Input"), NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, name ("Dry"), NormalisableRange<float> (levelOff, 6.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (level)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wet", 1 }, name ("Resonance"), NormalisableRange<float> (levelOff, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (level)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

RisonanzeProcessor::RisonanzeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Risonanze", createLayout())
{
    pKind = apvts.getRawParameterValue ("kind");
    pDecay = apvts.getRawParameterValue ("decay");
    pBright = apvts.getRawParameterValue ("bright");
    pInput = apvts.getRawParameterValue ("input");
    pOnChange = apvts.getRawParameterValue ("onChange");
    pGlide = apvts.getRawParameterValue ("glide");
    pDry = apvts.getRawParameterValue ("dry");
    pWet = apvts.getRawParameterValue ("wet");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setTimesText (defaultTimes);
    setChordsText (defaultChords);
    engine.prepare (48000.0, 2);
}

double RisonanzeProcessor::getTailLengthSeconds() const
{
    return juce::jlimit (0.02, 20.0, (double) pDecay->load()) + 0.05;
}

bool RisonanzeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void RisonanzeProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    linesDirty = true;
    limiter.prepare (sampleRate);
}

riso::Params RisonanzeProcessor::currentParams() const
{
    riso::Params p;
    p.kind = pKind->load() >= 0.5f ? riso::Kind::bell : riso::Kind::string;
    p.decaySec = juce::jlimit (0.02, 20.0, (double) pDecay->load());
    p.brightness = juce::jlimit (0.0, 1.0, pBright->load() / 100.0);
    p.inputGain = juce::Decibels::decibelsToGain ((double) pInput->load());
    p.onChange = pOnChange->load() >= 0.5f ? riso::OnChange::damp : riso::OnChange::ring;
    p.glide = juce::jlimit (0.01, 1.0, pGlide->load() / 100.0);
    p.dryGain = levelGain (pDry->load());
    p.wetGain = levelGain (pWet->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (riso::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void RisonanzeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (linesDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (linesLock);
        if (lock.isLocked())
        {
            engine.setTimes (pendingTimes);
            engine.setChords (pendingChords);
            linesDirty = false;
        }
    }

    riso::Transport t;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto ppq = pos->getPpqPosition()) { t.ppq = *ppq; t.hasPpq = true; }
            if (const auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (const auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barQ = ts->numerator * 4.0 / ts->denominator;
        }
    t.barQ = barQ;

    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples(),
                    currentParams(), t);

    // Limitatore di sicurezza in fondo alla catena: sotto -1 dBFS non cambia niente,
    // l'uscita non supera mai 0 dBFS.
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());
}

// ------------------------------------------------------------------ righe

namespace
{
    template <typename Line, typename Parse>
    bool storeLine (const juce::String& text, Parse parse, Line& ui, Line& pending, juce::SpinLock& lock,
                    std::atomic<bool>& dirty, juce::ValueTree& state, const char* key)
    {
        Line v;
        if (! parse (text.toStdString(), v)) return false;
        ui = v;
        state.setProperty (key, text.trim(), nullptr);
        { const juce::SpinLock::ScopedLockType sl (lock); pending = v; }
        dirty = true;
        return true;
    }
}

bool RisonanzeProcessor::setTimesText (const juce::String& text)
{ return storeLine (text, riso::parseTimes, uiTimes, pendingTimes, linesLock, linesDirty, apvts.state, "times"); }
bool RisonanzeProcessor::setChordsText (const juce::String& text)
{ return storeLine (text, riso::parseChords, uiChords, pendingChords, linesLock, linesDirty, apvts.state, "chords"); }

juce::String RisonanzeProcessor::getTimesText() const  { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String RisonanzeProcessor::getChordsText() const { return apvts.state.getProperty ("chords", defaultChords).toString(); }

// ------------------------------------------------------------------ stato

void RisonanzeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RisonanzeProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setChordsText (getChordsText())) setChordsText (defaultChords);
            ++textsCounter;
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void RisonanzeProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, risonanzepresets::numPresets()))
        return;
    risonanzepresets::applyPresetParameters (apvts, index);
    setTimesText (risonanzepresets::presetTimes (index));
    setChordsText (risonanzepresets::presetChords (index));
    ++textsCounter;
    risonanzepresets::storePresetName (apvts.state, risonanzepresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int RisonanzeProcessor::currentPresetIndex() const
{
    return risonanzepresets::presetIndex (risonanzepresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* RisonanzeProcessor::createEditor() { return new RisonanzeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RisonanzeProcessor(); }
