#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes    = "4 4 8";
    const char* defaultTerrains = "1 3 5~";
    const char* shapeIds[terreno::numTerrains] = { "shapeWaves", "shapeSteps", "shapeRidges", "shapeSpiral", "shapeNoise", "shapeHill" };
}

juce::AudioProcessorValueTreeState::ParameterLayout TerrenoProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto u8 = [] (const char* s) { return String::fromUTF8 (s); };
    const auto comma = [] (float v, int dec) { return String (v, dec); };
    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [comma] (float v, int) { return (v > 0.04f ? "+" : "") + comma (v, 1) + " dB"; };
    const auto degrees = [] (float v, int) { return String (roundToInt (v)) + juce::String::fromUTF8 ("°"); };
    const auto millis  = [comma] (float v, int)
    {
        if (v < 1.0f) return comma (v, 2) + " ms";
        if (v < 10.0f) return comma (v, 1) + " ms";
        return String (roundToInt (v)) + " ms";
    };
    const auto shift = [comma] (float v, int) { return (v > 0.004f ? "+" : "") + comma (v, 2); };
    const auto stepsCount = [] (float v, int) { return String (roundToInt (2.0f + 22.0f * v / 100.0f)) + " steps"; };
    const auto turns = [comma] (float v, int) { return comma (0.3f + 3.7f * v / 100.0f, 1) + " turns"; };
    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };
    const auto pct = AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent);

    // L'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // terreno (terreno, Profondita', Cammino), forma (i sei controlli), posizione (rotazione,
    // spostamento x e y), coordinate (asse y, ritardo, stereo, Allarga), uscita (Qualita', Mix,
    // compensa livello, Volume), pattern (Pattern, Dissolvenza), nel tempo (Avvio, quantizza
    // avvio, riferimento).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    StringArray terrainNames;
    for (int i = 0; i < terreno::numTerrains; ++i) terrainNames.add (u8 (terreno::terrainName (i)));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "terrain", 1 }, name ("Terrain"), terrainNames, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, name (u8 ("Depth")), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 70.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "walk", 1 }, name ("Path"), NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shapeWaves", 1 }, name (u8 ("Waves density")), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shapeSteps", 1 }, name ("Steps number"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (stepsCount)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shapeRidges", 1 }, name ("Ridges sharpness"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shapeSpiral", 1 }, name ("Spiral turns"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (turns)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shapeNoise", 1 }, name ("Noise scale"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shapeHill", 1 }, name ("Hill height"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 60.0f, pct));

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "rotation", 1 }, name ("Rotation"), NormalisableRange<float> (-180.0f, 180.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel (u8 ("°")).withStringFromValueFunction (degrees)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shiftX", 1 }, name ("Shift x"), NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (shift)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "shiftY", 1 }, name ("Shift y"), NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction (shift)));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ySource", 1 }, name ("Y axis"), StringArray { "Delay", "Envelope" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "delay", 1 }, name ("Delay"), skewed ((float) terreno::minDelayMs, (float) terreno::maxDelayMs, 2.0f), 1.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stereo", 1 }, name ("Stereo"), StringArray { "Separate channels", "Coordinates" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "spread", 1 }, name ("Widen"), NormalisableRange<float> (0.0f, 90.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel (u8 ("°")).withStringFromValueFunction (degrees)));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "quality", 1 }, name (u8 ("Quality")), StringArray { u8 ("2×"), u8 ("4×"), u8 ("8×") }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "comp", 1 }, name ("Level compensation"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pattern", 1 }, name ("Pattern"), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, name ("Fade"), skewed (0.0f, 50.0f, 6.0f), 3.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));

    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

TerrenoProcessor::TerrenoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Terreno", createLayout())
{
    pTerrain = apvts.getRawParameterValue ("terrain");
    pDepth = apvts.getRawParameterValue ("depth");
    pWalk = apvts.getRawParameterValue ("walk");
    for (int i = 0; i < terreno::numTerrains; ++i) pShape[(size_t) i] = apvts.getRawParameterValue (shapeIds[i]);
    pRotation = apvts.getRawParameterValue ("rotation");
    pShiftX = apvts.getRawParameterValue ("shiftX");
    pShiftY = apvts.getRawParameterValue ("shiftY");
    pYSource = apvts.getRawParameterValue ("ySource");
    pDelay = apvts.getRawParameterValue ("delay");
    pStereo = apvts.getRawParameterValue ("stereo");
    pSpread = apvts.getRawParameterValue ("spread");
    pQuality = apvts.getRawParameterValue ("quality");
    pMix = apvts.getRawParameterValue ("mix");
    pComp = apvts.getRawParameterValue ("comp");
    pOut = apvts.getRawParameterValue ("out");
    pPattern = apvts.getRawParameterValue ("pattern");
    pFade = apvts.getRawParameterValue ("fade");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setTimesText (defaultTimes);
    setTerrainsText (defaultTerrains);
    engine.prepare (48000.0, 2);
    updateLatency();
    startTimerHz (10);
}

bool TerrenoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void TerrenoProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    lastRate = sampleRate;
    updateLatency();
    linesDirty = true;
}

// La latenza dipende dalla Qualita': pochi campioni, dichiarati all'host. Si aggiorna dal
// thread dei messaggi quando cambia.
void TerrenoProcessor::updateLatency()
{
    const int stages = juce::jlimit (1, 3, (int) std::lround (pQuality->load()) + 1);
    const int want = engine.latencyFor (stages);
    if (want != getLatencySamples()) setLatencySamples (want);
}

terreno::Params TerrenoProcessor::currentParams() const
{
    terreno::Params p;
    p.terrain = juce::jlimit (0, terreno::numTerrains - 1, (int) std::lround (pTerrain->load()));
    p.depth = juce::jlimit (0.0, 1.0, pDepth->load() / 100.0);
    p.walkDb = juce::jlimit (-24.0, 24.0, (double) pWalk->load());
    for (int i = 0; i < terreno::numTerrains; ++i)
        p.shape[(size_t) i] = juce::jlimit (0.0, 1.0, pShape[(size_t) i]->load() / 100.0);
    p.rotationDeg = pRotation->load();
    p.shiftX = pShiftX->load();
    p.shiftY = pShiftY->load();
    p.ySource = pYSource->load() >= 0.5f ? terreno::YSource::envelope : terreno::YSource::delay;
    p.delayMs = pDelay->load();
    p.stereo = pStereo->load() >= 0.5f ? terreno::StereoMode::coordinates : terreno::StereoMode::separate;
    p.spreadDeg = pSpread->load();
    p.qualityStages = juce::jlimit (1, 3, (int) std::lround (pQuality->load()) + 1);
    p.mix = juce::jlimit (0.0, 1.0, pMix->load() / 100.0);
    p.compensate = pComp->load() >= 0.5f;
    p.volumeDb = pOut->load();
    p.pattern = pPattern->load() >= 0.5f;
    p.fadeMs = juce::jlimit (0.0, 50.0, (double) pFade->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (terreno::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void TerrenoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
            engine.setTerrains (pendingTerrains);
            linesDirty = false;
        }
    }

    terreno::Transport t;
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

bool TerrenoProcessor::setTimesText (const juce::String& text)
{ return storeLine (text, terreno::parseTimes, uiTimes, pendingTimes, linesLock, linesDirty, apvts.state, "times"); }
bool TerrenoProcessor::setTerrainsText (const juce::String& text)
{ return storeLine (text, terreno::parseTerrains, uiTerrains, pendingTerrains, linesLock, linesDirty, apvts.state, "terrains"); }

juce::String TerrenoProcessor::getTimesText() const    { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String TerrenoProcessor::getTerrainsText() const { return apvts.state.getProperty ("terrains", defaultTerrains).toString(); }

// ------------------------------------------------------------------ stato

void TerrenoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void TerrenoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setTerrainsText (getTerrainsText())) setTerrainsText (defaultTerrains);
            ++textsCounter;
            updateLatency();
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            terrenopresets::storePresetName (apvts.state, terrenopresets::presetNameFromState (apvts.state));
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void TerrenoProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, terrenopresets::numPresets()))
        return;
    terrenopresets::applyPresetParameters (apvts, index);
    setTimesText (terrenopresets::presetTimes (index));
    setTerrainsText (terrenopresets::presetTerrains (index));
    ++textsCounter;
    terrenopresets::storePresetName (apvts.state, terrenopresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int TerrenoProcessor::currentPresetIndex() const
{
    return terrenopresets::presetIndex (terrenopresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* TerrenoProcessor::createEditor() { return new TerrenoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TerrenoProcessor(); }
