#include "RispostaProcessor.h"
#include "RispostaEditor.h"
#include "Quantize.h"
#include "../common/ParamNames.h"

using namespace impulsi;

namespace
{
    constexpr int chunkSize = 1024;
}

juce::AudioProcessorValueTreeState::ParameterLayout RispostaProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto oneDecimal = [] (float v, int) { return String (v, 1); };
    auto noDecimal  = [] (float v, int) { return String (v, 0); };

    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, juce::String::fromUTF8 ("Sensitivity"),
                                                  NormalisableRange<float> (0.0f, 100.0f), 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction (noDecimal)));
    NormalisableRange<float> dist (10.0f, 500.0f);
    dist.setSkewForCentre (60.0f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "minDistance", 1 }, paramnames::name ("Min distance"), dist, 50.0f,
                                                  AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (noDecimal)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "quantize", 1 }, "Quantization",
                                                   StringArray { "Off", "1/8", "1/16", "1/32" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "strongDb", 1 }, "Strong thresh.",
                                                  NormalisableRange<float> (-48.0f, 0.0f), -12.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (oneDecimal)));
    // Dalla 0.4 l'ordine e' quello dell'interfaccia: ascolto; casualita', Intona,
    // saturazione, originale, elettronica; Avvio, quantizza avvio, riferimento; poi i suoni.
    // Dalla 0.5 per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano.
    addRandomParameters (l);
    addSaturationParameter (l);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "dry", 1 }, "Dry",
                                                  NormalisableRange<float> (-60.0f, 6.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (oneDecimal)));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "wet", 1 }, "Electronic",
                                                  NormalisableRange<float> (-60.0f, 6.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (oneDecimal)));
    addStartParameters (l);
    addSoundParameters (l);
    return l;
}

RispostaProcessor::RispostaProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Risposta", createLayout()),
      sequenceWeak (apvts, "sequenceWeak", "click ping click digital"),
      sequenceStrong (apvts, "sequenceStrong", "sub ping")
{
    reader.init (apvts);
    pSens    = apvts.getRawParameterValue ("sensitivity");
    pMinDist = apvts.getRawParameterValue ("minDistance");
    pQuant   = apvts.getRawParameterValue ("quantize");
    pStrong  = apvts.getRawParameterValue ("strongDb");
    pDry     = apvts.getRawParameterValue ("dry");
    pWet     = apvts.getRawParameterValue ("wet");
    pRun        = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference  = apvts.getRawParameterValue ("reference");
    pSaturation = apvts.getRawParameterValue ("saturation");

    detector.prepare (48000.0);
    setLatencySamples (detector.latency());
}

void RispostaProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, impulsi::numPresets()))
        return;
    applyPresetParameters (apvts, index, true);
    sequenceWeak.setText (presetSequence (index, 1));
    sequenceStrong.setText (presetSequence (index, 2));
    storePresetName (apvts.state, presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int RispostaProcessor::currentPresetIndex() const
{
    return presetIndex (presetNameFromState (apvts.state));
}

void RispostaProcessor::reset()
{
    engine.reset();
    limiter.reset();
    detector.reset();
    std::fill (delayL.begin(), delayL.end(), 0.0f);
    std::fill (delayR.begin(), delayR.end(), 0.0f);
    delayPos = 0;
    queueCount = 0;
    sampleCounter = 0;
    wasPlaying = false;
}

bool RispostaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void RispostaProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.prepare (sampleRate);
    limiter.prepare (sampleRate);
    detector.prepare (sampleRate);
    setLatencySamples (detector.latency());

    delayLen = detector.latency();
    delayL.assign ((size_t) delayLen, 0.0f);
    delayR.assign ((size_t) delayLen, 0.0f);
    delayPos = 0;

    wetL.assign (chunkSize, 0.0f);
    wetR.assign (chunkSize, 0.0f);
    queueCount = 0;
    sampleCounter = 0;
    wasPlaying = false;
    sequenceWeak.markDirty();
    sequenceStrong.markDirty();
}

void RispostaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    sequenceWeak.pushTo (engine, 0);
    sequenceStrong.pushTo (engine, 1);
    reader.read (settings);
    detSettings.sensitivity = pSens->load() / 100.0;
    detSettings.minDistMs   = pMinDist->load();
    detSettings.strongDb    = pStrong->load();

    playing = false;
    double barQ = 4.0, barStart = 0.0;
    bool hasBarStart = false;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (const auto q = pos->getPpqPosition()) ppq = *q; else playing = false;
            if (const auto b = pos->getBpm()) bpm = *b;
            if (const auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barQ = 4.0 * ts->numerator / ts->denominator;
            if (const auto bs = pos->getPpqPositionOfLastBarStart()) { barStart = *bs; hasBarStart = true; }
        }
    if (! hasBarStart)
        barStart = std::floor (ppq / barQ + 1e-9) * barQ;
    if (playing && ! wasPlaying)
        engine.restart();
    wasPlaying = playing;

    // Avvio (dalla 0.2): conta il momento in cui l'evento esce, sulla linea del tempo del brano.
    refStart = pReference->load() > 0.5f;
    const auto quantStart = (StartQuant) juce::jlimit (0, 2, (int) pStartQuant->load());
    if (gate.update (pRun->load() > 0.5f, quantStart, playing, ppq, barQ, barStart) && refStart)
        engine.restart();

    const bool stereo = buffer.getNumChannels() > 1;
    float* left = buffer.getWritePointer (0);
    float* right = stereo ? buffer.getWritePointer (1) : nullptr;

    const double startPpq = ppq;
    const int total = buffer.getNumSamples();
    for (int done = 0; done < total; done += chunkSize)
    {
        const int n = juce::jmin (chunkSize, total - done);
        ppq = startPpq + done * bpm / (60.0 * sr);
        processChunk (left + done, right != nullptr ? right + done : nullptr, n);
    }
}

void RispostaProcessor::processChunk (float* left, float* right, int n)
{
    const double dq = bpm / (60.0 * sr);
    const int quant = (int) pQuant->load();
    const double grid = quant == 1 ? 0.5 : quant == 2 ? 0.25 : (quant == 3 ? 0.125 : 0.0);
    const float dryGain = juce::Decibels::decibelsToGain (pDry->load(), -60.0f);
    const float wetGain = juce::Decibels::decibelsToGain (pWet->load(), -60.0f);
    const int64_t chunkStart = sampleCounter;

    // 1. Riconoscimento e ritardo dell'originale.
    for (int i = 0; i < n; ++i)
    {
        const float inL = left[i];
        const float inR = right != nullptr ? right[i] : inL;
        risposta::Onset onset;
        if (detector.push (0.5f * (inL + inR), detSettings, onset))
        {
            // L'evento cade sul momento dell'attacco nell'uscita ritardata (o sulla griglia dopo).
            int64_t fire = onset.time + detector.latency();
            if (playing && grid > 0.0)
            {
                const double ppqOnset = ppq + i * dq - (double) (sampleCounter + i - onset.time) * dq;
                fire += risposta::samplesToNextGrid (ppqOnset, grid, 1.0 / dq);
            }

            Trigger t;
            t.slot = onset.strong ? 1 : 0;
            t.freqHz = onset.freqHz;
            t.velocity = velocityFromPeak (onset.peakDb);

            if (queueCount < (int) queue.size())
            {
                int k = queueCount++;
                while (k > 0 && queue[(size_t) k - 1].time > fire) { queue[(size_t) k] = queue[(size_t) k - 1]; --k; }
                queue[(size_t) k] = { fire, t };
            }

            lastPeakDb = (float) onset.peakDb;
            lastFreq = (float) onset.freqHz;
            lastStrong = onset.strong;
            lastCount = lastCount.load() + 1;
        }

        const float dL = delayL[(size_t) delayPos];
        const float dR = delayR[(size_t) delayPos];
        delayL[(size_t) delayPos] = inL;
        delayR[(size_t) delayPos] = inR;
        delayPos = (delayPos + 1) % delayLen;
        left[i] = dL * dryGain;
        if (right != nullptr) right[i] = dR * dryGain;
    }

    // 2. Suoni, con gli eventi al campione esatto.
    std::fill (wetL.begin(), wetL.begin() + n, 0.0f);
    std::fill (wetR.begin(), wetR.begin() + n, 0.0f);
    int pos = 0;
    while (queueCount > 0 && queue[0].time < chunkStart + n)
    {
        const int at = (int) juce::jlimit<int64_t> (0, n, queue[0].time - chunkStart);
        engine.render (wetL.data() + pos, wetR.data() + pos, at - pos);
        pos = at;
        bool started = false;
        const bool open = gate.open (ppq + at * dq, playing, started);
        if (started && refStart)
            engine.restart();
        if (open)
            lastSound = engine.trigger (settings, queue[0].trigger);
        else if (! refStart)
            engine.trigger (settings, queue[0].trigger, true);   // Avvio spento, riferimento brano
        for (int k = 1; k < queueCount; ++k) queue[(size_t) k - 1] = queue[(size_t) k];
        --queueCount;
    }
    engine.render (wetL.data() + pos, wetR.data() + pos, n - pos);
    saturate (wetL.data(), wetR.data(), n, pSaturation->load() / 100.0);

    for (int i = 0; i < n; ++i)
    {
        if (right != nullptr)
        {
            left[i]  += wetL[(size_t) i] * wetGain;
            right[i] += wetR[(size_t) i] * wetGain;
        }
        else
            left[i] += 0.5f * (wetL[(size_t) i] + wetR[(size_t) i]) * wetGain;
    }

    float* io[2] = { left, right };
    limiter.process (io, right != nullptr ? 2 : 1, n);
    uiRunning = gate.isRunning();
    uiPending = gate.isPending();

    sampleCounter += n;
    ppq += n * dq;
}

void RispostaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void RispostaProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            storePresetName (apvts.state, presetNameFromState (apvts.state));
            sequenceWeak.restoreFromState();
            sequenceStrong.restoreFromState();
            presetCounter = presetCounter.load() + 1;
        }
}

juce::AudioProcessorEditor* RispostaProcessor::createEditor()
{
    return new RispostaEditor (*this);
}

#ifndef RISPOSTA_NO_PLUGIN_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RispostaProcessor();
}
#endif
