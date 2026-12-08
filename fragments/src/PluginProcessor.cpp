#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

using namespace frammenti;

namespace
{
    const char* magic = "FRM1";
    constexpr int64_t maxSampleSeconds = 600;
}

juce::AudioProcessorValueTreeState::ParameterLayout FrammentiProcessor::createLayout()
{
    using namespace juce;
    // Identificativi per posizione (JUCE_FORCE_USE_LEGACY_PARAM_IDS): il parametro e' il
    // numero 0, il Bypass dell'host il numero 1. Un parametro nuovo va SEMPRE in fondo a
    // questa lista e nessun parametro si toglie: altrimenti automazioni e mappature dei
    // progetti si rompono. L'identificativo testuale ("volume") non cambia mai.
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, paramnames::name ("Volume"),
                                                  NormalisableRange<float> (-36.0f, 12.0f, 0.1f), 0.0f,
                                                  AudioParameterFloatAttributes().withLabel ("dB")
                                                      .withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    return l;
}

FrammentiProcessor::FrammentiProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Frammenti", createLayout())
{
    pVolume = apvts.getRawParameterValue ("volume");
    notes.reserve (2048);
    rebuild();
    startTimerHz (4);
}

FrammentiProcessor::~FrammentiProcessor()
{
    stopTimer();
    engine.setProgram (nullptr);
}

bool FrammentiProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void FrammentiProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    if (live != nullptr) engine.setProgram (live.get());
    limiter.prepare (sampleRate);
}

void FrammentiProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    notes.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (notes.size() >= notes.capacity()) break;
        const int at = juce::jlimit (0, buffer.getNumSamples() - 1, meta.samplePosition);
        if (m.isNoteOn())
            notes.push_back ({ at, m.getNoteNumber(), m.getFloatVelocity(), MidiNote::noteOn });
        else if (m.isNoteOff())   // comprese le note accese con velocita' 0
            notes.push_back ({ at, m.getNoteNumber(), 0.0f, MidiNote::noteOff });
        else if (m.isSustainPedalOn() || m.isSustainPedalOff())
            notes.push_back ({ at, 0, m.isSustainPedalOn() ? 1.0f : 0.0f, MidiNote::pedal });
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            notes.push_back ({ at, 0, 0.0f, MidiNote::allNotesOff });
        // gli slice "a colpo" ignorano la fine delle note e il pedale (lo fa il motore)
    }
    // MidiBuffer e' gia' ordinato per posizione.

    Transport t;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm()) t.bpm = *bpm;
        }

    const int nch = juce::jmin (2, buffer.getNumChannels());
    engine.process (buffer.getArrayOfWritePointers(), nch, buffer.getNumSamples(), t, notes.data(), (int) notes.size());
    for (int c = nch; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    const float g = juce::Decibels::decibelsToGain (pVolume->load());
    if (std::abs (g - 1.0f) > 1e-6f) buffer.applyGain (g);

    // Limitatore di sicurezza in fondo alla catena: sotto -1 dBFS non cambia niente,
    // l'uscita non supera mai 0 dBFS.
    limiter.process (buffer.getArrayOfWritePointers(), juce::jmin (2, buffer.getNumChannels()), buffer.getNumSamples());
}

// ------------------------------------------------------------- programma

void FrammentiProcessor::rebuild()
{
    auto p = buildProgram (sample, defs, ++genCounter, &cache);
    std::lock_guard<std::mutex> lock (programLock);
    engine.setProgram (p.get());
    if (live != nullptr) retired.push_back (std::move (live));
    live = std::move (p);
}

void FrammentiProcessor::timerCallback()
{
    const uint64_t inUse = engine.oldestGenInUse();
    std::lock_guard<std::mutex> lock (programLock);
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [&] (const std::unique_ptr<Program>& p) { return p->gen < inUse; }), retired.end());
}

void FrammentiProcessor::setDefs (std::vector<SliceDef> d, bool saveUndo)
{
    if (saveUndo) { undoValid = true; undoSample = sample; undoDefs = defs; undoPresetName = presetName; }
    if (d.size() > (size_t) maxSlices) d.resize ((size_t) maxSlices);
    for (auto& x : d) if (x.uid == 0) x.uid = ++uidCounter;
    std::stable_sort (d.begin(), d.end(), [] (const SliceDef& a, const SliceDef& b) { return a.key < b.key; });
    {
        const std::lock_guard<std::recursive_mutex> lock (dataLock);
        defs = std::move (d);
    }
    rebuild();
}

void FrammentiProcessor::undo()
{
    if (! undoValid) return;
    const std::lock_guard<std::recursive_mutex> lock (dataLock);
    std::swap (sample, undoSample);
    std::swap (defs, undoDefs);
    std::swap (presetName, undoPresetName);
    ++presetCounter;
    rebuild();
}

double FrammentiProcessor::snapMs (double ms) const
{
    if (sample == nullptr) return ms;
    const auto f = snapToZero (*sample, (int64_t) std::llround (ms * sample->sampleRate / 1000.0));
    return 1000.0 * (double) f / sample->sampleRate;
}

SliceDef FrammentiProcessor::newSlice (double startMs, double endMs) const
{
    SliceDef d;
    const double len = sample != nullptr ? sample->lengthMs() : 1000.0;
    startMs = juce::jlimit (0.0, len, startMs);
    endMs = juce::jlimit (startMs, len, endMs);
    d.startMs = snapMs (startMs);
    d.endMs = snapMs (endMs);
    if (d.endMs <= d.startMs) d.endMs = juce::jmin (len, d.startMs + minSliceMs);
    d.loopStartMs = snapMs (d.startMs + 0.75 * (d.endMs - d.startMs));
    d.loopEndMs = d.endMs;
    int key = 59;
    for (const auto& x : defs) key = juce::jmax (key, x.key);
    d.key = juce::jmin (127, key + 1);
    return d;
}

void FrammentiProcessor::propose (double sensitivity)
{
    if (sample == nullptr) return;
    const auto pr = proposeSlices (*sample, sensitivity);
    std::vector<SliceDef> d;
    int key = 60;
    for (const auto& p : pr)
    {
        if ((int) d.size() >= maxSlices || key > 127) break;
        SliceDef s;
        s.key = key++;
        s.startMs = 1000.0 * (double) p.start / sample->sampleRate;
        s.endMs = 1000.0 * (double) p.end / sample->sampleRate;
        s.loopStartMs = snapMs (s.startMs + 0.75 * (s.endMs - s.startMs));
        s.loopEndMs = s.endMs;
        d.push_back (s);
    }
    setDefs (std::move (d), true);
}

juce::String FrammentiProcessor::loadFile (const juce::File& f)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (f));
    if (reader == nullptr) return "cannot read " + f.getFileName() + ": format not recognised";
    if (reader->sampleRate <= 0 || reader->lengthInSamples <= 0) return f.getFileName() + " is empty";
    if (reader->lengthInSamples > (juce::int64) (maxSampleSeconds * reader->sampleRate))
        return f.getFileName() + " is longer than 10 minutes";
    const int nch = juce::jmin (2, (int) reader->numChannels);
    const int n = (int) reader->lengthInSamples;
    juce::AudioBuffer<float> buf (nch, n);
    reader->read (&buf, 0, n, 0, true, nch > 1);
    auto s = std::make_shared<SampleData>();
    s->sampleRate = reader->sampleRate;
    s->name = f.getFileName().toStdString();
    for (int c = 0; c < nch; ++c) s->ch.emplace_back (buf.getReadPointer (c), buf.getReadPointer (c) + n);
    quantize24 (*s);

    const std::lock_guard<std::recursive_mutex> lock (dataLock);
    undoValid = true; undoSample = sample; undoDefs = defs; undoPresetName = presetName;
    sample = s;
    defs.clear();
    presetName.clear();   // suono nuovo, tabella vuota: nessun preset
    ++presetCounter;
    rebuild();
    return {};
}

// ---------------------------------------------------------------- stato

// Numeri esatti nello stato: 17 cifre significative, indipendenti dalla lingua del sistema.
static juce::String exact (double v) { return juce::String (v, 16, true); }

static juce::String loopName (LoopMode m)
{
    switch (m) { case LoopMode::forward: return "avanti"; case LoopMode::backward: return "indietro";
                 case LoopMode::pingpong: return "avanti-indietro"; case LoopMode::none: break; }
    return "nessuna";
}
static LoopMode loopFrom (const juce::String& s)
{
    if (s == "avanti") return LoopMode::forward;
    if (s == "indietro") return LoopMode::backward;
    if (s == "avanti-indietro") return LoopMode::pingpong;
    return LoopMode::none;
}

void FrammentiProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    const std::lock_guard<std::recursive_mutex> lock (dataLock);
    juce::XmlElement root ("Frammenti");
    root.setAttribute ("version", version());
    if (presetName.isNotEmpty()) root.setAttribute ("preset", presetName);   // solo da mostrare, mai riapplicato
    if (auto params = apvts.copyState().createXml()) root.addChildElement (params.release());
    for (const auto& d : defs)
    {
        auto* e = root.createNewChildElement ("Slice");
        e->setAttribute ("key", d.key);
        e->setAttribute ("start", exact (d.startMs));
        e->setAttribute ("end", exact (d.endMs));
        e->setAttribute ("reverse", d.reverse);
        e->setAttribute ("semis", exact (d.semis));
        e->setAttribute ("keepVoice", d.keepVoice);
        e->setAttribute ("loopStart", exact (d.loopStartMs));
        e->setAttribute ("loopEnd", exact (d.loopEndMs));
        e->setAttribute ("loopMode", loopName (d.loopMode));
        e->setAttribute ("loopDur16", exact (d.loopDur16));
        e->setAttribute ("loopFade", exact (d.loopFadeMs));
        e->setAttribute ("retrigger", d.retrigger == Retrigger::cut ? "taglia" : "sovrapponi");
        e->setAttribute ("fine", d.endMode == EndMode::followNote ? "con la nota" : "a colpo");
        e->setAttribute ("gain", exact (d.gainDb));
        e->setAttribute ("attack", exact (d.attackMs));
        e->setAttribute ("release", exact (d.releaseMs));
    }
    juce::MemoryBlock flac;
    if (sample != nullptr)
    {
        root.setAttribute ("file", juce::String::fromUTF8 (sample->name.c_str()));
        root.setAttribute ("sampleRate", exact (sample->sampleRate));
        root.setAttribute ("channels", sample->channels());
        root.setAttribute ("length", (double) sample->length());
        juce::FlacAudioFormat fmt;
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (flac, false);
        auto opts = juce::AudioFormatWriterOptions().withSampleRate (sample->sampleRate)
                        .withNumChannels (sample->channels()).withBitsPerSample (24);
        if (auto w = fmt.createWriterFor (os, opts))
        {
            // interi a 24 bit (allineati a sinistra su 32), cosi' il ripristino e' esatto
            const int n = (int) sample->length(), nch = sample->channels();
            std::vector<std::vector<int>> ints ((size_t) nch, std::vector<int> ((size_t) n));
            std::vector<const int*> ptrs;
            for (int c = 0; c < nch; ++c)
            {
                for (int i = 0; i < n; ++i)
                {
                    const double q = std::max (-8388608.0, std::min (8388607.0, std::round ((double) sample->ch[(size_t) c][(size_t) i] * 8388608.0)));
                    ints[(size_t) c][(size_t) i] = (int) q * 256;
                }
                ptrs.push_back (ints[(size_t) c].data());
            }
            ptrs.push_back (nullptr);
            w->write (ptrs.data(), n);
        }
    }
    const auto xml = root.toString().toStdString();
    juce::MemoryOutputStream out (destData, false);
    out.write (magic, 4);
    out.writeInt64 ((juce::int64) xml.size());
    out.write (xml.data(), xml.size());
    out.writeInt64 ((juce::int64) flac.getSize());
    if (flac.getSize() > 0) out.write (flac.getData(), flac.getSize());
}

void FrammentiProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::MemoryInputStream in (data, (size_t) sizeInBytes, false);
    char m[4] = {};
    if (sizeInBytes < 12 || in.read (m, 4) != 4 || std::memcmp (m, magic, 4) != 0) return;
    const auto xmlSize = in.readInt64();
    if (xmlSize <= 0 || xmlSize > sizeInBytes) return;
    juce::MemoryBlock xmlData;
    in.readIntoMemoryBlock (xmlData, (std::ptrdiff_t) xmlSize);
    auto root = juce::parseXML (xmlData.toString());
    if (root == nullptr || ! root->hasTagName ("Frammenti")) return;
    const auto flacSize = in.readInt64();

    if (auto* params = root->getChildByName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*params));

    std::shared_ptr<SampleData> s;
    if (flacSize > 0 && flacSize <= sizeInBytes)
    {
        juce::MemoryBlock flac;
        in.readIntoMemoryBlock (flac, (std::ptrdiff_t) flacSize);
        juce::FlacAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatReader> reader (fmt.createReaderFor (new juce::MemoryInputStream (flac, true), true));
        if (reader != nullptr && reader->lengthInSamples > 0)
        {
            const int nch = juce::jmin (2, (int) reader->numChannels), n = (int) reader->lengthInSamples;
            std::vector<std::vector<int>> ints ((size_t) nch, std::vector<int> ((size_t) n));
            std::vector<int*> ptrs;
            for (auto& c : ints) ptrs.push_back (c.data());
            reader->read (ptrs.data(), nch, 0, n, false);
            s = std::make_shared<SampleData>();
            s->sampleRate = root->getDoubleAttribute ("sampleRate", reader->sampleRate);
            s->name = root->getStringAttribute ("file").toStdString();
            for (int c = 0; c < nch; ++c)
            {
                std::vector<float> ch ((size_t) n);
                for (int i = 0; i < n; ++i) ch[(size_t) i] = (float) ((double) (ints[(size_t) c][(size_t) i] / 256) / 8388608.0);
                s->ch.push_back (std::move (ch));
            }
        }
    }
    std::vector<SliceDef> d;
    for (auto* e : root->getChildWithTagNameIterator ("Slice"))
    {
        SliceDef x;
        x.key = e->getIntAttribute ("key", 60);
        x.startMs = e->getDoubleAttribute ("start");
        x.endMs = e->getDoubleAttribute ("end", 500);
        x.reverse = e->getBoolAttribute ("reverse");
        x.semis = e->getDoubleAttribute ("semis");
        x.keepVoice = e->getBoolAttribute ("keepVoice");
        x.loopStartMs = e->getDoubleAttribute ("loopStart");
        x.loopEndMs = e->getDoubleAttribute ("loopEnd");
        x.loopMode = loopFrom (e->getStringAttribute ("loopMode"));
        x.loopDur16 = e->getDoubleAttribute ("loopDur16", 4);
        x.loopFadeMs = e->getDoubleAttribute ("loopFade", 10);
        x.retrigger = e->getStringAttribute ("retrigger") == "sovrapponi" ? Retrigger::overlap : Retrigger::cut;
        x.endMode = e->getStringAttribute ("fine") == "con la nota" ? EndMode::followNote : EndMode::oneShot;   // stato vecchio: a colpo
        x.gainDb = e->getDoubleAttribute ("gain");
        x.attackMs = e->getDoubleAttribute ("attack", 2);
        x.releaseMs = e->getDoubleAttribute ("release", 30);
        x.uid = ++uidCounter;
        d.push_back (x);
    }
    const std::lock_guard<std::recursive_mutex> lock (dataLock);
    sample = s;
    if (d.size() > (size_t) maxSlices) d.resize ((size_t) maxSlices);
    std::stable_sort (d.begin(), d.end(), [] (const SliceDef& x, const SliceDef& y) { return x.key < y.key; });
    defs = std::move (d);
    undoValid = false;
    presetName = root->getStringAttribute ("preset");   // il preset non si riapplica: valgono gli slice salvati
    ++presetCounter;
    rebuild();
}

// ---------------------------------------------------------------- preset

juce::String FrammentiProcessor::applyPreset (int index)
{
    using namespace frammentipresets;
    if (index < 0 || index >= numPresets()) return juce::String::fromUTF8 ("unknown preset");
    std::vector<SliceDef> d;
    {
        const std::lock_guard<std::recursive_mutex> lock (dataLock);
        auto snap = [this] (double ms) { return snapMs (ms); };
        if (rewritesSlices (index))
        {
            if (sample == nullptr) return juce::String::fromUTF8 ("load a sound first");
            d = divide (index, *sample, snap);
            if (d.empty()) return juce::String::fromUTF8 ("the sound is too short to split");
        }
        else
        {
            if (defs.empty()) return juce::String::fromUTF8 ("no slices: use \"propose slices\" or a New split preset");
            d = applyMode (index, defs, snap);
        }
        setDefs (std::move (d), true);   // si annulla con "annulla"
        presetName = frammentipresets::presetName (index);
    }
    ++presetCounter;
    // nessun parametro cambia: l'host viene avvisato che lo stato e' cambiato
    updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
    return {};
}

int FrammentiProcessor::currentPresetIndex() const
{
    return frammentipresets::presetIndex (presetName);
}

juce::AudioProcessorEditor* FrammentiProcessor::createEditor()
{
    return new FrammentiEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FrammentiProcessor();
}
