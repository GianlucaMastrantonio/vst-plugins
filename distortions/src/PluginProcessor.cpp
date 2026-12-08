#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultHarmonics = "2 3:-6";
    const char* defaultTimes     = "4 2 2";
    const char* defaultAmounts   = "100 30 60~";
    const char* defaultCurve     = "0:0 0.3:1 1:1";
}

juce::AudioProcessorValueTreeState::ParameterLayout DistorsioniProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return v >= 100.0f ? String (roundToInt (v)) + " ms" : String (v, 1) + " ms"; };
    const auto hertz   = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; };
    const auto tone    = [] (float v, int) { return v >= 19999.0f ? String ("open") : (v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"); };
    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // tipo, quantita' e i comandi del tipo (soglia, pieghe, simmetria, colore), poi la riga
    // dell'uscita (tono, mix, compensazione, volume), poi la riga "nel tempo" (quantita' nel
    // tempo, Avvio, quantizza avvio, riferimento), poi "segue la nota" (segue la nota, durata
    // della curva, sensibilita' degli attacchi).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "type", 1 }, paramnames::name ("Type"),
                                                   StringArray { "Harmonics", "Crossover", "Wavefold", "Phase" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "amount", 1 }, paramnames::name (String::fromUTF8 ("Amount")),
                                                  NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "threshold", 1 }, paramnames::name ("Crossover threshold"),
                                                  NormalisableRange<float> (-60.0f, -6.0f, 0.1f), -30.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "folds", 1 }, paramnames::name ("Folds"), 1, 8, 2));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "symmetry", 1 }, paramnames::name ("Symmetry"),
                                                  NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "colour", 1 }, paramnames::name ("Phase colour"), skewed (5.0f, 8000.0f, 300.0f), 300.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hertz)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, paramnames::name ("Tone"), skewed (500.0f, 20000.0f, 4000.0f), 20000.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (tone)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, paramnames::name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "comp", 1 }, paramnames::name ("Compensation"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, paramnames::name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "amountMode", 1 }, paramnames::name (String::fromUTF8 ("Amount over time")),
                                                   StringArray { "Fixed", "Pattern" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, paramnames::name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, paramnames::name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, paramnames::name ("Reference"), StringArray { "Song", "Start" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "follow", 1 }, paramnames::name ("Follows the note"), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "curveMs", 1 }, paramnames::name ("Curve length"), skewed (20.0f, 4000.0f, 400.0f), 400.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "sens", 1 }, paramnames::name (String::fromUTF8 ("Attack sensitivity")),
                                                  NormalisableRange<float> (3.0f, 24.0f, 0.1f), 9.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    return l;
}

DistorsioniProcessor::DistorsioniProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Distorsioni", createLayout())
{
    pType = apvts.getRawParameterValue ("type");
    pAmount = apvts.getRawParameterValue ("amount");
    pThreshold = apvts.getRawParameterValue ("threshold");
    pFolds = apvts.getRawParameterValue ("folds");
    pSymmetry = apvts.getRawParameterValue ("symmetry");
    pColour = apvts.getRawParameterValue ("colour");
    pAmountMode = apvts.getRawParameterValue ("amountMode");
    pFollow = apvts.getRawParameterValue ("follow");
    pCurveMs = apvts.getRawParameterValue ("curveMs");
    pSens = apvts.getRawParameterValue ("sens");
    pTone = apvts.getRawParameterValue ("tone");
    pMix = apvts.getRawParameterValue ("mix");
    pComp = apvts.getRawParameterValue ("comp");
    pOut = apvts.getRawParameterValue ("out");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setHarmonicsText (defaultHarmonics);
    setTimesText (defaultTimes);
    setAmountsText (defaultAmounts);
    setCurveText (defaultCurve);
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latencySamples());
}

bool DistorsioniProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void DistorsioniProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    setLatencySamples (engine.latencySamples());
    linesDirty = true;
    limiter.prepare (sampleRate);
}

dist::Params DistorsioniProcessor::currentParams() const
{
    dist::Params p;
    p.type = (dist::Type) juce::jlimit (0, 3, (int) std::lround (pType->load()));
    p.amount = pAmount->load() / 100.0;
    p.threshold = juce::Decibels::decibelsToGain ((double) pThreshold->load());
    p.folds = juce::jlimit (1, 8, (int) std::lround (pFolds->load()));
    p.symmetry = pSymmetry->load() / 100.0;
    p.colourHz = pColour->load();
    p.usePattern = pAmountMode->load() >= 0.5f;
    p.followNote = pFollow->load() >= 0.5f;
    p.curveMs = pCurveMs->load();
    p.sensitivityDb = pSens->load();
    p.toneHz = pTone->load();
    p.mix = pMix->load() / 100.0;
    p.compensate = pComp->load() >= 0.5f;
    p.outGain = juce::Decibels::decibelsToGain ((double) pOut->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (dist::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void DistorsioniProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (linesDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (linesLock);
        if (lock.isLocked())
        {
            engine.setHarmonics (pendingHarmonics);
            engine.setTimes (pendingTimes);
            engine.setAmounts (pendingAmounts);
            engine.setCurve (pendingCurve);
            linesDirty = false;
        }
    }

    dist::Transport t;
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

bool DistorsioniProcessor::setHarmonicsText (const juce::String& text)
{
    dist::HarmonicList h;
    if (! dist::parseHarmonics (text.toStdString(), h)) return false;
    uiHarmonics = h;
    apvts.state.setProperty ("harmonics", text.trim(), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingHarmonics = h; }
    linesDirty = true;
    return true;
}

bool DistorsioniProcessor::setTimesText (const juce::String& text)
{
    dist::TimeLine t;
    if (! dist::parseTimes (text.toStdString(), t)) return false;
    uiTimes = t;
    apvts.state.setProperty ("times", text.trim(), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingTimes = t; }
    linesDirty = true;
    return true;
}

bool DistorsioniProcessor::setAmountsText (const juce::String& text)
{
    dist::AmountLine a;
    if (! dist::parseAmounts (text.toStdString(), a)) return false;
    uiAmounts = a;
    apvts.state.setProperty ("amounts", text.trim(), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingAmounts = a; }
    linesDirty = true;
    return true;
}

bool DistorsioniProcessor::setCurveText (const juce::String& text)
{
    dist::Curve c;
    if (! dist::parseCurve (text.toStdString(), c)) return false;
    uiCurve = c;
    apvts.state.setProperty ("curve", juce::String (dist::curveToString (c)), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingCurve = c; }
    linesDirty = true;
    return true;
}

juce::String DistorsioniProcessor::getHarmonicsText() const { return apvts.state.getProperty ("harmonics", defaultHarmonics).toString(); }
juce::String DistorsioniProcessor::getTimesText() const     { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String DistorsioniProcessor::getAmountsText() const   { return apvts.state.getProperty ("amounts", defaultAmounts).toString(); }
juce::String DistorsioniProcessor::getCurveText() const     { return apvts.state.getProperty ("curve", defaultCurve).toString(); }

// ------------------------------------------------------------------ preset

juce::String DistorsioniProcessor::defaultText (distpresets::Text which)
{
    switch (which)
    {
        case distpresets::harmonics: return defaultHarmonics;
        case distpresets::times:     return defaultTimes;
        case distpresets::amounts:   return defaultAmounts;
        case distpresets::curve:     return defaultCurve;
    }
    return {};
}

void DistorsioniProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, distpresets::numPresets()))
        return;
    distpresets::applyPresetParameters (apvts, index);
    setHarmonicsText (distpresets::presetText (index, distpresets::harmonics, defaultHarmonics));
    setTimesText (distpresets::presetText (index, distpresets::times, defaultTimes));
    setAmountsText (distpresets::presetText (index, distpresets::amounts, defaultAmounts));
    setCurveText (distpresets::presetText (index, distpresets::curve, defaultCurve));
    distpresets::storePresetName (apvts.state, distpresets::presetName (index));
    ++textsCounter;
    presetCounter = presetCounter.load() + 1;
}

int DistorsioniProcessor::currentPresetIndex() const
{
    return distpresets::presetIndex (distpresets::presetNameFromState (apvts.state));
}

// ------------------------------------------------------------------ stato

void DistorsioniProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void DistorsioniProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setHarmonicsText (getHarmonicsText())) setHarmonicsText (defaultHarmonics);
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setAmountsText (getAmountsText())) setAmountsText (defaultAmounts);
            if (! setCurveText (getCurveText())) setCurveText (defaultCurve);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            ++textsCounter;
            presetCounter = presetCounter.load() + 1;
        }
}

juce::AudioProcessorEditor* DistorsioniProcessor::createEditor() { return new DistorsioniEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DistorsioniProcessor(); }
