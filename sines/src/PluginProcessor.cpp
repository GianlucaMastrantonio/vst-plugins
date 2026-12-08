#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    float dbToGain (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }

    struct Preset
    {
        const char* name;
        int mode; const char* partials; const char* times; const char* accents;
        float inharm, width, attack, decay, sustain, release, tilt, click, quasi;
        int sub; float subLevel; int voice; float glide, vel, depth, fall, level;
    };

    // Costruiti sui numeri dell'analisi dei brani di Alva Noto e Sakamoto.
    const Preset presets[] = {
        { "Initial", 0, "1 2:-9 3:-15", "4", ">",
          0, 0.6f, 0, 600, -6, 400, 30, 0, 20,   0, -6, 0, 0, 70, 0, 100, -6 },
        { "Low bed 80-250 Hz", 1, "0 7 12:-4 19:-10", "4 2 2", "> . .",
          0, 0.7f, 3, 1200, -3, 900, 20, 0, 40,  0, -6, 0, 0, 60, 18, 100, -6 },
        { "Sub 52 Hz", 0, "1 2:-24", "8 4 4", "> - .",
          0, 0.3f, 0, 2000, -2, 600, 0, 10, 60,  0, -6, 1, 40, 50, 20, 80, -6 },
        { "Glassy high sines", 0, "1 2.76:-9 5.4:-15", "2 2 1 1 2", "> . - . .",
          0, 2.0f, 0, 120, -60, 80, 60, 30, 0,   0, -6, 0, 0, 80, 0, 100, -9 },
        { "Rock", 0, "1 2:-6 3:-10 4:-16", "4", ">",
          0, 1.0f, 0, 250, -8, 200, 40, 60, 70,  1, -6, 0, 0, 50, 0, 100, -3 },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));
}

juce::AudioProcessorValueTreeState::ParameterLayout SeniProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;

    const auto percent = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    const auto decibel = [] (float v, int) { return v <= -59.9f ? String ("-inf dB") : String (v, 1) + " dB"; };
    const auto millis  = [] (float v, int) { return v >= 100.0f ? String (roundToInt (v)) + " ms" : String (v, 1) + " ms"; };
    const auto hertz   = [] (float v, int) { return String (v, 2) + " Hz"; };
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
    auto ms = [&] (const char* id, const String& name, float lo, float hi, float centre, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, skewed (lo, hi, centre), def,
                                                      AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction (millis));
    };
    auto db = [&] (const char* id, const String& name, float lo, float hi, float def)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                                                      AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel));
    };

    // Dalla 0.3 l'ordine e' quello dell'interfaccia, dall'alto in basso e da sinistra a destra.
    // Per l'host l'identificativo di ogni parametro e' la sua posizione in questa lista
    // (JUCE_FORCE_USE_LEGACY_PARAM_IDS): un parametro nuovo va sempre in fondo, nessuno si toglie.
    // Gli identificativi testuali (quelli salvati nello stato) non cambiano mai.
    // Nomi per l'host al massimo 14 caratteri (ParamNames.h).
    using paramnames::name;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, name ("Sines"), StringArray { "Harmonics", "Intervals" }, 0));
    l.add (pct ("inharm", name (String::fromUTF8 ("Inharmonicity")), 0.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, name ("Width"), NormalisableRange<float> (0.0f, 3.0f, 0.01f), 0.6f,
                                                  AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hertz)));
    l.add (pct ("quasi", name ("Almost pure"), 20.0f));
    l.add (pct ("click", name ("Attack click"), 0.0f));
    l.add (ms ("attack", name ("Attack"), 0.0f, 2000.0f, 50.0f, 0.0f));
    l.add (ms ("decay", name ("Decay"), 1.0f, 5000.0f, 300.0f, 600.0f));
    l.add (db ("sustain", name ("Sustain"), -60.0f, 0.0f, -6.0f));
    l.add (ms ("release", name ("Release"), 3.0f, 5000.0f, 300.0f, 400.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "sub", 1 }, name ("Sub"), StringArray { "Off", "-1 octave", "-2 octaves" }, 0));
    l.add (db ("subLevel", name ("Sub level"), -60.0f, 6.0f, -6.0f));
    l.add (pct ("tilt", name ("Short highs"), 30.0f));
    l.add (pct ("vel", name (String::fromUTF8 ("Velocity sensitivity")), 70.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "voice", 1 }, name ("Voices"), StringArray { "Poly", "Mono" }, 0));
    l.add (ms ("glide", name ("Portamento"), 0.0f, 2000.0f, 100.0f, 0.0f));
    l.add (db ("level", name ("Volume"), -60.0f, 6.0f, -6.0f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, name (String::fromUTF8 ("Pulse depth")),
                                                  NormalisableRange<float> (0.0f, 24.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (decibel)));
    l.add (pct ("fall", name ("Drop in step"), 100.0f));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

SeniProcessor::SeniProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Seni", createLayout())
{
    pMode = apvts.getRawParameterValue ("mode");
    pInharm = apvts.getRawParameterValue ("inharm");
    pWidth = apvts.getRawParameterValue ("width");
    pAttack = apvts.getRawParameterValue ("attack");
    pDecay = apvts.getRawParameterValue ("decay");
    pSustain = apvts.getRawParameterValue ("sustain");
    pRelease = apvts.getRawParameterValue ("release");
    pTilt = apvts.getRawParameterValue ("tilt");
    pClick = apvts.getRawParameterValue ("click");
    pQuasi = apvts.getRawParameterValue ("quasi");
    pSub = apvts.getRawParameterValue ("sub");
    pSubLevel = apvts.getRawParameterValue ("subLevel");
    pVoice = apvts.getRawParameterValue ("voice");
    pGlide = apvts.getRawParameterValue ("glide");
    pVel = apvts.getRawParameterValue ("vel");
    pDepth = apvts.getRawParameterValue ("depth");
    pFall = apvts.getRawParameterValue ("fall");
    pLevel = apvts.getRawParameterValue ("level");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");

    midiEvents.reserve (2048);
    setPartialsText (presets[0].partials);
    setTimesText (presets[0].times);
    setAccentsText (presets[0].accents);
}

bool SeniProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void SeniProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    lastMode = -1;
    linesDirty = true;
    limiter.prepare (sampleRate);
}

seni::PartialMode SeniProcessor::currentMode() const
{
    return pMode->load() >= 0.5f ? seni::PartialMode::intervals : seni::PartialMode::harmonics;
}

seni::Params SeniProcessor::currentParams() const
{
    seni::Params p;
    p.mode = currentMode();
    p.inharmonicity = pInharm->load() / 100.0;
    p.widthHz = pWidth->load();
    p.attackMs = pAttack->load();
    p.decayMs = pDecay->load();
    p.sustain = dbToGain (pSustain->load());
    p.releaseMs = pRelease->load();
    p.tilt = pTilt->load() / 100.0;
    p.click = pClick->load() / 100.0;
    p.quasi = pQuasi->load() / 100.0;
    p.subOctaves = juce::jlimit (0, 2, (int) std::lround (pSub->load()));
    p.subGain = dbToGain (pSubLevel->load());
    p.mono = pVoice->load() >= 0.5f;
    p.glideMs = pGlide->load();
    p.velSens = pVel->load() / 100.0;
    p.pulseDepthDb = pDepth->load();
    p.pulseFall = pFall->load() / 100.0;
    p.level = dbToGain (pLevel->load());
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (seni::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    return p;
}

void SeniProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int mode = (int) currentMode();
    if (linesDirty.load() || mode != lastMode)
    {
        const juce::SpinLock::ScopedTryLockType lock (linesLock);
        if (lock.isLocked())
        {
            engine.setPartials (mode == 0 ? pendingHarm : pendingInt);
            engine.setTimes (pendingTimes);
            engine.setAccents (pendingAccents);
            linesDirty = false;
            lastMode = mode;
        }
    }

    midiEvents.clear();
    for (const auto meta : midi)
    {
        if ((int) midiEvents.size() >= (int) midiEvents.capacity()) break;
        const auto m = meta.getMessage();
        seni::MidiEvent e;
        e.sample = juce::jlimit (0, juce::jmax (0, buffer.getNumSamples() - 1), meta.samplePosition);
        if (m.isNoteOn()) { e.type = seni::MidiEvent::noteOn; e.note = m.getNoteNumber(); e.velocity = m.getFloatVelocity(); }
        else if (m.isNoteOff()) { e.type = seni::MidiEvent::noteOff; e.note = m.getNoteNumber(); }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) e.type = seni::MidiEvent::allOff;
        else if (m.isSustainPedalOn()) e.type = seni::MidiEvent::sustainOn;
        else if (m.isSustainPedalOff()) e.type = seni::MidiEvent::sustainOff;
        else continue;
        midiEvents.push_back (e);
    }

    seni::Transport t;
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
                    currentParams(), t, midiEvents.data(), (int) midiEvents.size());

    // Limitatore di sicurezza in fondo alla catena: sotto -1 dBFS non cambia niente,
    // l'uscita non supera mai 0 dBFS.
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());
}

// ------------------------------------------------------------------ righe

bool SeniProcessor::setPartialsText (const juce::String& text)
{
    const auto s = text.toStdString();
    seni::PartialList h, i;
    const bool okH = seni::parsePartials (s, seni::PartialMode::harmonics, h);
    const bool okI = seni::parsePartials (s, seni::PartialMode::intervals, i);
    const bool okCurrent = currentMode() == seni::PartialMode::harmonics ? okH : okI;
    if (! okCurrent) return false;
    if (! okH) seni::parsePartials ("1", seni::PartialMode::harmonics, h);
    if (! okI) seni::parsePartials ("0", seni::PartialMode::intervals, i);
    uiHarm = h; uiInt = i;
    apvts.state.setProperty ("partials", text.trim(), nullptr);
    {
        const juce::SpinLock::ScopedLockType lock (linesLock);
        pendingHarm = h; pendingInt = i;
    }
    linesDirty = true;
    return true;
}

bool SeniProcessor::setTimesText (const juce::String& text)
{
    seni::TimeLine t;
    if (! seni::parseTimes (text.toStdString(), t)) return false;
    uiTimes = t;
    apvts.state.setProperty ("times", text.trim(), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingTimes = t; }
    linesDirty = true;
    return true;
}

bool SeniProcessor::setAccentsText (const juce::String& text)
{
    seni::AccentLine a;
    if (! seni::parseAccents (text.toStdString(), a)) return false;
    uiAccents = a;
    apvts.state.setProperty ("accents", text.trim(), nullptr);
    { const juce::SpinLock::ScopedLockType lock (linesLock); pendingAccents = a; }
    linesDirty = true;
    return true;
}

juce::String SeniProcessor::getPartialsText() const { return apvts.state.getProperty ("partials", presets[0].partials).toString(); }
juce::String SeniProcessor::getTimesText() const    { return apvts.state.getProperty ("times", presets[0].times).toString(); }
juce::String SeniProcessor::getAccentsText() const  { return apvts.state.getProperty ("accents", presets[0].accents).toString(); }

// ------------------------------------------------------------------ preset

int SeniProcessor::numMenuPresets() { return numPresets; }

juce::String SeniProcessor::menuPresetName (int index)
{
    return juce::isPositiveAndBelow (index, numPresets) ? juce::String::fromUTF8 (presets[index].name) : juce::String();
}

void SeniProcessor::applyMenuPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numPresets)) return;
    currentPreset = index;
    applyPreset (index);
}

void SeniProcessor::applyPreset (int index)
{
    const auto& pr = presets[index];
    // Ogni parametro che cambia arriva all'host dentro un gesto, come negli altri plugin.
    auto set = [&] (const char* id, float v)
    {
        if (auto* p = apvts.getParameter (id))
        {
            const float n = p->convertTo0to1 (v);
            if (std::abs (p->getValue() - n) < 1.0e-7f) return;
            p->beginChangeGesture();
            p->setValueNotifyingHost (n);
            p->endChangeGesture();
        }
    };
    set ("mode", (float) pr.mode);
    set ("inharm", pr.inharm); set ("width", pr.width); set ("attack", pr.attack); set ("decay", pr.decay);
    set ("sustain", pr.sustain); set ("release", pr.release); set ("tilt", pr.tilt); set ("click", pr.click);
    set ("quasi", pr.quasi); set ("sub", (float) pr.sub); set ("subLevel", pr.subLevel); set ("voice", (float) pr.voice);
    set ("glide", pr.glide); set ("vel", pr.vel); set ("depth", pr.depth); set ("fall", pr.fall); set ("level", pr.level);
    setPartialsText (pr.partials);
    setTimesText (pr.times);
    setAccentsText (pr.accents);
    ++linesCounter;
}

// ------------------------------------------------------------------ stato

void SeniProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    // Il nome del preset scelto si salva per mostrarlo nel menu; non si riapplica mai.
    state.removeProperty ("program", nullptr);
    state.setProperty ("preset", menuPresetName (currentPreset), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SeniProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            // Stati fino alla 0.3: il preset era salvato come numero di programma ("program").
            currentPreset = -1;
            if (apvts.state.hasProperty ("preset"))
            {
                const auto name = apvts.state.getProperty ("preset").toString();
                for (int i = 0; i < numPresets; ++i)
                    if (menuPresetName (i) == name) currentPreset = i;
                // Nomi italiani dei preset fino al 7/12/2026: un progetto salvato prima mostra il nome inglese.
                static const char* legacy[][2] = {
                    { "Iniziale", "Initial" },
                    { "Seni acuti vetrosi", "Glassy high sines" },
                    { "Seni", "Sines" },
                    { "Armoniche", "Harmonics" },
                    { "Intervalli", "Intervals" },
                    { "Inarmonicità", "Inharmonicity" },
                    { "Larghezza", "Width" },
                    { "Quasi puro", "Almost pure" },
                    { "Click d'attacco", "Attack click" },
                    { "Attacco", "Attack" },
                    { "Decadimento", "Decay" },
                    { "Sostegno", "Sustain" },
                    { "Rilascio", "Release" },
                    { "Spento", "Off" },
                    { "Livello sub", "Sub level" },
                    { "Acuti brevi", "Short highs" },
                    { "Sensibilità velocity", "Velocity sensitivity" },
                    { "Voci", "Voices" },
                    { "Poli", "Poly" },
                    { "Profondità pulsazione", "Pulse depth" },
                    { "Caduta nel passo", "Drop in step" },
                    { "Avvio", "Start" },
                    { "Acceso", "On" },
                    { "Quantizza avvio", "Start quantize" },
                    { "Nessuna", "None" },
                    { "Riferimento", "Reference" },
                    { "Brano", "Song" }
                };
                for (const auto& l : legacy)
                    if (name == juce::String::fromUTF8 (l[0]))
                        for (int i = 0; i < numPresets; ++i)
                            if (menuPresetName (i) == juce::String::fromUTF8 (l[1])) currentPreset = i;
            }
            else if (apvts.state.hasProperty ("program"))
                currentPreset = juce::jlimit (0, numPresets - 1, (int) apvts.state.getProperty ("program", 0));
            apvts.state.removeProperty ("program", nullptr);
            if (! setPartialsText (getPartialsText())) setPartialsText (presets[0].partials);
            if (! setTimesText (getTimesText())) setTimesText (presets[0].times);
            if (! setAccentsText (getAccentsText())) setAccentsText (presets[0].accents);
            ++linesCounter;
        }
}

juce::AudioProcessorEditor* SeniProcessor::createEditor() { return new SeniEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SeniProcessor(); }
