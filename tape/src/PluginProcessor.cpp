#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultTimes  = "4 2 2 4 4";
    const char* defaultSpeeds = "1 0~ 1~ 2 0.5r";
    constexpr float levelOff = -60.0f;   // in fondo alla corsa il livello e' spento

    double levelGain (float db) { return db <= levelOff + 0.01f ? 0.0 : juce::Decibels::decibelsToGain ((double) db); }
}

juce::AudioProcessorValueTreeState::ParameterLayout NastroProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto level   = [] (float v, int) { return v <= levelOff + 0.01f ? String ("off") : String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int)
    {
        if (v < 10.0f) return String (v, 1) + " ms";
        return String (roundToInt (v)) + " ms";
    };
    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // nastro (modo, scivolata, scivolata minima, dissolvenza, anti-aliasing), livello (livello
    // del nastro), nel tempo (Avvio, quantizza avvio, riferimento). Era gia' cosi'.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mix", 1 }, name ("Mode"), StringArray { "Insert", "Mix" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glide", 1 }, name ("Glide"), NormalisableRange<float> (1.0f, 100.0f, 0.1f), 100.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "glideMin", 1 }, name ("Min glide"), skewed (0.0f, 1000.0f, 100.0f), 20.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, name ("Fade"), skewed (0.0f, 50.0f, 6.0f), 3.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "antialias", 1 }, name ("Anti-aliasing"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tape", 1 }, name ("Tape level"), NormalisableRange<float> (levelOff, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (level)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

NastroProcessor::NastroProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Nastro", createLayout())
{
    pMix = apvts.getRawParameterValue ("mix");
    pGlide = apvts.getRawParameterValue ("glide");
    pGlideMin = apvts.getRawParameterValue ("glideMin");
    pFade = apvts.getRawParameterValue ("fade");
    pAntialias = apvts.getRawParameterValue ("antialias");
    pTape = apvts.getRawParameterValue ("tape");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    setTimesText (defaultTimes);
    setSpeedsText (defaultSpeeds);
    engine.prepare (48000.0, 2);
}

double NastroProcessor::getTailLengthSeconds() const
{
    // in Mix il nastro rilegge al massimo un passo di passato: il passo piu' lungo
    double longest = 0.0;
    for (int i = 0; i < uiTimes.size; ++i) longest = std::max (longest, uiTimes.steps[(size_t) i].len16);
    const double bpm = juce::jlimit (20.0, 999.0, lastBpm.load());
    return juce::jlimit (0.0, nastro::maxLagSec, longest / 4.0 * 60.0 / bpm);
}

bool NastroProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void NastroProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    lastRate = sampleRate;
    setLatencySamples (0);
    linesDirty = true;
    limiter.prepare (sampleRate);
}

nastro::Params NastroProcessor::currentParams() const
{
    nastro::Params p;
    p.mix = pMix->load() >= 0.5f ? nastro::Mix::mix : nastro::Mix::insert;
    p.glide = juce::jlimit (0.01, 1.0, pGlide->load() / 100.0);
    p.glideMinMs = juce::jlimit (0.0, 1000.0, (double) pGlideMin->load());
    p.fadeMs = juce::jlimit (0.0, 50.0, (double) pFade->load());
    p.antialias = pAntialias->load() >= 0.5f;
    p.tapeGain = levelGain (pTape->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (nastro::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void NastroProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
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
            engine.setSpeeds (pendingSpeeds);
            linesDirty = false;
        }
    }

    nastro::Transport t;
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

bool NastroProcessor::setTimesText (const juce::String& text)
{ return storeLine (text, nastro::parseTimes, uiTimes, pendingTimes, linesLock, linesDirty, apvts.state, "times"); }
bool NastroProcessor::setSpeedsText (const juce::String& text)
{ return storeLine (text, nastro::parseSpeeds, uiSpeeds, pendingSpeeds, linesLock, linesDirty, apvts.state, "speeds"); }

juce::String NastroProcessor::getTimesText() const  { return apvts.state.getProperty ("times", defaultTimes).toString(); }
juce::String NastroProcessor::getSpeedsText() const { return apvts.state.getProperty ("speeds", defaultSpeeds).toString(); }

// ------------------------------------------------------------------ stato

void NastroProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void NastroProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setTimesText (getTimesText())) setTimesText (defaultTimes);
            if (! setSpeedsText (getSpeedsText())) setSpeedsText (defaultSpeeds);
            ++textsCounter;
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            nastropresets::storePresetName (apvts.state, nastropresets::presetNameFromState (apvts.state));
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void NastroProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, nastropresets::numPresets()))
        return;
    nastropresets::applyPresetParameters (apvts, index);
    setTimesText (nastropresets::presetTimes (index));
    setSpeedsText (nastropresets::presetSpeeds (index));
    ++textsCounter;
    nastropresets::storePresetName (apvts.state, nastropresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int NastroProcessor::currentPresetIndex() const
{
    return nastropresets::presetIndex (nastropresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* NastroProcessor::createEditor() { return new NastroEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NastroProcessor(); }
