#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes   = "2";
    const char* defaultAccents = "> . - .";
    const char* symbolIds[3]   = { "strong", "weak", "normal" };
    const char* symbolNames[3] = { "Strong", "Weak", "Normal" };
    const float defAttack[3] = { 6.0f, -6.0f, 0.0f };
    const float defTail[3]   = { 0.0f, -3.0f, 0.0f };
}

juce::AudioProcessorValueTreeState::ParameterLayout AccentiProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto decibel = [] (float v, int)
    {
        const auto s = String (std::abs (v) < 0.05f ? 0.0f : v, 1);
        return (v > 0.05f ? "+" : "") + s + " dB";
    };
    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto millis  = [] (float v, int)
    {
        if (v < 10.0f) return String (v, 1) + " ms";
        return String (roundToInt (v)) + " ms";
    };
    const auto length = [] (float v, int)
    {
        if (v < 0.5f) return String ("free");
        if (v >= 1000.0f) return String (v / 1000.0f, 2) + " s";
        return String (roundToInt (v)) + " ms";
    };
    auto skewed = [] (float lo, float hi, float centre, float step = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, da sinistra a destra e dall'alto in basso:
    // la tabella dei simboli riga per riga (forte, debole, normale: attacco, coda, lunghezza),
    // poi le due colonne a destra (soglia, durata attacco, precisione, mix, volume), poi la
    // riga dell'avvio (Avvio, quantizza avvio, riferimento).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    const StringArray commands { "attack", "tail", "length" };
    for (int i = 0; i < 3; ++i)
    {
        const String id (symbolIds[i]), section (symbolNames[i]);
        const bool shortSection = paramnames::sectionNeedsShort (section, commands);
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "attacco_" + id, 1 }, paramnames::name (section, "attack", shortSection),
                                                      NormalisableRange<float> (-24.0f, 24.0f, 0.1f), defAttack[i],
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "coda_" + id, 1 }, paramnames::name (section, "tail", shortSection),
                                                      NormalisableRange<float> (-24.0f, 24.0f, 0.1f), defTail[i],
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "lunghezza_" + id, 1 }, paramnames::name (section, "length", shortSection),
                                                      skewed (0.0f, 2000.0f, 200.0f, 1.0f), 0.0f,
                                                      AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (length)));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "soglia", 1 }, paramnames::name ("Threshold"),
                                                  NormalisableRange<float> (1.0f, 12.0f, 0.1f), 4.5f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (
                                                      [] (float v, int) { return String (v, 1) + " dB"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "durataAttacco", 1 }, paramnames::name ("Attack time"),
                                                  skewed (1.0f, 100.0f, 15.0f, 0.1f), 15.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "precisione", 1 }, paramnames::name ("Precision"), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, paramnames::name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, paramnames::name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, paramnames::name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, paramnames::name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, paramnames::name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

AccentiProcessor::AccentiProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Accenti", createLayout())
{
    for (int i = 0; i < 3; ++i)
    {
        const juce::String id (symbolIds[i]);
        pAttack[(size_t) i] = apvts.getRawParameterValue ("attacco_" + id);
        pTail[(size_t) i] = apvts.getRawParameterValue ("coda_" + id);
        pLength[(size_t) i] = apvts.getRawParameterValue ("lunghezza_" + id);
    }
    pAttackTime = apvts.getRawParameterValue ("durataAttacco");
    pThreshold = apvts.getRawParameterValue ("soglia");
    pPrecision = apvts.getRawParameterValue ("precisione");
    pMix = apvts.getRawParameterValue ("mix");
    pVolume = apvts.getRawParameterValue ("volume");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setTimesText (defaultTimes);
    setAccentsText (defaultAccents);
    engine.prepare (48000.0, 2);
    startTimerHz (10);
}

bool AccentiProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void AccentiProcessor::updateLatency()
{
    const int want = engine.latencyFor (pPrecision->load() >= 0.5f);
    if (getLatencySamples() != want) setLatencySamples (want);
}

void AccentiProcessor::timerCallback() { updateLatency(); }

void AccentiProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    lastRate = sampleRate;
    updateLatency();
    linesDirty = true;
    limiter.prepare (sampleRate);
}

accenti::Params AccentiProcessor::currentParams() const
{
    accenti::Params p;
    for (size_t i = 0; i < 3; ++i)
        p.shapes[i] = { (double) pAttack[i]->load(), (double) pTail[i]->load(), pLength[i]->load() < 0.5f ? 0.0 : (double) pLength[i]->load() };
    p.attackMs = juce::jlimit (1.0, 100.0, (double) pAttackTime->load());
    p.thresholdDb = juce::jlimit (1.0, 12.0, (double) pThreshold->load());
    p.precision = pPrecision->load() >= 0.5f;
    p.mix = juce::jlimit (0.0, 1.0, pMix->load() / 100.0);
    p.outGain = juce::Decibels::decibelsToGain ((double) pVolume->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (accenti::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void AccentiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
            engine.setAccents (pendingAccents);
            linesDirty = false;
        }
    }

    accenti::Transport t;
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

bool AccentiProcessor::setTimesText (const juce::String& text)
{ return storeLine (text, accenti::parseTimes, uiTimes, pendingTimes, linesLock, linesDirty, apvts.state, "times"); }
bool AccentiProcessor::setAccentsText (const juce::String& text)
{ return storeLine (text, accenti::parseAccents, uiAccents, pendingAccents, linesLock, linesDirty, apvts.state, "accents"); }

juce::String AccentiProcessor::getTimesText() const   { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String AccentiProcessor::getAccentsText() const { return apvts.state.getProperty ("accents", defaultAccents).toString(); }

// ------------------------------------------------------------------ preset

void AccentiProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, accenti::numPresets()))
        return;
    accenti::applyPresetParameters (apvts, index);
    setTimesText (accenti::presetTimes (index));
    setAccentsText (accenti::presetAccents (index));
    accenti::storePresetName (apvts.state, accenti::presetName (index));
    ++textsCounter;
    presetCounter = presetCounter.load() + 1;
}

int AccentiProcessor::currentPresetIndex() const
{
    return accenti::presetIndex (accenti::presetNameFromState (apvts.state));
}

// ------------------------------------------------------------------ stato

void AccentiProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void AccentiProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setAccentsText (getAccentsText())) setAccentsText (defaultAccents);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            ++textsCounter;
            presetCounter = presetCounter.load() + 1;
            updateLatency();
        }
}

juce::AudioProcessorEditor* AccentiProcessor::createEditor() { return new AccentiEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AccentiProcessor(); }
