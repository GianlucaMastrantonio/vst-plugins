#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes = "4";
    const char* defaultChord = "C Eb G Bb";

    float dbToGain (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }
}

juce::AudioProcessorValueTreeState::ParameterLayout SpettroProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto signedPct = [] (float v, int) { const int r = roundToInt (v); return (r > 0 ? "+" : "") + String (r) + " %"; };
    const auto decibel = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    const StringArray onOff { "Off", "On" };

    auto pct = [&] (const char* id, const String& name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent));
    };
    auto db = [&] (const char* id, const String& name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (-60.0f, 6.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel));
    };

    // Dalla 0.4 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "photoOn", 1 }, name ("Snapshots"), onOff, 1));
    l.add (pct ("photoMix", name ("Snapshot blend"), 100.0f));
    l.add (pct ("photoGlide", name ("Transition"), 25.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "quality", 1 }, name (String::fromUTF8 ("Quality")),
                                                   StringArray { "Fine (about 40 ms)", "Fast (about 10 ms)" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "strongOn", 1 }, name (String::fromUTF8 ("Strongest harmonics")), onOff, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "strongN", 1 }, name ("How many harmonics"), 1, 32, 8));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "chordOn", 1 }, name ("Spectral chord"), onOff, 0));
    l.add (pct ("chordAmount", name (String::fromUTF8 ("Chord amount")), 100.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stretchOn", 1 }, name ("Stretch"), onOff, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "stretch", 1 }, name ("Stretch amount"), NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 30.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (signedPct)));
    l.add (db ("dry", name ("Dry"), -60.0f));
    l.add (db ("wet", name ("Effect"), 0.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

SpettroProcessor::SpettroProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Spettro", createLayout())
{
    pPhotoOn = apvts.getRawParameterValue ("photoOn");
    pPhotoMix = apvts.getRawParameterValue ("photoMix");
    pPhotoGlide = apvts.getRawParameterValue ("photoGlide");
    pStrongOn = apvts.getRawParameterValue ("strongOn");
    pStrongN = apvts.getRawParameterValue ("strongN");
    pChordOn = apvts.getRawParameterValue ("chordOn");
    pChordAmount = apvts.getRawParameterValue ("chordAmount");
    pStretchOn = apvts.getRawParameterValue ("stretchOn");
    pStretch = apvts.getRawParameterValue ("stretch");
    pQuality = apvts.getRawParameterValue ("quality");
    pDry = apvts.getRawParameterValue ("dry");
    pWet = apvts.getRawParameterValue ("wet");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");
    setTimesText (defaultTimes);
    setChordText (defaultChord);
    engine.prepare (48000.0, 2);
    updateLatency();
    startTimerHz (10);
}

SpettroProcessor::~SpettroProcessor() { stopTimer(); }

bool SpettroProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void SpettroProcessor::updateLatency()
{
    const auto q = pQuality->load() >= 0.5f ? spettro::Quality::fast : spettro::Quality::fine;
    const int l = engine.latencySamples (q);
    if (l != getLatencySamples())
        setLatencySamples (l);
}

void SpettroProcessor::timerCallback() { updateLatency(); }

void SpettroProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    {
        const juce::SpinLock::ScopedLockType lock (textLock);
        engine.setTimes (pendingTimes);
        engine.setChord (pendingChord);
    }
    timesDirty = false;
    chordDirty = false;
    prepared = true;
    updateLatency();
    limiter.prepare (sampleRate);
}

spettro::Params SpettroProcessor::currentParams() const
{
    spettro::Params p;
    p.photoOn = pPhotoOn->load() >= 0.5f;
    p.photoMix = pPhotoMix->load() / 100.0;
    p.photoGlide = pPhotoGlide->load() / 100.0;
    p.strongOn = pStrongOn->load() >= 0.5f;
    p.strongN = (int) std::lround (pStrongN->load());
    p.chordOn = pChordOn->load() >= 0.5f;
    p.chordAmount = pChordAmount->load() / 100.0;
    p.stretchOn = pStretchOn->load() >= 0.5f;
    p.stretch = pStretch->load() / 100.0;
    p.quality = pQuality->load() >= 0.5f ? spettro::Quality::fast : spettro::Quality::fine;
    p.dryGain = dbToGain (pDry->load());
    p.wetGain = dbToGain (pWet->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (spettro::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void SpettroProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (timesDirty.load() || chordDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (textLock);
        if (lock.isLocked())
        {
            if (timesDirty.load()) { engine.setTimes (pendingTimes); timesDirty = false; }
            if (chordDirty.load()) { engine.setChord (pendingChord); chordDirty = false; }
        }
    }

    spettro::Transport t;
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

bool SpettroProcessor::setTimesText (const juce::String& text)
{
    spettro::TimeLine t;
    if (! spettro::parseTimes (text.toStdString(), t))
        return false;
    uiTimes = t;
    apvts.state.setProperty ("times", text.trim(), nullptr);
    {
        const juce::SpinLock::ScopedLockType lock (textLock);
        pendingTimes = t;
    }
    timesDirty = true;
    return true;
}

bool SpettroProcessor::setChordText (const juce::String& text)
{
    spettro::Chord c;
    if (! spettro::parseChord (text.toStdString(), c))
        return false;
    uiChord = c;
    apvts.state.setProperty ("chord", text.trim(), nullptr);
    {
        const juce::SpinLock::ScopedLockType lock (textLock);
        pendingChord = c;
    }
    chordDirty = true;
    return true;
}

juce::String SpettroProcessor::getTimesText() const { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String SpettroProcessor::getChordText() const { return apvts.state.getProperty ("chord", juce::String::fromUTF8 (defaultChord)).toString(); }

void SpettroProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SpettroProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setChordText (getChordText())) setChordText (defaultChord);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void SpettroProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, spettropresets::numPresets()))
        return;
    spettropresets::applyPresetParameters (apvts, index);
    setTimesText (spettropresets::presetTimes (index));
    setChordText (spettropresets::presetChord (index));
    spettropresets::storePresetName (apvts.state, spettropresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int SpettroProcessor::currentPresetIndex() const
{
    return spettropresets::presetIndex (spettropresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* SpettroProcessor::createEditor() { return new SpettroEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SpettroProcessor(); }
