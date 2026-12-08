#include "ImpulsiProcessor.h"
#include "ImpulsiEditor.h"
#include "../common/ParamNames.h"

using namespace impulsi;

juce::AudioProcessorValueTreeState::ParameterLayout ImpulsiProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    // Dalla 0.4 l'ordine e' quello dell'interfaccia: scelta del suono, casualita', Intona,
    // uscita; Avvio, quantizza avvio, riferimento, saturazione; poi i suoni uno per uno.
    // Dalla 0.5 per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano.
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "choice", 1 }, paramnames::name ("Sound choice"),
                                                   StringArray { "Sequence", "Keys" }, 0));
    addRandomParameters (l);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output",
                                                  NormalisableRange<float> (-24.0f, 6.0f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")
                                                      .withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    addStartParameters (l);
    addSaturationParameter (l);
    addSoundParameters (l);
    return l;
}

ImpulsiProcessor::ImpulsiProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Impulsi", createLayout()),
      sequence (apvts, "sequence", "click ping click sub")
{
    reader.init (apvts);
    pChoice = apvts.getRawParameterValue ("choice");
    pOutput = apvts.getRawParameterValue ("output");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");
    pSaturation = apvts.getRawParameterValue ("saturation");
}

void ImpulsiProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, impulsi::numPresets()))
        return;
    applyPresetParameters (apvts, index, false);
    sequence.setText (presetSequence (index, 0));
    storePresetName (apvts.state, presetName (index));
    presetCounter = presetCounter.load() + 1;
}

int ImpulsiProcessor::currentPresetIndex() const
{
    return presetIndex (presetNameFromState (apvts.state));
}

bool ImpulsiProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo())
           && layouts.getMainInputChannelSet().isDisabled();
}

void ImpulsiProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    limiter.prepare (sampleRate);
    sequence.markDirty();
    wasPlaying = false;
}

int ImpulsiProcessor::soundForKey (int note)
{
    switch (((note % 12) + 12) % 12)
    {
        case 0:  return click;
        case 2:  return ping;
        case 4:  return sub;
        case 5:  return rumore;
        case 7:  return digitale;
        case 9:  return raffica;
        default: return -1;
    }
}

void ImpulsiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    sequence.pushTo (engine, 0);
    reader.read (settings);

    bool playing = false;
    double ppq = 0.0, bpm = 120.0, barQ = 4.0, barStart = 0.0;
    bool hasBarStart = false;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (const auto q = pos->getPpqPosition()) ppq = *q;
            if (const auto b = pos->getBpm()) if (*b > 0.0) bpm = *b;
            if (const auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    barQ = 4.0 * ts->numerator / ts->denominator;
            if (const auto bs = pos->getPpqPositionOfLastBarStart()) { barStart = *bs; hasBarStart = true; }
        }
    if (! hasBarStart)
        barStart = std::floor (ppq / barQ + 1e-9) * barQ;
    if (playing && ! wasPlaying)
        engine.restart();  // stessa sequenza e stesso seme a ogni avvio del trasporto
    wasPlaying = playing;

    // Avvio (dalla 0.2).
    const bool refStart = pReference->load() > 0.5f;
    const auto quant = (StartQuant) juce::jlimit (0, 2, (int) pStartQuant->load());
    if (gate.update (pRun->load() > 0.5f, quant, playing, ppq, barQ, barStart) && refStart)
        engine.restart();
    const double dq = bpm / (60.0 * getSampleRate());

    const int n = buffer.getNumSamples();
    const bool stereo = buffer.getNumChannels() > 1;
    float* left = buffer.getWritePointer (0);
    float* right = stereo ? buffer.getWritePointer (1) : nullptr;
    float monoScratch[512];

    auto renderTo = [&] (int from, int to)
    {
        while (from < to)
        {
            const int len = juce::jmin (to - from, 512);
            if (stereo)
                engine.render (left + from, right + from, len);
            else
            {
                std::fill (monoScratch, monoScratch + len, 0.0f);
                float r[512] = {};
                engine.render (monoScratch, r, len);
                for (int i = 0; i < len; ++i) left[from + i] += 0.5f * (monoScratch[i] + r[i]);
            }
            from += len;
        }
    };

    const bool keys = pChoice->load() > 0.5f;
    int pos = 0;
    for (const auto meta : midi)
    {
        const auto msg = meta.getMessage();
        if (! msg.isNoteOn())
            continue;
        const int at = juce::jlimit (0, n, meta.samplePosition);
        renderTo (pos, at);
        pos = at;

        bool started = false;
        const bool open = gate.open (ppq + at * dq, playing, started);
        if (started && refStart)
            engine.restart();

        Trigger t;
        t.velocity = msg.getFloatVelocity();
        if (keys)
        {
            t.forced = soundForKey (msg.getNoteNumber());
            if (t.forced < 0) continue;
            t.octave = octaveForKey (msg.getNoteNumber());
        }
        else
        {
            t.freqHz = juce::MidiMessage::getMidiNoteInHertz (msg.getNoteNumber());
        }
        if (! open)
        {
            // Avvio spento: con riferimento brano la sequenza avanza lo stesso, senza suonare.
            if (! refStart)
                engine.trigger (settings, t, true);
            continue;
        }
        lastSound = engine.trigger (settings, t);
    }
    renderTo (pos, n);

    saturate (left, right, n, pSaturation->load() / 100.0);
    buffer.applyGain (juce::Decibels::decibelsToGain (pOutput->load()));
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), n);
    uiRunning = gate.isRunning();
    uiPending = gate.isPending();
}

void ImpulsiProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ImpulsiProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            storePresetName (apvts.state, presetNameFromState (apvts.state));
            sequence.restoreFromState();
            presetCounter = presetCounter.load() + 1;
        }
}

juce::AudioProcessorEditor* ImpulsiProcessor::createEditor()
{
    return new ImpulsiEditor (*this);
}

#ifndef IMPULSI_NO_PLUGIN_ENTRY
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ImpulsiProcessor();
}
#endif
