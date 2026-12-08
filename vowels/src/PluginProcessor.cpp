#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes  = "4 4 2 2 4";
    const char* defaultVowels = "a o i ~u e";
}

juce::AudioProcessorValueTreeState::ParameterLayout VocaliProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return String (v, 1) + " dB"; };
    const auto voice   = [] (float v, int)
    {
        const int r = roundToInt (v);
        return (r > 0 ? "+" : "") + String (r) + String::fromUTF8 (" (× ")
               + String (vocali::voiceFactor (v), 2) + ")";
    };

    // Dalla 0.4 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "voce", 1 }, name ("Voice"), NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (voice)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "nettezza", 1 }, name ("Sharpness"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, name ("Glide"), NormalisableRange<float> (1.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "comp", 1 }, name ("Compensation"), StringArray { "Off", "On" }, 1));
    return l;
}

VocaliProcessor::VocaliProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Vocali", createLayout())
{
    pVoce = apvts.getRawParameterValue ("voce");
    pNett = apvts.getRawParameterValue ("nettezza");
    pGlide = apvts.getRawParameterValue ("glide");
    pMix = apvts.getRawParameterValue ("mix");
    pOut = apvts.getRawParameterValue ("out");
    pComp = apvts.getRawParameterValue ("comp");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setTimesText (defaultTimes);
    setVowelsText (defaultVowels);
    engine.prepare (48000.0, 2);
}

bool VocaliProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void VocaliProcessor::prepareToPlay (double sampleRate, int)
{
    currentSr = sampleRate;
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    linesDirty = true;
}

vocali::Params VocaliProcessor::currentParams() const
{
    vocali::Params p;
    p.voce = juce::jlimit (-100.0, 100.0, (double) pVoce->load());
    p.nettezza = juce::jlimit (0.0, 100.0, (double) pNett->load());
    p.glide = juce::jlimit (0.01, 1.0, pGlide->load() / 100.0);
    p.mix = pMix->load() / 100.0;
    p.outGain = juce::Decibels::decibelsToGain ((double) pOut->load());
    p.compensate = pComp->load() >= 0.5f;
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (vocali::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void VocaliProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
            engine.setVowels (pendingVowels);
            linesDirty = false;
        }
    }

    vocali::Transport t;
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

bool VocaliProcessor::setTimesText (const juce::String& text)
{ return storeLine (text, vocali::parseTimes, uiTimes, pendingTimes, linesLock, linesDirty, apvts.state, "times"); }
bool VocaliProcessor::setVowelsText (const juce::String& text)
{ return storeLine (text, vocali::parseVowels, uiVowels, pendingVowels, linesLock, linesDirty, apvts.state, "vowels"); }

juce::String VocaliProcessor::getTimesText() const  { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String VocaliProcessor::getVowelsText() const { return apvts.state.getProperty ("vowels", defaultVowels).toString(); }

// ------------------------------------------------------------------ stato

void VocaliProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VocaliProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setVowelsText (getVowelsText())) setVowelsText (defaultVowels);
            ++textsCounter;
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void VocaliProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, vocalipresets::numPresets()))
        return;
    vocalipresets::applyPresetParameters (apvts, index);
    setTimesText (vocalipresets::presetTimes (index));
    setVowelsText (vocalipresets::presetVowels (index));
    ++textsCounter;
    vocalipresets::storePresetName (apvts.state, vocalipresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int VocaliProcessor::currentPresetIndex() const
{
    return vocalipresets::presetIndex (vocalipresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* VocaliProcessor::createEditor() { return new VocaliEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocaliProcessor(); }
