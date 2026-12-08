#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes   = "2 2 1 1 2";
    const char* defaultLevels  = "0 100~ 40 80";
    const char* defaultNotes   = "A2 E3~ C4 G3";
    const char* defaultAccents = "> - .";
    const char* defaultCurve   = "0:0 0.15:1 1:0.4";
}

juce::AudioProcessorValueTreeState::ParameterLayout WahProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return v >= 100.0f ? String (roundToInt (v)) + " ms" : String (v, 1) + " ms"; };
    const auto hertz   = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
    const auto octaves = [] (float v, int) { return String (v, 2) + " oct"; };
    const auto times   = [] (float v, int) { return String::fromUTF8 ("× ") + String (v, 2); };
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
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, name ("Positions"),
                                                   StringArray { String::fromUTF8 ("0–100"), "Notes", "Follows the note" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "motion", 1 }, name ("Movement"), StringArray { "Pattern", "Pedal" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pedal", 1 }, name ("Pedal"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ratio", 1 }, name ("Ratio"), skewed (0.5f, 8.0f, 2.0f), 2.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (times)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, name ("Glide"), NormalisableRange<float> (1.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "accent", 1 }, name ("Accent"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "closed", 1 }, name ("Closed"), skewed (30.0f, 2000.0f, 300.0f), 350.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hertz)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "open", 1 }, name ("Open"), skewed (200.0f, 12000.0f, 2000.0f), 2200.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hertz)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "resonance", 1 }, name ("Resonance"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 45.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "curveOn", 1 }, name ("Per-note curve"), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "curveMs", 1 }, name ("Curve length"), skewed (20.0f, 4000.0f, 400.0f), 300.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "curveDepth", 1 }, name (String::fromUTF8 ("Curve depth")),
                                                  NormalisableRange<float> (0.0f, 4.0f, 0.01f), 2.0f,
                                                  AudioParameterFloatAttributes().withLabel ("oct").withStringFromValueFunction (octaves)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "sens", 1 }, name (String::fromUTF8 ("Attack sensitivity")),
                                                  NormalisableRange<float> (3.0f, 24.0f, 0.1f), 9.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    return l;
}

WahProcessor::WahProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Wah", createLayout())
{
    pMode = apvts.getRawParameterValue ("mode");
    pMotion = apvts.getRawParameterValue ("motion");
    pPedal = apvts.getRawParameterValue ("pedal");
    pClosed = apvts.getRawParameterValue ("closed");
    pOpen = apvts.getRawParameterValue ("open");
    pReso = apvts.getRawParameterValue ("resonance");
    pAccent = apvts.getRawParameterValue ("accent");
    pGlide = apvts.getRawParameterValue ("glide");
    pRatio = apvts.getRawParameterValue ("ratio");
    pCurveOn = apvts.getRawParameterValue ("curveOn");
    pCurveMs = apvts.getRawParameterValue ("curveMs");
    pCurveDepth = apvts.getRawParameterValue ("curveDepth");
    pSens = apvts.getRawParameterValue ("sens");
    pMix = apvts.getRawParameterValue ("mix");
    pOut = apvts.getRawParameterValue ("out");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setTimesText (defaultTimes);
    setLevelsText (defaultLevels);
    setNotesText (defaultNotes);
    setAccentsText (defaultAccents);
    setCurveText (defaultCurve);
    engine.prepare (48000.0, 2);
    updateLatency();
    startTimerHz (10);
}

bool WahProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void WahProcessor::prepareToPlay (double sampleRate, int)
{
    currentSr = sampleRate;
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    updateLatency();
    linesDirty = true;
    limiter.prepare (sampleRate);
}

// La latenza c'e' solo in "segue la nota": si aggiorna dal thread dei messaggi quando cambia il modo.
void WahProcessor::updateLatency()
{
    const auto mode = (wah::PosMode) juce::jlimit (0, 2, (int) std::lround (pMode->load()));
    const int want = engine.latencyFor (mode);
    if (want != getLatencySamples()) setLatencySamples (want);
}

void WahProcessor::timerCallback() { updateLatency(); }

wah::Params WahProcessor::currentParams() const
{
    wah::Params p;
    p.mode = (wah::PosMode) juce::jlimit (0, 2, (int) std::lround (pMode->load()));
    p.usePattern = pMotion->load() < 0.5f;
    p.pedal = pPedal->load() / 100.0;
    p.closedHz = pClosed->load();
    p.openHz = pOpen->load();
    p.resonance = pReso->load() / 100.0;
    p.accent = pAccent->load() / 100.0;
    p.glide = juce::jlimit (0.01, 1.0, pGlide->load() / 100.0);
    p.ratio = juce::jmax (0.25f, pRatio->load());
    p.curveOn = pCurveOn->load() >= 0.5f;
    p.curveMs = pCurveMs->load();
    p.curveDepthOct = pCurveDepth->load();
    p.sensitivityDb = pSens->load();
    p.mix = pMix->load() / 100.0;
    p.outGain = juce::Decibels::decibelsToGain ((double) pOut->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (wah::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void WahProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
            engine.setLevels (pendingLevels);
            engine.setNotes (pendingNotes);
            engine.setAccents (pendingAccents);
            engine.setCurve (pendingCurve);
            linesDirty = false;
        }
    }

    wah::Transport t;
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

bool WahProcessor::setTimesText (const juce::String& text)
{ return storeLine (text, wah::parseTimes, uiTimes, pendingTimes, linesLock, linesDirty, apvts.state, "times"); }
bool WahProcessor::setLevelsText (const juce::String& text)
{ return storeLine (text, wah::parseLevels, uiLevels, pendingLevels, linesLock, linesDirty, apvts.state, "levels"); }
bool WahProcessor::setNotesText (const juce::String& text)
{ return storeLine (text, wah::parseNotes, uiNotes, pendingNotes, linesLock, linesDirty, apvts.state, "notes"); }
bool WahProcessor::setAccentsText (const juce::String& text)
{ return storeLine (text, wah::parseAccents, uiAccents, pendingAccents, linesLock, linesDirty, apvts.state, "accents"); }

bool WahProcessor::setCurveText (const juce::String& text)
{
    wah::Curve c;
    if (! wah::parseCurve (text.toStdString(), c)) return false;
    uiCurve = c;
    apvts.state.setProperty ("curve", juce::String (wah::curveToString (c)), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingCurve = c; }
    linesDirty = true;
    return true;
}

juce::String WahProcessor::getTimesText() const   { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String WahProcessor::getLevelsText() const  { return apvts.state.getProperty ("levels", defaultLevels).toString(); }
juce::String WahProcessor::getNotesText() const   { return apvts.state.getProperty ("notes", defaultNotes).toString(); }
juce::String WahProcessor::getAccentsText() const { return apvts.state.getProperty ("accents", defaultAccents).toString(); }
juce::String WahProcessor::getCurveText() const   { return apvts.state.getProperty ("curve", defaultCurve).toString(); }

// ------------------------------------------------------------------ stato

void WahProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void WahProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setLevelsText (getLevelsText())) setLevelsText (defaultLevels);
            if (! setNotesText (getNotesText())) setNotesText (defaultNotes);
            if (! setAccentsText (getAccentsText())) setAccentsText (defaultAccents);
            if (! setCurveText (getCurveText())) setCurveText (defaultCurve);
            ++textsCounter;
            updateLatency();
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void WahProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, wahpresets::numPresets()))
        return;
    wahpresets::applyPresetParameters (apvts, index);
    setTimesText (wahpresets::presetTimes (index));
    setLevelsText (wahpresets::presetLevels (index));
    setNotesText (wahpresets::presetNotes (index));
    setAccentsText (wahpresets::presetAccents (index));
    setCurveText (wahpresets::presetCurve (index));
    ++textsCounter;
    updateLatency();
    wahpresets::storePresetName (apvts.state, wahpresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int WahProcessor::currentPresetIndex() const
{
    return wahpresets::presetIndex (wahpresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* WahProcessor::createEditor() { return new WahEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WahProcessor(); }
