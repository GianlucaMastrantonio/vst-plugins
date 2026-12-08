#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* lineIds[3]      = { "times", "pitches", "positions" };
    const char* lineDefaults[3] = { "2 1 1 2r 2s", "0 7 12", "0 2 4" };

    float dbToGain (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }

    bool parseLine (int line, const juce::String& text, grani::Lines& l)
    {
        const auto s = text.toStdString();
        switch (line)
        {
            case 0:  return grani::parseTimes (s, l.times);
            case 1:  return grani::parsePitches (s, l.pitches);
            default: return grani::parsePositions (s, l.positions);
        }
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout GraniProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return v >= 100.0f ? String (roundToInt (v)) + " ms" : String (v, 1) + " ms"; };
    const auto perSec  = [] (float v, int) { return String (v, v < 10.0f ? 1 : 0) + " /s"; };
    const auto semis   = [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 2) + " st"; };

    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };

    // Dalla 0.4 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // emissione (modo, densita' o legato, dimensione, forma), lettura (posizione, altezza,
    // direzione, casualita'), uscita (originale, grani, congela), avvio (Avvio, quantizza
    // avvio, riferimento). Densita' e legato stanno nello stesso posto (Nuvola o Pattern):
    // densita' prima.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, name ("Mode"), StringArray { "Cloud", "Pattern" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "density", 1 }, name (juce::String::fromUTF8 ("Density")),
                                                  skewed (1.0f, 200.0f, 20.0f), 20.0f,
                                                  AudioParameterFloatAttributes().withLabel ("/s").withStringFromValueFunction (perSec)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "legato", 1 }, name ("Legato"),
                                                   StringArray { "No", juce::String::fromUTF8 ("Yes") }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "size", 1 }, name ("Size"),
                                                  skewed (5.0f, 500.0f, 60.0f), 80.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, name ("Shape"), StringArray { "Soft", "Sharp" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "position", 1 }, name ("Position"),
                                                  skewed (0.0f, 7000.0f, 500.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, name ("Pitch"),
                                                  NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction (semis)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "direction", 1 }, name ("Direction"), StringArray { "Forward", "Backward" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "randomness", 1 }, name (juce::String::fromUTF8 ("Randomness")),
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, name ("Dry"),
                                                  NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wet", 1 }, name ("Grains"),
                                                  NormalisableRange<float> (-60.0f, 6.0f, 0.1f), -3.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "freeze", 1 }, name ("Freeze"),
                                                   StringArray { "No", juce::String::fromUTF8 ("Yes") }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

GraniProcessor::GraniProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Grani", createLayout())
{
    pMode      = apvts.getRawParameterValue ("mode");
    pDensity   = apvts.getRawParameterValue ("density");
    pSize      = apvts.getRawParameterValue ("size");
    pLegato    = apvts.getRawParameterValue ("legato");
    pShape     = apvts.getRawParameterValue ("shape");
    pPosition  = apvts.getRawParameterValue ("position");
    pPitch     = apvts.getRawParameterValue ("pitch");
    pDirection = apvts.getRawParameterValue ("direction");
    pRandom    = apvts.getRawParameterValue ("randomness");
    pFreeze    = apvts.getRawParameterValue ("freeze");
    pDry       = apvts.getRawParameterValue ("dry");
    pWet       = apvts.getRawParameterValue ("wet");
    pRun       = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    for (int i = 0; i < 3; ++i)
        setLineText (i, lineDefaults[i]);
}

bool GraniProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GraniProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    {
        const juce::SpinLock::ScopedLockType lock (linesLock);
        engine.setLines (pendingLines);
    }
    linesDirty = false;
    limiter.prepare (sampleRate);
    viewSampleRate = sampleRate;
}

grani::Params GraniProcessor::currentParams() const
{
    grani::Params p;
    p.mode       = pMode->load() >= 0.5f ? grani::Mode::pattern : grani::Mode::cloud;
    p.density    = pDensity->load();
    p.sizeMs     = pSize->load();
    p.legato     = pLegato->load() >= 0.5f;
    p.shape      = pShape->load() >= 0.5f ? grani::Shape::sharp : grani::Shape::soft;
    p.positionMs = pPosition->load();
    p.pitchSt    = pPitch->load();
    p.direction  = pDirection->load() >= 0.5f ? grani::Direction::reverse : grani::Direction::forward;
    p.randomness = pRandom->load() / 100.0;
    p.freeze     = pFreeze->load() >= 0.5f;
    p.dryGain    = dbToGain (pDry->load());
    p.wetGain    = dbToGain (pWet->load());
    p.run        = pRun->load() >= 0.5f;
    p.startQuant = (grani::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart   = pReference->load() >= 0.5f;
    return p;
}

void GraniProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (linesDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (linesLock);
        if (lock.isLocked())
        {
            engine.setLines (pendingLines);
            linesDirty = false;
        }
    }

    grani::Transport t;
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
    viewBarQ = barQ;

    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()),
                    buffer.getNumSamples(), currentParams(), t);

    // Limitatore di sicurezza in fondo alla catena.
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());
}

void GraniProcessor::pushLines()
{
    const juce::SpinLock::ScopedLockType lock (linesLock);
    pendingLines = uiLines;
    linesDirty = true;
}

bool GraniProcessor::setLineText (int line, const juce::String& text)
{
    line = juce::jlimit (0, 2, line);
    grani::Lines l = uiLines;
    if (! parseLine (line, text, l))
        return false;
    uiLines = l;
    apvts.state.setProperty (lineIds[line], text.trim(), nullptr);
    pushLines();
    return true;
}

juce::String GraniProcessor::getLineText (int line) const
{
    line = juce::jlimit (0, 2, line);
    return apvts.state.getProperty (lineIds[line], lineDefaults[line]).toString();
}

void GraniProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void GraniProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            for (int i = 0; i < 3; ++i)
                if (! setLineText (i, getLineText (i)))
                    setLineText (i, lineDefaults[i]);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            granipresets::storePresetName (apvts.state, granipresets::presetNameFromState (apvts.state));
            presetCounter = presetCounter.load() + 1;
        }
    }
}

// ------------------------------------------------------------------ preset

void GraniProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, granipresets::numPresets()))
        return;
    granipresets::applyPresetParameters (apvts, index);
    for (int i = 0; i < 3; ++i)
        setLineText (i, granipresets::presetLine (index, i));
    granipresets::storePresetName (apvts.state, granipresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int GraniProcessor::currentPresetIndex() const
{
    return granipresets::presetIndex (granipresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* GraniProcessor::createEditor()
{
    return new GraniEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GraniProcessor();
}
