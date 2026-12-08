#include "PluginEditor.h"

#include <cmath>

#ifndef GRANI_BUILD_DATE
 #define GRANI_BUILD_DATE ""
#endif

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour grainCol    { 0xff3d6fa8 };
    const juce::Colour reverseCol  { 0xffd9773a };
    const juce::Colour waveCol     { 0xff5b6472 };
    const juce::Colour okColour    { 0xff6bbf7a };
    const juce::Colour errorColour { 0xffd9534f };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yRow0 = 46, yRow1 = 110, yRow2 = 174, yRow3 = 238, yPattern = 304;
    constexpr int lineStep = 94;                       // etichetta, campo, promemoria, traduzione
    constexpr int yHelp = yPattern + 3 * lineStep, yCounter = yHelp + 18;
    constexpr int yBuffer = yCounter + 26, ySequence = yBuffer + 78;
    constexpr int editorH = ySequence + 70 + 16;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    // Sempre numero intero o misto seguito da "/16": "6½/16", come negli altri plugin.
    juce::String sixteenths (double v) { return juce::String::fromUTF8 (grani::formatSixteenths (v).c_str()) + "/16"; }
}

// ---------------------------------------------------------------- BufferView

BufferView::BufferView (GraniProcessor& p) : proc (p) { startTimerHz (20); }

void BufferView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f).withTrimmedBottom (12.0f);
    const auto& e = proc.getEngine();
    const int head = e.viewHead();
    const float w = plot.getWidth(), midY = plot.getCentreY(), halfH = plot.getHeight() * 0.5f;

    // Forma d'onda: dal piu' vecchio (sinistra, -8 s) al piu' recente (destra).
    g.setColour (waveCol);
    for (int i = 0; i < grani::viewBins; ++i)
    {
        const float v = juce::jlimit (0.0f, 1.0f, e.viewPeak ((head + i) % grani::viewBins));
        const float x = plot.getX() + w * (float) i / (float) grani::viewBins;
        const float hh = juce::jmax (0.5f, v * halfH);
        g.fillRect (juce::Rectangle<float> (x, midY - hh, juce::jmax (1.0f, w / grani::viewBins), 2.0f * hh));
    }

    // Grani attivi: dove stanno leggendo.
    const float seconds = (float) grani::bufferSeconds;
    g.setColour (accent.withAlpha (0.85f));
    int active = 0;
    for (int i = 0; i < grani::maxGrains; ++i)
    {
        const float d = e.viewGrain (i);
        if (d < 0.0f) continue;
        ++active;
        const float x = plot.getRight() - w * juce::jlimit (0.0f, 1.0f, d / seconds);
        g.fillRect (juce::Rectangle<float> (x - 1.0f, plot.getY(), 2.0f, plot.getHeight()));
    }

    const bool frozen = proc.currentParams().freeze;
    juce::String status;
    if (! e.viewRunning())
        status = e.viewPending() ? u8 (" · waiting for start") : u8 (" · Start off");
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("buffer of the last 8 seconds") + (frozen ? u8 (" · FROZEN") : juce::String())
                    + u8 (" · orange lines: where the grains read from (") + juce::String (active) + " active)" + status,
                area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
    g.drawText ("-8 s", juce::Rectangle<float> (plot.getX(), plot.getBottom() + 1.0f, 40.0f, 11.0f), juce::Justification::centredLeft);
    g.drawText ("now", juce::Rectangle<float> (plot.getRight() - 60.0f, plot.getBottom() + 1.0f, 60.0f, 11.0f), juce::Justification::centredRight);
    if (frozen)
    {
        g.setColour (juce::Colour (0xff8fc3ff).withAlpha (0.12f));
        g.fillRect (plot);
    }
}

// ---------------------------------------------------------------- SequenceView

SequenceView::SequenceView (GraniProcessor& p) : proc (p)
{
    startTimerHz (10);
    timerCallback();
}

void SequenceView::timerCallback()
{
    const auto l = proc.getUiLines();
    bool changed = first || l.times.size != lines.times.size || l.pitches.size != lines.pitches.size
                   || l.positions.size != lines.positions.size;
    for (int i = 0; ! changed && i < l.times.size; ++i)
    {
        const auto& a = l.times.steps[(size_t) i];
        const auto& b = lines.times.steps[(size_t) i];
        changed = std::abs (a.len16 - b.len16) > 1e-12 || a.reverse != b.reverse || a.rest != b.rest;
    }
    for (int i = 0; ! changed && i < l.pitches.size; ++i)
        changed = std::abs (l.pitches.values[(size_t) i] - lines.pitches.values[(size_t) i]) > 1e-12;
    for (int i = 0; ! changed && i < l.positions.size; ++i)
        changed = std::abs (l.positions.values[(size_t) i] - lines.positions.values[(size_t) i]) > 1e-12;
    if (changed)
    {
        lines = l;
        first = false;
        repaint();
    }
}

void SequenceView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& tl = lines.times;
    const double cycle16 = grani::timesSum16 (tl);
    const int perCycle = grani::grainsPerTimeCycle (tl);
    if (cycle16 <= 0.0 || tl.size == 0) return;

    // Quanti giri dei tempi mostrare: finche' le tre righe si riallineano, al massimo 64 grani.
    const long long full = grani::fullCycleGrains (lines);
    int cycles = 1;
    if (perCycle > 0)
        cycles = (int) juce::jlimit<long long> (1, juce::jmax (1, 64 / perCycle), full / perCycle);
    const double total16 = cycle16 * cycles;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f).withTrimmedBottom (4.0f);
    const float x0 = plot.getX(), w = plot.getWidth();
    auto xOf = [&] (double t16) { return x0 + w * (float) (t16 / total16); };
    auto yOf = [&] (double st)   // da -24 (basso) a +36 (alto)
    {
        const double u = juce::jlimit (0.0, 1.0, (st + 24.0) / 60.0);
        return plot.getBottom() - (float) u * plot.getHeight();
    };

    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawHorizontalLine ((int) yOf (0.0), x0, x0 + w);
    g.setColour (juce::Colours::white.withAlpha (0.22f));
    for (int c = 1; c < cycles; ++c)
        g.drawVerticalLine ((int) xOf (cycle16 * c), plot.getY(), plot.getBottom());

    const double globalPitch = proc.currentParams().pitchSt;
    double t16 = 0.0;
    long long grainNo = 0;
    for (int c = 0; c < cycles; ++c)
    {
        for (int i = 0; i < tl.size; ++i)
        {
            const auto& s = tl.steps[(size_t) i];
            const float xa = xOf (t16), xb = xOf (t16 + s.len16);
            t16 += s.len16;
            const float bw = juce::jmax (2.0f, xb - xa - 2.0f);
            if (s.rest)
            {
                g.setColour (dimText.withAlpha (0.35f));
                g.drawRect (juce::Rectangle<float> (xa, plot.getCentreY() - 3.0f, bw, 6.0f), 1.0f);
                continue;
            }
            const double st = globalPitch + (lines.pitches.size > 0 ? lines.pitches.values[(size_t) (grainNo % lines.pitches.size)] : 0.0);
            ++grainNo;
            const float y = yOf (st);
            const bool rev = s.reverse || proc.currentParams().direction == grani::Direction::reverse;
            g.setColour (rev ? reverseCol : grainCol);
            g.fillRect (juce::Rectangle<float> (xa, y - 3.0f, bw, 6.0f));
            if (rev && bw > 7.0f)
            {
                juce::Path tri;
                tri.addTriangle (xa + 1.0f, y, xa + 6.0f, y - 3.0f, xa + 6.0f, y + 3.0f);
                g.setColour (background);
                g.fillPath (tri);
            }
        }
    }

    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("grains over time (pitch vertically): blue forward, orange reversed, empty boxes the rests · ")
                    + juce::String (cycles) + (cycles == 1 ? " time cycle" : " time cycles"),
                area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- TokenLine

void TokenLine::paint (juce::Graphics& g)
{
    if (tokens.empty()) return;
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    const juce::FontOptions font (12.5f);
    const juce::FontOptions bold = juce::FontOptions (12.5f).withStyle ("Bold");
    for (size_t i = 0; i < tokens.size(); ++i)
    {
        if (i > 0) a.append (u8 ("  ·  "), font, dimText.withAlpha (0.7f));
        const auto& t = tokens[i];
        a.append (juce::String::fromUTF8 (t.what.c_str()), t.ok ? juce::Font (font) : juce::Font (bold),
                  t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- GraniEditor

GraniEditor::GraniEditor (GraniProcessor& p)
    : AudioProcessorEditor (&p), proc (p), bufferView (p), sequenceView (p)
{
    setupCombo (mode, "mode", "Mode");
    setupSlider (density, "density", u8 ("Density (grains/s)"));
    setupCombo (legato, "legato", "Legato");
    setupSlider (size, "size", "Size");
    setupCombo (shape, "shape", "Shape");
    setupSlider (position, "position", "Position (back)");
    setupSlider (pitch, "pitch", "Pitch");
    setupCombo (direction, "direction", "Direction");
    setupSlider (randomness, "randomness", u8 ("Randomness"));
    setupSlider (dry, "dry", "Dry");
    setupSlider (wet, "wet", "Grains");
    setupCombo (freeze, "freeze", "Freeze");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupLine (0, "Times (/16)");
    setupLine (1, "Pitches (semitones)");
    setupLine (2, "Positions (/16 back)");

    patternHelp.setText (u8 ("The three rows each run on their own. Enter to apply; "
                             "an invalid row turns red and the previous one stays in use."),
                         juce::dontSendNotification);
    cloudHelp.setText (u8 ("Cloud: one grain every 1/density seconds, taken Position back in the buffer and Size long. "
                           "With Randomness the position (up to 1 s), pitch (up to 12 semitones) and timing vary. "
                           "Switch to Pattern to write the grains' times, pitches and positions."),
                       juce::dontSendNotification);
    for (auto* l : { &patternHelp, &cloudHelp })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (*l);
    }
    counter.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (counter);
    runNote.setColour (juce::Label::textColourId, dimText);
    runNote.setFont (juce::FontOptions (12.0f));
    runNote.setBorderSize ({ 0, 2, 0, 2 });
    runNote.setMinimumHorizontalScale (0.9f);
    addAndMakeVisible (runNote);

    mode.box.onChange = [this] { updateVisibility(); };

    addAndMakeVisible (bufferView);
    addAndMakeVisible (sequenceView);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    granipresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (760, editorH);
    updateVisibility();
    updateInfo();
    startTimerHz (10);
}

GraniEditor::~GraniEditor() = default;

void GraniEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void GraniEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
{
    s.label.setText (text, juce::dontSendNotification);
    s.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (s.label);
    s.slider.setSliderStyle (juce::Slider::LinearBar);
    s.slider.setColour (juce::Slider::trackColourId, grainCol.darker (0.3f));
    s.slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    s.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s.slider);
    s.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, s.slider);
}

void GraniEditor::setupLine (int index, const juce::String& text)
{
    auto& l = lineEds[(size_t) index];
    l.label.setText (text, juce::dontSendNotification);
    l.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (l.label);
    l.editor.setText (proc.getLineText (index), false);
    l.editor.setColour (juce::TextEditor::backgroundColourId, panel);
    l.editor.setColour (juce::TextEditor::textColourId, textColour);
    l.editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    l.editor.setFont (juce::FontOptions (16.0f));
    l.editor.onReturnKey = [this, index] { applyLine (index); };
    l.editor.onFocusLost = [this, index] { applyLine (index); };
    l.editor.onTextChange = [this, index] { translateLine (index); };
    addAndMakeVisible (l.editor);

    // Promemoria fisso: solo i simboli validi in questa riga.
    static const char* reminders[3] = {
        "numbers = sixteenths  ·  1/2 fractions  ·  t triplet  ·  r reverse  ·  s rest",
        "semitones  ·  decimals = cents (3.5 = 3 semitones and 50 cents)",
        "sixteenths back  ·  1/2 fractions  ·  t triplet" };
    l.reminder.setText (u8 (reminders[index]), juce::dontSendNotification);
    l.reminder.setColour (juce::Label::textColourId, dimText);
    l.reminder.setFont (juce::FontOptions (12.0f));
    l.reminder.setBorderSize ({ 0, 2, 0, 2 });
    addAndMakeVisible (l.reminder);
    addAndMakeVisible (l.translation);
    translateLine (index);
}

void GraniEditor::translateLine (int index)
{
    const auto text = lineEds[(size_t) index].editor.getText().toStdString();
    std::vector<grani::TokenInfo> t = index == 0 ? grani::describeTimes (text)
                                    : index == 1 ? grani::describePitches (text)
                                                 : grani::describePositions (text);
    if (t.empty())
        t.push_back ({ "", false, "empty row: write at least one value" });
    lineEds[(size_t) index].translation.setTokens (std::move (t));
}

void GraniEditor::applyLine (int index)
{
    auto& ed = lineEds[(size_t) index].editor;
    const bool ok = proc.setLineText (index, ed.getText());
    ed.applyColourToAllText (ok ? textColour : errorColour);
    updateInfo();
}

void GraniEditor::updateVisibility()
{
    const bool isPattern = mode.box.getSelectedItemIndex() != 0;
    lastPattern = isPattern;
    for (auto& l : lineEds)
    {
        l.label.setVisible (isPattern); l.editor.setVisible (isPattern);
        l.reminder.setVisible (isPattern); l.translation.setVisible (isPattern);
    }
    patternHelp.setVisible (isPattern);
    counter.setVisible (isPattern);
    sequenceView.setVisible (isPattern);
    legato.label.setVisible (isPattern);
    legato.box.setVisible (isPattern);
    density.label.setVisible (! isPattern);
    density.slider.setVisible (! isPattern);
    cloudHelp.setVisible (! isPattern);
    resized();
}

void GraniEditor::timerCallback()
{
    updatePreset();
    const bool isPattern = mode.box.getSelectedItemIndex() != 0;
    if (isPattern != lastPattern) updateVisibility();
    updateInfo();
}

void GraniEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i)
    {
        auto& ed = lineEds[(size_t) i].editor;
        if (ed.hasKeyboardFocus (true))
            continue;
        ed.setText (proc.getLineText (i), false);
        ed.applyColourToAllText (textColour);
        translateLine (i);
    }
}

void GraniEditor::updateInfo()
{
    const auto l = proc.getUiLines();
    const int perCycle = grani::grainsPerTimeCycle (l.times);
    const auto dot = u8 (" · ");
    const double bar16 = 4.0 * proc.getBarQForView();
    juce::String text = "sum " + sixteenths (grani::timesSum16 (l.times)) + " of " + sixteenths (bar16)
                        + u8 (" of a bar") + dot
                        + juce::String (perCycle) + (perCycle == 1 ? " grain" : " grains") + " per time cycle";
    if (perCycle > 0)
        text << dot << "full cycle of the three rows: " << juce::String (grani::fullCycleGrains (l)) << " grains";
    else
        text << dot << "only rests: no grains";
    if (counter.getText() != text) counter.setText (text, juce::dontSendNotification);
    counter.setColour (juce::Label::textColourId, perCycle > 0 ? okColour : errorColour);

    // Nota sull'Avvio, come negli altri plugin.
    const auto prm = proc.currentParams();
    juce::String rn;
    if (! prm.run)
        rn = u8 ("Start off: no new grains, the ones playing finish on their own and the dry signal passes.");
    else
    {
        const char* q = prm.startQuant == grani::StartQuant::none ? "immediately"
                      : prm.startQuant == grani::StartQuant::sixteenth ? "from the next sixteenth"
                                                                       : "from the next bar";
        rn = u8 ("Start on: when switched on the grains restart ") + q;
        if (lastPattern)
            rn << u8 (prm.refStart ? ", with the three rows from the top." : ", with the rows aligned to the song.");
        else
            rn << ".";
    }
    if (runNote.getText() != rn)
        runNote.setText (rn, juce::dontSendNotification);
}

void GraniEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Grains", 16, 10, 100, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " GRANI_VERSION_LABEL " · built " GRANI_BUILD_DATE), 90, 16, 240, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("emission", 16, yRow0 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("reading",   16, yRow1 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("output",    16, yRow2 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("start",     16, yRow3 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText (lastPattern ? "pattern" : "cloud", 16, yPattern + labelH + 5, 80, 16, juce::Justification::centredLeft);
}

void GraniEditor::resized()
{
    const int left = 100, right = getWidth() - 16, gap = 12;
    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
    const int colW = (right - left - 3 * gap) / 4;

    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        const int x = left + col * (colW + gap);
        const int w = colW * span + gap * (span - 1);
        label.setBounds (x, y, w, labelH);
        control.setBounds (x, y + labelH, w, controlH);
    };

    place (mode.label, mode.box, 0, yRow0);
    place (density.label, density.slider, 1, yRow0);
    place (legato.label, legato.box, 1, yRow0);
    place (size.label, size.slider, 2, yRow0);
    place (shape.label, shape.box, 3, yRow0);

    place (position.label, position.slider, 0, yRow1);
    place (pitch.label, pitch.slider, 1, yRow1);
    place (direction.label, direction.box, 2, yRow1);
    place (randomness.label, randomness.slider, 3, yRow1);

    place (dry.label, dry.slider, 0, yRow2);
    place (wet.label, wet.slider, 1, yRow2);
    place (freeze.label, freeze.box, 2, yRow2);

    place (run.label, run.box, 0, yRow3);
    place (startQuant.label, startQuant.box, 1, yRow3);
    place (reference.label, reference.box, 2, yRow3);
    runNote.setBounds (left, yRow3 + labelH + controlH + 2, right - left, 16);

    for (int i = 0; i < 3; ++i)
    {
        auto& l = lineEds[(size_t) i];
        const int y = yPattern + i * lineStep;
        place (l.label, l.editor, 0, y, 4);
        l.reminder.setBounds (left, y + labelH + controlH + 2, right - left, 15);
        l.translation.setBounds (left + 2, y + labelH + controlH + 18, right - left - 2, 30);
    }
    patternHelp.setBounds (left, yHelp, right - left, 16);
    counter.setBounds (left, yCounter, right - left, 18);
    cloudHelp.setBounds (left, yPattern + 4, right - left, 60);

    if (lastPattern)
    {
        bufferView.setBounds (16, yBuffer, getWidth() - 32, ySequence - yBuffer - 8);
        sequenceView.setBounds (16, ySequence, getWidth() - 32, getHeight() - ySequence - 16);
    }
    else
        bufferView.setBounds (16, yPattern + 80, getWidth() - 32, getHeight() - (yPattern + 80) - 16);
    juce::ignoreUnused (ySequence);
}
