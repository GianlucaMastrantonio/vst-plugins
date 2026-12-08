#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ParamNames.h"

namespace
{
    const char* columnKeys[numColumns] = { "times", "pitches", "accents", "length", "order", "offset" };

    // Righe di partenza: un poliritmo che si sente subito con un accordo di quattro note.
    struct DefaultRow { const char* times; const char* pitches; const char* accents; const char* durations; };
    const DefaultRow defaultRows[arpeggio::maxRows] = {
        { "4",      "0",      ">",       "90" },
        { "3",      "0",      "> . .",   "60" },
        { "2",      "0 12",   "> . - .", "50" },
        { "1 1 2s", "0 7 12", ">.-",     "70" },
        { "2s 2",   "0",      "-",       "40" },
        { "6 2",    "0 12",   ">.",      "80" },
        { "4t",     "0",      ">..",     "50" },
        { "8",      "0",      ">",       "100" } };
    const DefaultRow defaultOrderRow = { "1", "", "> . . .", "80" };
    const char* defaultOrder = "up";

    juce::String keyOf (int row, Column c)
    {
        return (row == orderRowIndex ? juce::String ("o_") : "r" + juce::String (row + 1) + "_") + columnKeys[(int) c];
    }

    const char* tonicNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
}

juce::String ArpeggioProcessor::defaultText (int row, Column c)
{
    const DefaultRow& d = row == orderRowIndex ? defaultOrderRow : defaultRows[(size_t) juce::jlimit (0, arpeggio::maxRows - 1, row)];
    switch (c)
    {
        case Column::times:     return d.times;
        case Column::pitches:   return d.pitches;
        case Column::accents:   return d.accents;
        case Column::durations: return d.durations;
        case Column::order:     return row == orderRowIndex ? defaultOrder : "";
        case Column::offset:    return "0";
    }
    return {};
}

juce::AudioProcessorValueTreeState::ParameterLayout ArpeggioProcessor::createLayout()
{
    // Dalla 0.4 l'identificativo di ogni parametro per l'host e' la sua posizione in questa
    // lista (JUCE_FORCE_USE_LEGACY_PARAM_IDS), cosi' Ableton li mostra nell'ordine
    // dell'interfaccia: tre file di controlli, da sinistra a destra.
    // REGOLE: un parametro nuovo va sempre IN FONDO alla lista, anche se nell'interfaccia sta
    // in mezzo; nessun parametro si toglie; gli identificativi testuali ("modo", "numera", ...)
    // non si cambiano mai, perche' sono quelli dello stato salvato.
    using namespace juce;
    namespace pn = paramnames;
    AudioProcessorValueTreeState::ParameterLayout l;
    const bool shortRestart = pn::sectionNeedsShort ("Restart", { "every", u8 ("unit") });
    const bool shortTransp  = pn::sectionNeedsShort ("Transpose", { "steps", "distance" });
    const bool shortVel     = pn::sectionNeedsShort ("Velocity", { "time", "target", "restart" });

    // prima fila: le righe
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "modo", 1 }, pn::name ("Mode"), StringArray { "By note", "Order" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "numera", 1 }, pn::name ("Number by"), StringArray { "By pitch", "By order" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "riassegna", 1 }, pn::name ("Reassign"), StringArray { "At the bar", "Immediately" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "massimo", 1 }, pn::name ("Max notes"), 1, arpeggio::maxRows, arpeggio::maxRows));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tieni", 1 }, pn::name ("Hold"), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "scala", 1 }, pn::name ("Stay in scale"), StringArray { "Off", "On" }, 0));
    StringArray tonics;
    for (auto* t : tonicNames) tonics.add (String::fromUTF8 (t));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tonica", 1 }, pn::name ("Tonic"), tonics, 0));
    StringArray scales;
    for (int i = 0; i < arpeggio::numScales; ++i) scales.add (String::fromUTF8 (arpeggio::scaleName (i)));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tipoScala", 1 }, pn::name ("Scale"), scales, 0));

    // seconda fila: il giro
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v)) + " %"; })
                                              .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("0123456789.,").replaceCharacter (',', '.').getFloatValue(); });
    auto intOr = [] (const char* zero)
    {
        return AudioParameterIntAttributes().withStringFromValueFunction ([zero] (int v, int) { return v == 0 ? String::fromUTF8 (zero) : String (v); })
                                            .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("-0123456789").getIntValue(); });
    };
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ripartenza", 1 }, pn::name ("Restart"),
                                                   StringArray { "Always", "With the note", "Every N" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "ripartiOgni", 1 }, pn::name ("Restart", "every", shortRestart), 1, 64, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ripartiUnita", 1 }, pn::name ("Restart", u8 ("unit"), shortRestart),
                                                   StringArray { "Bars", "Sixteenths" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "ripetizioni", 1 }, pn::name ("Repetitions"), 0, 32, 0, intOr ("∞")));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "traspPassi", 1 }, pn::name ("Transpose", "steps", shortTransp), 0, 8, 0, intOr ("off")));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "traspDistanza", 1 }, pn::name ("Transpose", "distance", shortTransp), -24, 24, 12,
                                                AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return (v > 0 ? "+" : "") + String (v); })
                                                                             .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("-0123456789").getIntValue(); })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, pn::name ("Swing"), NormalisableRange<float> (0.0f, 100.0f, 1.0f), 0.0f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "swingSu", 1 }, pn::name ("Swing on"), StringArray { "Eighths", "Sixteenths" }, 1));

    // terza fila: velocity, casualita' e avvio
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "velTempo", 1 }, pn::name ("Velocity", "time", shortVel), NormalisableRange<float> (0.0f, 256.0f, 1.0f, 0.4f), 0.0f,
                                                  AudioParameterFloatAttributes()
                                                      .withStringFromValueFunction ([] (float v, int)
                                                      {
                                                          return v < 0.5f ? String::fromUTF8 ("off") : String::fromUTF8 (arpeggio::formatSixteenths (std::round (v)).c_str()) + "/16";
                                                      })
                                                      .withValueFromStringFunction ([] (const String& t) { return t.upToFirstOccurrenceOf ("/", false, false).retainCharacters ("0123456789").getFloatValue(); })));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "velArrivo", 1 }, pn::name ("Velocity", "target", shortVel), 1, 127, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "velRiparte", 1 }, pn::name ("Velocity", "restart", shortVel), StringArray { "Off", "On" }, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "casualita", 1 }, pn::name (u8 ("Randomness")), NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "run", 1 }, pn::name ("Start"), StringArray { "Off", "On" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "startQuant", 1 }, pn::name ("Start quantize"),
                                                   StringArray { "None", "1/16", "1 bar" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "reference", 1 }, pn::name ("Reference"), StringArray { "Song", "Start" }, 0));
    return l;
}

ArpeggioProcessor::ArpeggioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Arpeggio", createLayout())
{
    pMode = apvts.getRawParameterValue ("modo");
    pNumbering = apvts.getRawParameterValue ("numera");
    pReassign = apvts.getRawParameterValue ("riassegna");
    pMax = apvts.getRawParameterValue ("massimo");
    pLatch = apvts.getRawParameterValue ("tieni");
    pScaleOn = apvts.getRawParameterValue ("scala");
    pTonic = apvts.getRawParameterValue ("tonica");
    pScaleType = apvts.getRawParameterValue ("tipoScala");
    pRun = apvts.getRawParameterValue ("run");
    pStartQuant = apvts.getRawParameterValue ("startQuant");
    pReference = apvts.getRawParameterValue ("reference");
    pRandomness = apvts.getRawParameterValue ("casualita");
    pSwing = apvts.getRawParameterValue ("swing");
    pSwingGrid = apvts.getRawParameterValue ("swingSu");
    pRestart = apvts.getRawParameterValue ("ripartenza");
    pRestartEvery = apvts.getRawParameterValue ("ripartiOgni");
    pRestartUnit = apvts.getRawParameterValue ("ripartiUnita");
    pRepetitions = apvts.getRawParameterValue ("ripetizioni");
    pTranspSteps = apvts.getRawParameterValue ("traspPassi");
    pTranspDist = apvts.getRawParameterValue ("traspDistanza");
    pVelTime = apvts.getRawParameterValue ("velTempo");
    pVelTarget = apvts.getRawParameterValue ("velArrivo");
    pVelRestart = apvts.getRawParameterValue ("velRiparte");

    for (int r = 0; r <= orderRowIndex; ++r)
        for (int c = 0; c < numColumns; ++c)
            if (rowHasColumn (r, (Column) c)) setText (r, (Column) c, defaultText (r, (Column) c));
    engine.prepare (48000.0);
    inEvents.reserve (512);
    outEvents.reserve (2048);
    outBuffer.ensureSize (8192);
}

bool ArpeggioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (! layouts.getMainInputChannelSet().isDisabled()) return false;
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void ArpeggioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // prepare azzera il motore: le note gia' uscite si spengono al primo blocco
    outEvents.clear();
    engine.allNotesOff (0, outEvents);
    for (const auto& e : outEvents) pendingOffs[(size_t) e.note] = true;
    outEvents.clear();
    engine.prepare (sampleRate);
    keysDown.fill (false);
    inEvents.reserve ((size_t) juce::jmax (512, samplesPerBlock));
    dirtyRows = 0x1ff;
}

arpeggio::Params ArpeggioProcessor::currentParams() const
{
    arpeggio::Params p;
    p.mode = pMode->load() >= 0.5f ? arpeggio::Mode::order : arpeggio::Mode::perNote;
    p.numbering = pNumbering->load() >= 0.5f ? arpeggio::Numbering::byOrder : arpeggio::Numbering::byPitch;
    p.reassign = pReassign->load() >= 0.5f ? arpeggio::Reassign::now : arpeggio::Reassign::atBar;
    p.maxNotes = juce::jlimit (1, arpeggio::maxRows, (int) std::lround (pMax->load()));
    p.latch = pLatch->load() >= 0.5f;
    p.scaleOn = pScaleOn->load() >= 0.5f;
    p.tonic = juce::jlimit (0, 11, (int) std::lround (pTonic->load()));
    p.scaleType = juce::jlimit (0, arpeggio::numScales - 1, (int) std::lround (pScaleType->load()));
    p.run = pRun->load() >= 0.5f;
    p.startQuant = (arpeggio::StartQuant) juce::jlimit (0, 2, (int) std::lround (pStartQuant->load()));
    p.refStart = pReference->load() >= 0.5f;
    p.randomness = juce::jlimit (0.0, 1.0, (double) pRandomness->load() / 100.0);
    p.swing = juce::jlimit (0.0, 1.0, (double) pSwing->load() / 100.0);
    p.swingGrid = pSwingGrid->load() >= 0.5f ? arpeggio::SwingGrid::sixteenth : arpeggio::SwingGrid::eighth;
    p.restart = (arpeggio::Restart) juce::jlimit (0, 2, (int) std::lround (pRestart->load()));
    p.restartEvery = juce::jlimit (1, 64, (int) std::lround (pRestartEvery->load()));
    p.restartUnit = pRestartUnit->load() >= 0.5f ? arpeggio::RestartUnit::sixteenths : arpeggio::RestartUnit::bars;
    p.repetitions = juce::jlimit (0, 32, (int) std::lround (pRepetitions->load()));
    p.transpSteps = juce::jlimit (0, 8, (int) std::lround (pTranspSteps->load()));
    p.transpDist = juce::jlimit (-24, 24, (int) std::lround (pTranspDist->load()));
    p.velTime16 = juce::jlimit (0.0, 256.0, (double) std::round (pVelTime->load()));
    p.velTarget = juce::jlimit (1, 127, (int) std::lround (pVelTarget->load()));
    p.velRestart = pVelRestart->load() >= 0.5f;
    return p;
}

void ArpeggioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    outEvents.clear();
    outBuffer.clear();
    if (resetRequested.exchange (false))
    {
        // le note che il motore aveva acceso si spengono prima di azzerarlo
        engine.allNotesOff (0, outEvents);
        engine.reset();
        keysDown.fill (false);
        dirtyRows = 0x1ff;
        for (const auto& e : outEvents) outBuffer.addEvent (juce::MidiMessage::noteOff (1, e.note), 0);
        outEvents.clear();
    }
    for (int k = 0; k < 128; ++k)
        if (pendingOffs[(size_t) k]) { outBuffer.addEvent (juce::MidiMessage::noteOff (1, k), 0); pendingOffs[(size_t) k] = false; }

    if (dirtyRows.load() != 0)
    {
        const juce::SpinLock::ScopedTryLockType lock (linesLock);
        if (lock.isLocked())
        {
            const int d = dirtyRows.exchange (0);
            for (int r = 0; r < arpeggio::maxRows; ++r)
                if (d & (1 << r)) engine.setRow (r, pendingRows[(size_t) r]);
            if (d & (1 << orderRowIndex)) engine.setOrderRow (pendingOrder);
        }
    }

    // note in ingresso; gli altri messaggi (pedale, controlli, pitch bend) passano invariati
    inEvents.clear();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit (0, juce::jmax (0, numSamples - 1), meta.samplePosition);
        if (m.isNoteOn())
        {
            inEvents.push_back ({ pos, true, m.getNoteNumber(), m.getVelocity() });
            keysDown[(size_t) m.getNoteNumber()] = true;
        }
        else if (m.isNoteOff())
        {
            inEvents.push_back ({ pos, false, m.getNoteNumber(), 0 });
            keysDown[(size_t) m.getNoteNumber()] = false;
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff())
        {
            for (int k = 0; k < 128; ++k)
                if (keysDown[(size_t) k]) { inEvents.push_back ({ pos, false, k, 0 }); keysDown[(size_t) k] = false; }
            outBuffer.addEvent (m, pos);
        }
        else
            outBuffer.addEvent (m, pos);
    }

    arpeggio::Transport t;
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
    lastBarQ = barQ;

    engine.process (numSamples, inEvents, currentParams(), t, outEvents);
    for (const auto& e : outEvents)
        outBuffer.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) juce::jlimit (1, 127, e.velocity))
                                 : juce::MidiMessage::noteOff (1, e.note),
                            e.sample);
    midi.swapWith (outBuffer);
}

// ------------------------------------------------------------------ righe

bool ArpeggioProcessor::setText (int row, Column c, const juce::String& text)
{
    if (row < 0 || row > orderRowIndex) return false;
    if (c == Column::order && row != orderRowIndex) return false;
    const auto s = text.trim().toStdString();
    arpeggio::Row r = getUiRow (row);
    arpeggio::OrderLine o = uiOrder.order;
    bool ok = false;
    switch (c)
    {
        case Column::times:     ok = arpeggio::parseTimes (s, r.times); break;
        case Column::pitches:   ok = arpeggio::parsePitches (s, r.pitches); break;
        case Column::accents:   ok = arpeggio::parseAccents (s, r.accents); break;
        case Column::durations: ok = arpeggio::parseDurations (s, r.durations); break;
        case Column::order:     ok = arpeggio::parseOrder (s, o); break;
        case Column::offset:    ok = arpeggio::parseOffset (s, r.offset); break;
    }
    if (! ok) return false;
    if (row == orderRowIndex) { uiOrder.row = r; uiOrder.order = o; }
    else uiRows[(size_t) row] = r;
    apvts.state.setProperty (keyOf (row, c), text.trim(), nullptr);
    pushRow (row);
    return true;
}

void ArpeggioProcessor::pushRow (int row)
{
    {
        const juce::SpinLock::ScopedLockType sl (linesLock);
        if (row == orderRowIndex) pendingOrder = uiOrder;
        else pendingRows[(size_t) row] = uiRows[(size_t) row];
    }
    dirtyRows |= 1 << row;
}

juce::String ArpeggioProcessor::getText (int row, Column c) const
{
    return apvts.state.getProperty (keyOf (row, c), defaultText (row, c)).toString();
}

// ------------------------------------------------------------------ stato

void ArpeggioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ArpeggioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            for (int r = 0; r <= orderRowIndex; ++r)
                for (int c = 0; c < numColumns; ++c)
                    if (rowHasColumn (r, (Column) c) && ! setText (r, (Column) c, getText (r, (Column) c)))
                        setText (r, (Column) c, defaultText (r, (Column) c));
            // Il preset salvato serve solo a mostrarne il nome: non si riapplica.
            arpeggio::storePresetName (apvts.state, arpeggio::presetNameFromState (apvts.state));
            ++textsCounter;
            presetCounter = presetCounter.load() + 1;
        }
}

// ------------------------------------------------------------------ preset

void ArpeggioProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, arpeggio::numPresets()))
        return;
    arpeggio::applyPresetParameters (apvts, index);
    for (int r = 0; r <= orderRowIndex; ++r)
        for (int c = 0; c < numColumns; ++c)
            if (rowHasColumn (r, (Column) c))
            {
                juce::String t;
                if (! arpeggio::presetText (index, r, c, t))
                    t = defaultText (r, (Column) c);
                setText (r, (Column) c, t);
            }
    arpeggio::storePresetName (apvts.state, arpeggio::presetName (index));
    ++textsCounter;
    presetCounter = presetCounter.load() + 1;
}

int ArpeggioProcessor::currentPresetIndex() const
{
    return arpeggio::presetIndex (arpeggio::presetNameFromState (apvts.state));
}

juce::AudioProcessorEditor* ArpeggioProcessor::createEditor() { return new ArpeggioEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ArpeggioProcessor(); }
