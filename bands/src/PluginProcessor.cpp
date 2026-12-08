#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    // Righe predefinite: bande basse su valori lunghi, bande alte su valori brevi, lunghezze
    // diverse cosi' le righe sfasano. Con 8 bande valgono le prime 8.
    const char* defaultTimes[bande::maxBands] = {
        "8", "6", "3 3 2", "5", "2 2 2s", "3", "2t 2t 2t 2", "1 1 2s",
        "2", "1 2", "1 1 1s", "1/2 1/2 1 2s", "1 1s 1 1 1s", "1", "1t 1t 1t", "1/2 1/2 1s" };

    juce::String hzParam (float v)
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }

    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return juce::NormalisableRange<float> (lo, hi,
            [] (float s, float e, float v) { return s * std::pow (e / s, v); },
            [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
            [] (float s, float e, float v) { return juce::jlimit (s, e, v < 1000.0f ? std::round (v) : std::round (v / 10.0f) * 10.0f); });
    }
}

juce::String BandeProcessor::defaultCellText (int row, Cell c)
{
    row = juce::jlimit (0, bande::maxBands - 1, row);
    switch (c)
    {
        case Cell::times:   return defaultTimes[row];
        case Cell::attack:  return "2";
        case Cell::release: return juce::String (juce::roundToInt (400.0 * std::pow (0.15, row / 15.0)));
        case Cell::volume:  return "0";
    }
    return {};
}

juce::String BandeProcessor::defaultCentersText() { return "80 160 320 640 1.25k 2.5k 5k 10k"; }

juce::AudioProcessorValueTreeState::ParameterLayout BandeProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return String (v, 1) + " dB"; };
    const auto hz = [] (float v, int) { return hzParam (v); };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, da sinistra a destra e dall'alto in basso:
    // la prima riga (bande, distribuzione, frequenza minima e massima, profondita', mix, volume),
    // poi la riga dell'avvio (Avvio, quantizza avvio, riferimento).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    const StringArray freqCommands { "min", "max" };
    const bool shortFreq = paramnames::sectionNeedsShort ("Frequency", freqCommands);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bands", 1 }, paramnames::name ("Bands"), StringArray { "8", "16" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "dist", 1 }, paramnames::name ("Distribution"), StringArray { "Uniform in octaves", "Manual" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fmin", 1 }, paramnames::name ("Frequency", "min", shortFreq), logRange (20.0f, 2000.0f), 60.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hz)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fmax", 1 }, paramnames::name ("Frequency", "max", shortFreq), logRange (1000.0f, 20000.0f), 16000.0f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hz)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, paramnames::name (String::fromUTF8 ("Depth")), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, paramnames::name ("Mix"), NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "out", 1 }, paramnames::name ("Volume"), NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, paramnames::name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, paramnames::name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, paramnames::name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

BandeProcessor::BandeProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Bande", createLayout())
{
    pBands = apvts.getRawParameterValue ("bands");
    pDist = apvts.getRawParameterValue ("dist");
    pFmin = apvts.getRawParameterValue ("fmin");
    pFmax = apvts.getRawParameterValue ("fmax");
    pDepth = apvts.getRawParameterValue ("depth");
    pMix = apvts.getRawParameterValue ("mix");
    pOut = apvts.getRawParameterValue ("out");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    loadTextsFromState();
    engine.prepare (48000.0, 2);
    setLatencySamples (engine.latencySamples());
}

bool BandeProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void BandeProcessor::prepareToPlay (double sampleRate, int)
{
    currentSr = sampleRate;
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    setLatencySamples (engine.latencySamples());
    linesDirty = true;
}

bande::Params BandeProcessor::currentParams() const
{
    bande::Params p;
    p.bands = pBands->load() >= 0.5f ? 16 : 8;
    p.manual = pDist->load() >= 0.5f;
    p.fmin = juce::jlimit (20.0, 2000.0, (double) pFmin->load());
    p.fmax = juce::jlimit (1000.0, 20000.0, (double) pFmax->load());
    p.depth = juce::jlimit (0.0, 1.0, pDepth->load() / 100.0);
    p.mix = juce::jlimit (0.0, 1.0, pMix->load() / 100.0);
    p.outGain = juce::Decibels::decibelsToGain ((double) pOut->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (bande::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void BandeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (linesDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (linesLock);
        if (lock.isLocked())
        {
            engine.setRows (pendingRows);
            engine.setCenters (pendingCenters);
            linesDirty = false;
        }
    }

    bande::Transport t;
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

juce::String BandeProcessor::key (int row, Cell c)
{
    static const char* prefix[] = { "t", "a", "r", "v" };
    return prefix[(int) c] + juce::String (row);
}

bool BandeProcessor::parseCell (int row, Cell c, const juce::String& text, bande::BandRow& r) const
{
    juce::ignoreUnused (row);
    const std::string s = text.toStdString();
    std::string why;
    switch (c)
    {
        case Cell::times:   return bande::parseTimes (s, r.times);
        case Cell::attack:  return bande::parseAttack (s, r.attackMs, why);
        case Cell::release: return bande::parseRelease (s, r.releaseMs, why);
        case Cell::volume:  return bande::parseVolume (s, r.volDb, r.mute, why);
    }
    return false;
}

void BandeProcessor::pushRows()
{
    { const juce::SpinLock::ScopedLockType sl (linesLock); pendingRows = uiRows; pendingCenters = uiCenters; }
    linesDirty = true;
}

bool BandeProcessor::setCellText (int row, Cell c, const juce::String& text)
{
    if (row < 0 || row >= bande::maxBands) return false;
    bande::BandRow r = uiRows[(size_t) row];
    if (! parseCell (row, c, text, r)) return false;
    uiRows[(size_t) row] = r;
    apvts.state.setProperty (key (row, c), text.trim(), nullptr);
    pushRows();
    return true;
}

juce::String BandeProcessor::getCellText (int row, Cell c) const
{
    return apvts.state.getProperty (key (row, c), defaultCellText (row, c)).toString();
}

bool BandeProcessor::setCentersText (const juce::String& text)
{
    std::vector<double> c;
    std::string why;
    // il numero di frequenze si controlla al momento dell'uso (dipende da 8 o 16 bande)
    if (! bande::parseCenters (text.toStdString(), 0, currentSr, c, why)) return false;
    uiCenters = c;
    apvts.state.setProperty ("freqs", text.trim(), nullptr);
    pushRows();
    return true;
}

juce::String BandeProcessor::getCentersText() const { return apvts.state.getProperty ("freqs", defaultCentersText()).toString(); }

void BandeProcessor::loadTextsFromState()
{
    for (int row = 0; row < bande::maxBands; ++row)
        for (Cell c : { Cell::times, Cell::attack, Cell::release, Cell::volume })
        {
            bande::BandRow r = uiRows[(size_t) row];
            if (parseCell (row, c, getCellText (row, c), r)) uiRows[(size_t) row] = r;
            else
            {
                parseCell (row, c, defaultCellText (row, c), r);
                uiRows[(size_t) row] = r;
                apvts.state.removeProperty (key (row, c), nullptr);
            }
        }
    if (! setCentersText (getCentersText()))
    {
        apvts.state.removeProperty ("freqs", nullptr);
        setCentersText (defaultCentersText());
    }
    pushRows();
}

// ------------------------------------------------------------------ preset

void BandeProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, bande::numPresets()))
        return;
    bande::applyPresetParameters (apvts, index);
    for (int row = 0; row < bande::maxBands; ++row)
        for (Cell c : { Cell::times, Cell::attack, Cell::release, Cell::volume })
            setCellText (row, c, bande::presetCellText (index, row, (int) c, defaultCellText (row, c)));
    setCentersText (bande::presetCentersText (index, defaultCentersText()));
    bande::storePresetName (apvts.state, bande::presetName (index));
    ++textsCounter;
    presetCounter = presetCounter.load() + 1;
}

int BandeProcessor::currentPresetIndex() const
{
    return bande::presetIndex (bande::presetNameFromState (apvts.state));
}

// ------------------------------------------------------------------ stato

void BandeProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BandeProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* BandeProcessor::createEditor() { return new BandeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BandeProcessor(); }
