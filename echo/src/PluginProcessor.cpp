#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

#include <cmath>

namespace
{
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::String hzParam (float v)
    {
        if (v >= (float) eco::toneOpenHz - 0.5f) return "open";
        if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }

    juce::NormalisableRange<float> logRange (float lo, float hi, float snap)
    {
        return juce::NormalisableRange<float> (lo, hi,
            [] (float s, float e, float v) { return s * std::pow (e / s, v); },
            [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
            [snap] (float s, float e, float v) { return juce::jlimit (s, e, std::round (v / snap) * snap); });
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout EcoProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return String (roundToInt (v)) + " ms"; };
    const auto hz      = [] (float v, int) { return hzParam (v); };

    StringArray sync;
    for (int i = 0; i < eco::numSyncValues; ++i) sync.add (String::fromUTF8 (eco::syncLabel (i).c_str()));
    const StringArray onOff { "Off", "On" };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // tempo (in, ms, sedicesimi), testine (1, 2, 3, retroazione), nastro (wow e flutter,
    // casualita', saturazione, tono), uscita (mix, volume, Avvio, quantizza avvio, riferimento).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "timeMode", 1 }, paramnames::name ("Time in"), StringArray { "Milliseconds", "Sixteenths" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "timeMs", 1 }, paramnames::name ("Time in ms"), logRange ((float) eco::minTimeMs, (float) eco::maxTimeMs, 1.0f), 375.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "time16", 1 }, paramnames::name ("Time in sixteenths"), sync, eco::defaultSyncIndex()));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "head1", 1 }, paramnames::name ("Head 1"), onOff, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "head2", 1 }, paramnames::name ("Head 2"), onOff, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "head3", 1 }, paramnames::name ("Head 3"), onOff, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "feedback", 1 }, paramnames::name ("Feedback"), NormalisableRange<float> (0.0f, 120.0f, 0.1f), 40.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wow", 1 }, paramnames::name ("Wow and flutter"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 15.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "randomness", 1 }, paramnames::name (u8 ("Randomness")), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "saturation", 1 }, paramnames::name ("Saturation"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 25.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, paramnames::name ("Tone"), logRange ((float) eco::toneMinHz, (float) eco::toneOpenHz, 10.0f), 4000.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hz)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, paramnames::name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, paramnames::name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, paramnames::name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, paramnames::name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, paramnames::name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

EcoProcessor::EcoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Eco", createLayout())
{
    pMode = apvts.getRawParameterValue ("timeMode");
    pTimeMs = apvts.getRawParameterValue ("timeMs");
    pTime16 = apvts.getRawParameterValue ("time16");
    pHead[0] = apvts.getRawParameterValue ("head1");
    pHead[1] = apvts.getRawParameterValue ("head2");
    pHead[2] = apvts.getRawParameterValue ("head3");
    pFeedback = apvts.getRawParameterValue ("feedback");
    pWow = apvts.getRawParameterValue ("wow");
    pRandom = apvts.getRawParameterValue ("randomness");
    pSat = apvts.getRawParameterValue ("saturation");
    pTone = apvts.getRawParameterValue ("tone");
    pMix = apvts.getRawParameterValue ("mix");
    pOut = apvts.getRawParameterValue ("out");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    loadTextsFromState();
    engine.prepare (48000.0, 2);
}

bool EcoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void EcoProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    linesDirty = true;
}

eco::Params EcoProcessor::currentParams() const
{
    eco::Params p;
    p.mode = pMode->load() >= 0.5f ? eco::TimeMode::sixteenths : eco::TimeMode::ms;
    p.timeMs = juce::jlimit (eco::minTimeMs, eco::maxTimeMs, (double) pTimeMs->load());
    p.time16 = eco::syncValue16 ((int) std::lround (pTime16->load()));
    for (int k = 0; k < eco::numHeads; ++k) p.heads[k] = pHead[k]->load() >= 0.5f;
    p.feedback = juce::jlimit (0.0, eco::maxFeedback, pFeedback->load() / 100.0);
    p.wow = juce::jlimit (0.0, 1.0, pWow->load() / 100.0);
    p.randomness = juce::jlimit (0.0, 1.0, pRandom->load() / 100.0);
    p.saturation = juce::jlimit (0.0, 1.0, pSat->load() / 100.0);
    p.toneHz = juce::jlimit (eco::toneMinHz, eco::toneOpenHz, (double) pTone->load());
    p.mix = juce::jlimit (0.0, 1.0, pMix->load() / 100.0);
    p.outGain = juce::Decibels::decibelsToGain ((double) pOut->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (eco::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void EcoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
            engine.setHeads (pendingHeads);
            linesDirty = false;
        }
    }

    eco::Transport t;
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
    if (t.bpm > 1.0 && std::isfinite (t.bpm)) lastBpm = t.bpm;

    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples(),
                    currentParams(), t);
}

// ------------------------------------------------------------------ righe

void EcoProcessor::pushLines()
{
    { const juce::SpinLock::ScopedLockType sl (linesLock); pendingTimes = uiTimes; pendingHeads = uiHeads; }
    linesDirty = true;
}

bool EcoProcessor::setTimesText (const juce::String& text)
{
    eco::TimeLine t;
    if (! eco::parseTimes (text.toStdString(), t)) return false;
    uiTimes = t;
    apvts.state.setProperty ("times", text.trim(), nullptr);
    pushLines();
    return true;
}

bool EcoProcessor::setHeadsText (const juce::String& text)
{
    eco::HeadsLine h;
    if (! eco::parseHeads (text.toStdString(), h)) return false;
    uiHeads = h;
    apvts.state.setProperty ("heads", text.trim(), nullptr);
    pushLines();
    return true;
}

juce::String EcoProcessor::getTimesText() const { return apvts.state.getProperty ("times", juce::String()).toString(); }
juce::String EcoProcessor::getHeadsText() const { return apvts.state.getProperty ("heads", juce::String()).toString(); }

void EcoProcessor::loadTextsFromState()
{
    if (! setTimesText (getTimesText()))
    {
        apvts.state.removeProperty ("times", nullptr);
        setTimesText ({});
    }
    if (! setHeadsText (getHeadsText()))
    {
        apvts.state.removeProperty ("heads", nullptr);
        setHeadsText ({});
    }
}

// ------------------------------------------------------------------ stato

void EcoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void EcoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            loadTextsFromState();
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            ++textsCounter;
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void EcoProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, ecopresets::numPresets()))
        return;
    ecopresets::applyPresetParameters (apvts, index);
    setTimesText (ecopresets::presetText (index, ecopresets::times, {}));
    setHeadsText (ecopresets::presetText (index, ecopresets::heads, {}));
    ecopresets::storePresetName (apvts.state, ecopresets::presetName (index));
    ++textsCounter;
    presetCounter = presetCounter.load() + 1;
}

int EcoProcessor::currentPresetIndex() const
{
    return ecopresets::presetIndex (ecopresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* EcoProcessor::createEditor() { return new EcoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EcoProcessor(); }
