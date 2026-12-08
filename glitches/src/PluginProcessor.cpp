#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* defaultSequence = "skip - - hole loop - bit -";
    const char* weightIds[] = { "wSkip", "wLoop", "wHole", "wBits", "wNone" };

    float dbToGain (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }
}

juce::AudioProcessorValueTreeState::ParameterLayout ErroriProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return v >= 100.0f ? String (roundToInt (v)) + " ms" : String (v, 1) + " ms"; };
    const auto passi   = [] (float v, int) { return String (v, 2) + (std::abs (v - 1.0f) < 1e-4f ? " step" : " steps"); };
    auto skewed = [] (float lo, float hi, float centre)
    {
        NormalisableRange<float> r (lo, hi, 0.0f);
        r.setSkewForCentre (centre);
        return r;
    };
    auto pct = [&] (const char* id, const String& name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 100.0f, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (percent));
    };
    auto steps = [&] (const char* id, const String& name, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, skewed (0.25f, 8.0f, 1.0f), def,
                                                      AudioParameterFloatAttributes().withLabel ("steps").withStringFromValueFunction (passi));
    };
    auto ms = [&] (const char* id, const String& name, float lo, float hi, float centre, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, skewed (lo, hi, centre), def,
                                                      AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis));
    };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra:
    // griglia (passo, casualita', dissolvenza), uscita (originale, errori), avvio (Avvio,
    // quantizza avvio, riferimento), poi la tabella riga per riga: salto (peso, frammento,
    // scatti), loop (peso, frammento, durata), buco (peso, durata), bit (peso, quantita',
    // durata), nessuno (peso).
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "grid", 1 }, name ("Step"), StringArray { "1/16", "1/32", "1/64" }, 0));
    l.add (pct ("randomness", name (String::fromUTF8 ("Randomness")), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, name ("Fade"), skewed (0.0f, 20.0f, 3.0f), 1.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, name ("Dry"), NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wet", 1 }, name ("Glitches"), NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));

    const juce::StringArray skipCmd { "fragment", "jumps" }, loopCmd { "fragment", "length" }, bitCmd { String::fromUTF8 ("amount"), "length" };
    const bool shortSkip = paramnames::sectionNeedsShort ("Skip", skipCmd);
    const bool shortLoop = paramnames::sectionNeedsShort ("Loop", loopCmd);
    const bool shortBit  = paramnames::sectionNeedsShort ("Bit", bitCmd);
    l.add (pct ("wSkip", name ("Skip weight"), 25.0f));
    l.add (ms ("skipFrag", name ("Skip", "fragment", shortSkip), 10.0f, 250.0f, 50.0f, 40.0f));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "skipRepeats", 1 }, name ("Skip", "jumps", shortSkip), 1, 8, 3));
    l.add (pct ("wLoop", name ("Loop weight"), 25.0f));
    l.add (ms ("loopFrag", name ("Loop", "fragment", shortLoop), 5.0f, 100.0f, 25.0f, 20.0f));
    l.add (steps ("loopLen", name ("Loop", "length", shortLoop), 1.0f));
    l.add (pct ("wHole", name ("Hole weight"), 25.0f));
    l.add (steps ("holeLen", name ("Hole", "length", false), 0.5f));
    l.add (pct ("wBits", name ("Bit weight"), 25.0f));
    l.add (pct ("bitAmount", name ("Bit", String::fromUTF8 ("amount"), shortBit), 60.0f));
    l.add (steps ("bitLen", name ("Bit", "length", shortBit), 1.0f));
    l.add (pct ("wNone", name ("None weight"), 50.0f));
    return l;
}

ErroriProcessor::ErroriProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Errori", createLayout())
{
    pGrid = apvts.getRawParameterValue ("grid");
    pRandom = apvts.getRawParameterValue ("randomness");
    for (size_t i = 0; i < pWeight.size(); ++i) pWeight[i] = apvts.getRawParameterValue (weightIds[i]);
    pSkipFrag = apvts.getRawParameterValue ("skipFrag");
    pSkipRep = apvts.getRawParameterValue ("skipRepeats");
    pLoopFrag = apvts.getRawParameterValue ("loopFrag");
    pLoopLen = apvts.getRawParameterValue ("loopLen");
    pHoleLen = apvts.getRawParameterValue ("holeLen");
    pBitLen = apvts.getRawParameterValue ("bitLen");
    pBitAmount = apvts.getRawParameterValue ("bitAmount");
    pFade = apvts.getRawParameterValue ("fade");
    pDry = apvts.getRawParameterValue ("dry");
    pWet = apvts.getRawParameterValue ("wet");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");
    setSequenceText (defaultSequence);
}

bool ErroriProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void ErroriProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels()));
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        engine.setSequence (pendingSeq);
    }
    seqDirty = false;
    limiter.prepare (sampleRate);
}

errori::Params ErroriProcessor::currentParams() const
{
    errori::Params p;
    const int g = juce::jlimit (0, 2, (int) std::lround (pGrid->load()));
    p.stepQ = g == 0 ? 0.25 : (g == 1 ? 0.125 : 0.0625);
    p.randomness = pRandom->load() / 100.0;
    for (size_t i = 0; i < pWeight.size(); ++i) p.weights[i] = pWeight[i]->load() / 100.0;
    p.kinds[0].fragmentMs = pSkipFrag->load();
    p.kinds[0].repeats = (int) std::lround (pSkipRep->load());
    p.kinds[1].fragmentMs = pLoopFrag->load();
    p.kinds[1].steps = pLoopLen->load();
    p.kinds[2].steps = pHoleLen->load();
    p.kinds[3].steps = pBitLen->load();
    p.kinds[3].amount = pBitAmount->load() / 100.0;
    p.fadeMs = pFade->load();
    p.dryGain = dbToGain (pDry->load());
    p.wetGain = dbToGain (pWet->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (errori::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void ErroriProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (seqDirty.load())
    {
        const juce::SpinLock::ScopedTryLockType lock (seqLock);
        if (lock.isLocked())
        {
            engine.setSequence (pendingSeq);
            seqDirty = false;
        }
    }

    errori::Transport t;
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

bool ErroriProcessor::setSequenceText (const juce::String& text)
{
    errori::Sequence s;
    if (! errori::parseSequence (text.toStdString(), s))
        return false;
    uiSeq = s;
    apvts.state.setProperty ("sequence", text.trim(), nullptr);
    {
        const juce::SpinLock::ScopedLockType lock (seqLock);
        pendingSeq = s;
    }
    seqDirty = true;
    return true;
}

juce::String ErroriProcessor::getSequenceText() const
{
    return apvts.state.getProperty ("sequence", defaultSequence).toString();
}

void ErroriProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ErroriProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            if (! setSequenceText (getSequenceText()))
                setSequenceText (defaultSequence);
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            erroripresets::storePresetName (apvts.state, erroripresets::presetNameFromState (apvts.state));
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void ErroriProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, erroripresets::numPresets()))
        return;
    erroripresets::applyPresetParameters (apvts, index);
    setSequenceText (erroripresets::presetSequence (index));
    erroripresets::storePresetName (apvts.state, erroripresets::presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int ErroriProcessor::currentPresetIndex() const
{
    return erroripresets::presetIndex (erroripresets::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* ErroriProcessor::createEditor() { return new ErroriEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ErroriProcessor(); }
