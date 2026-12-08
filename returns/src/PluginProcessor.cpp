#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

#include <cmath>

namespace
{
    const juce::String defaultPattern = "3 3 2";

    float dbToGain (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }
}

juce::AudioProcessorValueTreeState::ParameterLayout RitorniProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (juce::roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return String (v, 1) + " ms"; };

    juce::NormalisableRange<float> fadeRange (0.0f, 20.0f, 0.0f);
    fadeRange.setSkewForCentre (4.0f);
    const auto driftText = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 1) + " ms/bar"; };

    // Dalla 0.5 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "decay", 1 }, name ("Decay"),
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "feedback", 1 }, name ("Feedback"),
                                                  NormalisableRange<float> (0.0f, 95.0f, 0.1f), 30.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "darkness", 1 }, name ("Darkening"),
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, name ("Dry"),
                                                  NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wet", 1 }, name ("Echo"),
                                                  NormalisableRange<float> (-60.0f, 6.0f, 0.1f), -6.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, name ("Fade"),
                                                  fadeRange, 4.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "drift", 1 }, name ("Drift"),
                                                  NormalisableRange<float> (-50.0f, 50.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (driftText)));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "driftReturn", 1 }, name ("Return"), 0, 32, 0,
                                                AudioParameterIntAttributes().withStringFromValueFunction (
                                                    [] (int v, int) { return v == 0 ? String ("never") : v == 1 ? String ("every bar") : "every " + String (v) + " bars"; })));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "freeze", 1 }, name ("Freeze input"), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wear", 1 }, name ("Wear"),
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "randomness", 1 }, name (String::fromUTF8 ("Randomness")),
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "wearNoise", 1 }, name ("Noise"), StringArray { "No", String::fromUTF8 ("Yes") }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "wearHoles", 1 }, name ("Holes"), StringArray { "No", String::fromUTF8 ("Yes") }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

RitorniProcessor::RitorniProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Ritorni", createLayout())
{
    pDecay    = apvts.getRawParameterValue ("decay");
    pFeedback = apvts.getRawParameterValue ("feedback");
    pDark     = apvts.getRawParameterValue ("darkness");
    pDry      = apvts.getRawParameterValue ("dry");
    pWet      = apvts.getRawParameterValue ("wet");
    pFade     = apvts.getRawParameterValue ("fade");
    pDrift    = apvts.getRawParameterValue ("drift");
    pReturn   = apvts.getRawParameterValue ("driftReturn");
    pWear     = apvts.getRawParameterValue ("wear");
    pWearNoise = apvts.getRawParameterValue ("wearNoise");
    pWearHoles = apvts.getRawParameterValue ("wearHoles");
    pRandom   = apvts.getRawParameterValue ("randomness");
    pFreeze   = apvts.getRawParameterValue ("freeze");
    pRun      = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setPatternText (defaultPattern);
}

bool RitorniProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RitorniProcessor::prepareToPlay (double sampleRate, int)
{
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        engine.setPattern (pendingPattern);   // prima del prepare: applicato subito
    }
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    patternDirty = false;
    limiter.prepare (sampleRate);
}

ritorni::Params RitorniProcessor::currentParams() const
{
    ritorni::Params p;
    p.decay    = pDecay->load() / 100.0;
    p.feedback = pFeedback->load() / 100.0;
    p.darkness = pDark->load() / 100.0;
    p.dryGain  = dbToGain (pDry->load());
    p.wetGain  = dbToGain (pWet->load());
    p.fadeMs   = pFade->load();
    p.driftMsPerBar   = pDrift->load();
    p.driftReturnBars = (int) std::lround (pReturn->load());
    p.wear       = pWear->load() / 100.0;
    p.wearNoise  = pWearNoise->load() > 0.5f;
    p.wearHoles  = pWearHoles->load() > 0.5f;
    p.randomness = pRandom->load() / 100.0;
    p.freeze     = pFreeze->load() > 0.5f;
    p.run        = pRun->load() > 0.5f;
    p.startQuant = (ritorni::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart   = pReference->load() > 0.5f;
    return p;
}

void RitorniProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (patternDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (patternLock);
        if (lock.isLocked())
        {
            engine.setPattern (pendingPattern);
            patternDirty = false;
        }
    }

    ritorni::Transport t;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto ppq = pos->getPpqPosition()) { t.ppq = *ppq; t.hasPpq = true; }
            if (const auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (const auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barQ = ts->numerator * 4.0 / ts->denominator;
        }
    }
    t.barQ = barQ;

    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()),
                    buffer.getNumSamples(), currentParams(), t);

    // Limitatore di sicurezza in fondo alla catena: sotto -1 dBFS non cambia niente,
    // l'uscita non supera mai 0 dBFS.
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());
}

bool RitorniProcessor::setPatternText (const juce::String& text)
{
    ritorni::Pattern parsed;
    if (! ritorni::parsePattern (text.toStdString(), parsed))
        return false;

    uiPattern = parsed;
    apvts.state.setProperty ("pattern", text.trim(), nullptr);
    {
        const juce::SpinLock::ScopedLockType lock (patternLock);
        pendingPattern = parsed;
    }
    patternDirty = true;
    return true;
}

juce::String RitorniProcessor::getPatternText() const
{
    return apvts.state.getProperty ("pattern", defaultPattern).toString();
}

void RitorniProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RitorniProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setPatternText (getPatternText()))
                setPatternText (defaultPattern);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            presetCounter = presetCounter.load() + 1;
        }
    }
}

// ------------------------------------------------------------------ preset

void RitorniProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, ritornipresets::numPresets()))
        return;
    ritornipresets::applyPresetParameters (apvts, index);
    setPatternText (ritornipresets::presetPattern (index));
    ritornipresets::storePresetName (apvts.state, ritornipresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int RitorniProcessor::currentPresetIndex() const
{
    return ritornipresets::presetIndex (ritornipresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* RitorniProcessor::createEditor()
{
    return new RitorniEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RitorniProcessor();
}
