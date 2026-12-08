#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const juce::String defaultPattern = "3 3 2";

    juce::NormalisableRange<float> skewedRange (float lo, float hi, float centre, float step = 0.0f)
    {
        juce::NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }
}

const juce::StringArray& RafficaProcessor::intervalNames()
{
    static const juce::StringArray names { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars" };
    return names;
}

int RafficaProcessor::intervalBars (int index)
{
    switch (index)
    {
        case 4:  return 1;
        case 5:  return 2;
        case 6:  return 4;
        default: return 0;
    }
}

double RafficaProcessor::intervalToQ (int index, double bar)
{
    switch (index)
    {
        case 0:  return 0.25;
        case 1:  return 0.5;
        case 2:  return 1.0;
        case 3:  return 2.0;
        case 4:  return bar;
        case 5:  return 2.0 * bar;
        default: return 4.0 * bar;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout RafficaProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    const auto twoDecimals = [] (float v, int) { return String (v, 2); };
    const auto oneDecimal  = [] (float v, int) { return String (v, 1); };

    // Dalla 0.7 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // cattura (Interval, Offset, Lunghezza totale), raffica (modo, poi Inizio e Fine della
    // curva sulla stessa riga, poi A fine pattern e Forma sotto), uscita (Mix, Dissolvenza),
    // avvio (Avvio, Quantizza avvio, Riferimento).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "interval", 1 }, name ("Interval"), intervalNames(), 4));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "offset", 1 }, name ("Offset"), 0, 15, 8,
                                                AudioParameterIntAttributes().withLabel ("/16")));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "totalLength", 1 }, name ("Total length"), 1, 64, 8,
                                                AudioParameterIntAttributes().withLabel ("/16")));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, name ("Burst"), StringArray { "Pattern", "Curve" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "curveStart", 1 }, name ("Curve start"),
                                                  skewedRange ((float) raffica::minSlice16, (float) raffica::maxSlice16, 2.0f), 4.0f,
                                                  AudioParameterFloatAttributes().withLabel ("/16")
                                                      .withStringFromValueFunction (twoDecimals)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "curveEnd", 1 }, name ("Curve end"),
                                                  skewedRange ((float) raffica::minSlice16, (float) raffica::maxSlice16, 2.0f), 0.5f,
                                                  AudioParameterFloatAttributes().withLabel ("/16")
                                                      .withStringFromValueFunction (twoDecimals)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "patternEnd", 1 }, name ("Pattern end"),
                                                   StringArray { "Repeat", "Normal signal" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, name ("Shape"), StringArray { "Linear", "Exponential" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mix", 1 }, name ("Mix"), StringArray { "Mix", "Insert", "Gate" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, name ("Fade"),
                                                  skewedRange (0.0f, 20.0f, 3.0f), 2.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms")
                                                      .withStringFromValueFunction (oneDecimal)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

RafficaProcessor::RafficaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Raffica", createLayout())
{
    pInterval = apvts.getRawParameterValue ("interval");
    pOffset   = apvts.getRawParameterValue ("offset");
    pTotal    = apvts.getRawParameterValue ("totalLength");
    pMode     = apvts.getRawParameterValue ("mode");
    pPatternEnd = apvts.getRawParameterValue ("patternEnd");
    pStart    = apvts.getRawParameterValue ("curveStart");
    pEnd      = apvts.getRawParameterValue ("curveEnd");
    pShape    = apvts.getRawParameterValue ("shape");
    pMix      = apvts.getRawParameterValue ("mix");
    pFade     = apvts.getRawParameterValue ("fade");
    pRun      = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference  = apvts.getRawParameterValue ("reference");

    setPatternText (defaultPattern);
    apvts.state.setProperty ("showPlayback", true, nullptr);
}

bool RafficaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RafficaProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    limiter.prepare (sampleRate);
    patternDirty = true;
}

raffica::Params RafficaProcessor::currentParams (double bar) const
{
    raffica::Params p;
    const int interval = (int) pInterval->load();
    p.intervalQ    = intervalToQ (interval, bar);
    p.intervalBars = intervalBars (interval);
    p.patternEnd   = (raffica::PatternEnd) (int) pPatternEnd->load();
    p.offsetQ      = pOffset->load() / 4.0;
    p.totalQ       = pTotal->load() / 4.0;
    p.mode         = (raffica::BurstMode) (int) pMode->load();
    p.curveStart16 = pStart->load();
    p.curveEnd16   = pEnd->load();
    p.shape        = (raffica::Shape) (int) pShape->load();
    p.mix          = (raffica::MixMode) (int) pMix->load();
    p.fadeMs       = pFade->load();
    p.run          = pRun->load() >= 0.5f;
    p.startQuant   = (raffica::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart     = pReference->load() >= 0.5f;
    return p;
}

void RafficaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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

    raffica::Transport t;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto ppq = pos->getPpqPosition()) t.ppq = *ppq;
            else t.playing = false;
            if (const auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (const auto ts = pos->getTimeSignature())
            {
                if (ts->numerator > 0 && ts->denominator > 0)
                {
                    barQ = ts->numerator * 4.0 / ts->denominator;
                    meterNumerator   = ts->numerator;
                    meterDenominator = ts->denominator;
                }
            }
            if (const auto barStart = pos->getPpqPositionOfLastBarStart())
            {
                t.hasBarStart = true;
                t.barStartPpq = *barStart;
            }
            if (const auto bars = pos->getBarCount())
            {
                t.hasBarCount = true;
                t.barCount = *bars;
            }
        }
    }
    t.barQ = barQ;

    engine.process (buffer.getArrayOfWritePointers(),
                    juce::jmin (2, buffer.getNumChannels()),
                    buffer.getNumSamples(), currentParams (barQ), t);

    // Limitatore di sicurezza in fondo alla catena.
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());
}

bool RafficaProcessor::setPatternText (const juce::String& text)
{
    raffica::Pattern parsed;
    if (! raffica::parsePattern (text.toStdString(), parsed))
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

bool RafficaProcessor::getShowPlayback() const
{
    return (bool) apvts.state.getProperty ("showPlayback", true);
}

void RafficaProcessor::setShowPlayback (bool show)
{
    apvts.state.setProperty ("showPlayback", show, nullptr);
}

juce::String RafficaProcessor::getPatternText() const
{
    return apvts.state.getProperty ("pattern", defaultPattern).toString();
}

void RafficaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void RafficaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setPatternText (getPatternText()))
                setPatternText (defaultPattern);
            if (! apvts.state.hasProperty ("showPlayback"))
                apvts.state.setProperty ("showPlayback", true, nullptr);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            presetCounter = presetCounter.load() + 1;
        }
    }
}

// ------------------------------------------------------------------ preset

void RafficaProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, rafficapresets::numPresets()))
        return;
    rafficapresets::applyPresetParameters (apvts, index);
    setPatternText (rafficapresets::presetPattern (index));
    rafficapresets::storePresetName (apvts.state, rafficapresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int RafficaProcessor::currentPresetIndex() const
{
    return rafficapresets::presetIndex (rafficapresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* RafficaProcessor::createEditor()
{
    return new RafficaEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RafficaProcessor();
}
