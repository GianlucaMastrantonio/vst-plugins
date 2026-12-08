#include "PluginEditor.h"

#include <cmath>

#ifndef RAFFICA_BUILD_DATE
 #define RAFFICA_BUILD_DATE ""
#endif

namespace
{
    const juce::Colour background   { 0xff1c1f24 };
    const juce::Colour panel        { 0xff262a31 };
    const juce::Colour textColour   { 0xffd8dbe0 };
    const juce::Colour dimText      { 0xff8a919c };
    const juce::Colour accent       { 0xffe8a33d };
    const juce::Colour sliceA       { 0xff3d6fa8 };
    const juce::Colour sliceB       { 0xff2f5683 };
    const juce::Colour sliceLit     { 0xff7fb6f0 };
    const juce::Colour originalCol  { 0xff4a4f58 };
    const juce::Colour originalLit  { 0xff8b919c };
    const juce::Colour restCol      { 0xff1f2329 };
    const juce::Colour okColour     { 0xff6cc46c };
    const juce::Colour shortCol     { 0xffb84a4a };   // fetta al contrario accorciata
    const juce::Colour shortTail    { 0xff5c2a2a };   // la sua parte muta
    const juce::Colour shortLit     { 0xffe07a7a };
    const juce::Colour silentCol    { 0xff16181c };   // fetta di silenzio
    const juce::Colour silentLit    { 0xff30343c };
    const juce::Colour errorColour  { 0xffd9534f };

    constexpr int labelH = 18, controlH = 26;

    // Posizioni verticali delle righe.
    constexpr int yCattura = 46, yInfo = 94, yRaffica = 120, yExtra = 168, yUscita = 300, yAvvio = 354, ySchedule = 444;

    juce::String sixteenths (double v16) { return juce::String (raffica::formatSixteenths (v16)); }

    double barQOf (const RafficaProcessor& p)
    {
        return p.getMeterNumerator() * 4.0 / juce::jmax (1, p.getMeterDenominator());
    }
}

// ---------------------------------------------------------------- ScheduleView

ScheduleView::ScheduleView (RafficaProcessor& p) : proc (p)
{
    startsQ.assign ((size_t) raffica::maxSlices + 1, 0.0);
    reversed.assign ((size_t) raffica::maxSlices + 1, 0);
    silent.assign ((size_t) raffica::maxSlices + 1, 0);
    startTimerHz (30);
    timerCallback();
}

void ScheduleView::timerCallback()
{
    const auto params = proc.currentParams (barQOf (proc));
    std::vector<double> s ((size_t) raffica::maxSlices + 1, 0.0);
    std::unique_ptr<bool[]> rev (new bool[(size_t) raffica::maxSlices + 1]());
    std::unique_ptr<bool[]> sil (new bool[(size_t) raffica::maxSlices + 1]());
    const int n = raffica::buildSchedule (params, proc.getUiPattern(), 1e9, s.data(), raffica::maxSlices + 1,
                                          rev.get(), sil.get());
    std::vector<char> r ((size_t) raffica::maxSlices + 1, 0), z ((size_t) raffica::maxSlices + 1, 0);
    for (int k = 0; k < n; ++k)
    {
        r[(size_t) k] = rev[(size_t) k] ? 1 : 0;
        z[(size_t) k] = sil[(size_t) k] ? 1 : 0;
    }

    const bool changed = n != nSlices || std::abs (params.totalQ - totalQ) > 1e-12 || params.mix != mix
                      || ! std::equal (s.begin(), s.begin() + n + 1, startsQ.begin())
                      || ! std::equal (r.begin(), r.begin() + n, reversed.begin())
                      || ! std::equal (z.begin(), z.begin() + n, silent.begin());
    if (changed)
    {
        startsQ = std::move (s);
        reversed = std::move (r);
        silent = std::move (z);
        nSlices = n;
        totalQ = params.totalQ;
        mix = params.mix;
    }

    // Durante la riproduzione si ridisegna sempre, per la fetta accesa e il cursore.
    if (changed || (proc.getShowPlayback() && proc.getUiState().playing.load()))
        repaint();
}

void ScheduleView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& ui = proc.getUiState();
    const bool show    = proc.getShowPlayback();
    const bool playing = show && ui.playing.load();
    const bool active  = playing && ui.active.load();
    const bool dimmed  = playing && ! active;  // fra una raffica e l'altra
    const int  litSlice = active ? ui.slice.load() : -1;

    auto bar = area.reduced (10.0f, 24.0f);
    const float w = bar.getWidth();
    const double total = juce::jmax (1e-6, totalQ);
    auto xOf = [&] (double q) { return bar.getX() + w * (float) (q / total); };
    auto fade = [&] (juce::Colour c) { return dimmed ? c.withMultipliedAlpha (0.35f) : c; };

    for (int k = 0; k < nSlices; ++k)
    {
        const double q0 = startsQ[(size_t) k], q1 = startsQ[(size_t) k + 1];
        const float x0 = xOf (q0);
        const float x1 = xOf (q1);
        const auto rect = juce::Rectangle<float> (x0, bar.getY(), juce::jmax (1.0f, x1 - x0), bar.getHeight());
        const bool rev = reversed[(size_t) k] != 0;
        const bool sil = silent[(size_t) k] != 0;
        const bool shortened = rev && (q1 - q0) > q0 + 1e-9;  // non c'e' abbastanza registrato

        juce::Colour c = k == 0 ? originalCol : (k % 2 ? sliceA : sliceB);
        if (shortened)
            c = shortCol;
        if (sil)
            c = silentCol;
        if (k == litSlice)
            c = sil ? silentLit : (k == 0 ? originalLit : (shortened ? shortLit : sliceLit));
        g.setColour (fade (c));
        g.fillRect (rect);

        if (sil)
        {
            // Fetta vuota: solo il contorno.
            g.setColour (fade (juce::Colours::white.withAlpha (0.25f)));
            g.drawRect (rect.reduced (1.0f, 0.5f), 1.0f);
        }

        if (shortened)
        {
            // Parte muta: dopo i q0 quarti che si possono rileggere al contrario.
            const float xs = xOf (q0 + q0);
            g.setColour (fade (shortTail));
            g.fillRect (juce::Rectangle<float> (xs, bar.getY(), juce::jmax (0.0f, x1 - xs), bar.getHeight()));
        }

        if (rev)
        {
            // Tratteggio e freccia verso sinistra: la fetta suona al contrario.
            g.saveState();
            g.reduceClipRegion (rect.toNearestInt());
            g.setColour (juce::Colours::white.withAlpha (dimmed ? 0.07f : 0.16f));
            for (float x = x0 - bar.getHeight(); x < x1; x += 7.0f)
                g.drawLine (x, bar.getBottom(), x + bar.getHeight(), bar.getY(), 1.0f);
            g.restoreState();

            if (x1 - x0 > 12.0f)
            {
                const float cx = x0 + juce::jmin (12.0f, (x1 - x0) * 0.5f), cy = bar.getY() + 10.0f;
                juce::Path arrow;
                arrow.addTriangle (cx - 5.0f, cy, cx + 4.0f, cy - 5.0f, cx + 4.0f, cy + 5.0f);
                g.setColour (juce::Colours::white.withAlpha (dimmed ? 0.35f : 0.9f));
                g.fillPath (arrow);
            }
        }
    }

    // Parte dopo il pattern suonato una volta sola.
    const double endQ = nSlices > 0 ? startsQ[(size_t) nSlices] : 0.0;
    if (endQ < total - 1e-9)
    {
        const auto rest = juce::Rectangle<float> (xOf (endQ), bar.getY(), bar.getRight() - xOf (endQ), bar.getHeight());
        g.setColour (restCol);
        g.fillRect (rest);
        if (rest.getWidth() > 70.0f)
        {
            g.setColour (dimText);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (mix == raffica::MixMode::gate ? "silence" : "normal signal",
                        rest, juce::Justification::centred);
        }
    }

    // Griglia dei sedicesimi.
    const double total16 = total * 4.0;
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    for (int i = 1; i < (int) std::ceil (total16 - 1e-9); ++i)
        g.drawVerticalLine ((int) xOf (i / 4.0), bar.getY(), bar.getBottom());

    // Bordi delle fette.
    g.setColour (fade (accent));
    for (int k = 1; k < nSlices; ++k)
        g.fillRect (juce::Rectangle<float> (xOf (startsQ[(size_t) k]) - 0.75f, bar.getY() - 4.0f, 1.5f, bar.getHeight() + 8.0f));

    // Cursore.
    if (active)
    {
        const float x = xOf (juce::jlimit (0.0, total, ui.posQ.load()));
        g.setColour (juce::Colours::white);
        g.fillRect (juce::Rectangle<float> (x - 1.0f, bar.getY() - 6.0f, 2.0f, bar.getHeight() + 12.0f));
    }

    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    const bool firstSilent = nSlices > 0 && silent[0] != 0;
    g.drawText ("burst: " + juce::String (nSlices) + (nSlices == 1 ? " slice" : " slices")
                    + " in " + sixteenths (endQ * 4.0) + "/16"
                    + juce::String::fromUTF8 (firstSilent ? "  (the first is silence, recording goes on)"
                                                          : "  (the first, grey, is the original signal)"),
                area.withHeight (22.0f).reduced (10.0f, 0.0f).withTrimmedRight (170.0f),
                juce::Justification::centredLeft);

    if (show)
    {
        juce::String status;
        if (! ui.running.load() && ! ui.pending.load())
            status = "Start off: dry signal";
        else if (ui.pending.load() && ui.playing.load())
            status = "waiting for start";
        else if (! ui.playing.load())
            status = "transport stopped";
        else if (active)
            status = "slice " + juce::String (litSlice + 1) + " of " + juce::String (nSlices);
        else
            status = "next capture in "
                   + juce::String ((int) std::ceil (ui.nextQ.load() * 4.0 - 1e-6)) + "/16";

        g.drawText (status, area.withTrimmedTop (area.getHeight() - 22.0f).reduced (10.0f, 0.0f),
                    juce::Justification::centredLeft);
    }
}

// ---------------------------------------------------------------- TokenLine

void TokenLine::paint (juce::Graphics& g)
{
    if (tokens.empty())
        return;
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    const juce::Font font (juce::FontOptions (12.5f));
    const juce::Font bold (juce::FontOptions (12.5f).withStyle ("Bold"));
    for (size_t i = 0; i < tokens.size(); ++i)
    {
        if (i > 0)
            a.append (juce::String::fromUTF8 ("  ·  "), font, dimText.withAlpha (0.7f));
        const auto& t = tokens[i];
        a.append (juce::String::fromUTF8 (t.what.c_str()), t.ok ? font : bold,
                  t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- RafficaEditor

RafficaEditor::RafficaEditor (RafficaProcessor& p)
    : AudioProcessorEditor (&p), proc (p), schedule (p)
{
    setupCombo (interval, "interval", "Interval");
    setupSlider (offset, "offset", "Offset (/16)");
    setupSlider (totalLength, "totalLength", "Total length (/16)");
    setupCombo (mode, "mode", "Burst");
    setupCombo (patternEnd, "patternEnd", "Pattern end");
    setupSlider (curveStart, "curveStart", "First slice (/16)");
    setupSlider (curveEnd, "curveEnd", "Last slice (/16)");
    setupCombo (shape, "shape", "Shape");
    setupCombo (mix, "mix", "Mix");
    setupSlider (fade, "fade", "Fade (ms)");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    runNote.setColour (juce::Label::textColourId, dimText);
    runNote.setFont (juce::FontOptions (12.0f));
    runNote.setJustificationType (juce::Justification::topLeft);
    runNote.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (runNote);

    infoLine.setColour (juce::Label::textColourId, dimText);
    infoLine.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (infoLine);

    patternLabel.setText ("Pattern (/16)", juce::dontSendNotification);
    patternLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (patternLabel);

    patternCounter.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (patternCounter);

    patternWarning.setFont (juce::FontOptions (12.0f));
    patternWarning.setColour (juce::Label::textColourId, shortLit);
    patternWarning.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (patternWarning);

    patternHelp.setText (juce::String::fromUTF8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet\n"
                                                 "r reverse  ·  s silence  ·  Enter to apply"),
                         juce::dontSendNotification);
    patternHelp.setMinimumHorizontalScale (1.0f);
    patternHelp.setColour (juce::Label::textColourId, dimText);
    patternHelp.setFont (juce::FontOptions (12.0f));
    patternHelp.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (patternHelp);

    patternEditor.setText (proc.getPatternText(), false);
    patternEditor.setColour (juce::TextEditor::backgroundColourId, panel);
    patternEditor.setColour (juce::TextEditor::textColourId, textColour);
    patternEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    patternEditor.setFont (juce::FontOptions (16.0f));
    patternEditor.onReturnKey = [this] { applyPattern(); };
    patternEditor.onFocusLost = [this] { applyPattern(); };
    patternEditor.onTextChange = [this] { translatePattern(); };
    addAndMakeVisible (patternEditor);
    addAndMakeVisible (translation);

    mode.box.onChange = [this] { updateVisibility(); };

    addAndMakeVisible (schedule);

    showPlayback.setToggleState (proc.getShowPlayback(), juce::dontSendNotification);
    showPlayback.setColour (juce::ToggleButton::textColourId, dimText);
    showPlayback.setColour (juce::ToggleButton::tickColourId, accent);
    showPlayback.onClick = [this]
    {
        proc.setShowPlayback (showPlayback.getToggleState());
        schedule.repaint();
    };
    addAndMakeVisible (showPlayback);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    rafficapresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (660, 588);
    updateVisibility();
    translatePattern();
    updateInfo();
    startTimerHz (10);
}

RafficaEditor::~RafficaEditor() = default;

void RafficaEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void RafficaEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
{
    s.label.setText (text, juce::dontSendNotification);
    s.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (s.label);

    s.slider.setSliderStyle (juce::Slider::LinearBar);
    s.slider.setColour (juce::Slider::trackColourId, sliceB);
    s.slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    s.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s.slider);
    s.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, s.slider);
    s.slider.setNumDecimalPlacesToDisplay (paramId == "offset" || paramId == "totalLength" ? 0 : 2);
}

void RafficaEditor::applyPattern()
{
    const bool ok = proc.setPatternText (patternEditor.getText());
    patternEditor.setColour (juce::TextEditor::textColourId, ok ? textColour : errorColour);
    patternEditor.applyColourToAllText (ok ? textColour : errorColour);
    translatePattern();
    updateInfo();
}

void RafficaEditor::translatePattern()
{
    auto tokens = raffica::describePattern (patternEditor.getText().toStdString());
    bool anyOk = false;
    for (const auto& t : tokens)
        anyOk = anyOk || t.ok;
    if (tokens.empty())
        tokens.push_back ({ "", false, "empty pattern: the previous one stays" });
    else if (! anyOk)
        tokens.push_back ({ "", false, "no valid slice: the previous pattern stays" });
    translation.setTokens (std::move (tokens));
}

void RafficaEditor::updateVisibility()
{
    const bool isPattern = mode.box.getSelectedItemIndex() <= 0;
    for (juce::Component* c : { (juce::Component*) &patternLabel, (juce::Component*) &patternHelp,
                                (juce::Component*) &patternEditor, (juce::Component*) &patternCounter,
                                (juce::Component*) &patternWarning, (juce::Component*) &translation,
                                (juce::Component*) &patternEnd.label, (juce::Component*) &patternEnd.box })
        c->setVisible (isPattern);
    for (juce::Component* c : { (juce::Component*) &curveStart.label, (juce::Component*) &curveStart.slider,
                                (juce::Component*) &curveEnd.label, (juce::Component*) &curveEnd.slider,
                                (juce::Component*) &shape.label, (juce::Component*) &shape.box })
        c->setVisible (! isPattern);
}

void RafficaEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);

    // Il preset o lo stato caricato possono aver cambiato pattern e modo.
    patternEditor.setText (proc.getPatternText(), false);
    patternEditor.setColour (juce::TextEditor::textColourId, textColour);
    patternEditor.applyColourToAllText (textColour);
    translatePattern();
    updateVisibility();
}

void RafficaEditor::timerCallback()
{
    updatePreset();
    updateInfo();
}

void RafficaEditor::updateInfo()
{
    // Riga del metro.
    const int num = proc.getMeterNumerator(), den = proc.getMeterDenominator();
    const double bar16 = num * 16.0 / juce::jmax (1, den);
    const auto params = proc.currentParams (bar16 / 4.0);
    const double interval16 = params.intervalBars > 0 ? params.intervalBars * bar16 : params.intervalQ * 4.0;

    const auto dot = juce::String::fromUTF8 ("  ·  ");
    infoLine.setText ("meter " + juce::String (num) + "/" + juce::String (den)
                          + dot + "Interval = " + sixteenths (interval16) + "/16"
                          + dot + "1 bar = " + sixteenths (bar16) + "/16",
                      juce::dontSendNotification);

    // Contatore del pattern.
    const double sum = raffica::patternSum16 (proc.getUiPattern());
    const double total16 = params.totalQ * 4.0;
    const double ratio = sum > 0.0 ? total16 / sum : 0.0;
    const bool clean = std::abs (sum - total16) < 1e-6 || (ratio > 0.0 && std::abs (ratio - std::round (ratio)) < 1e-6);

    patternCounter.setText ("sum " + sixteenths (sum) + "/16 of " + sixteenths (total16) + "/16",
                            juce::dontSendNotification);
    patternCounter.setColour (juce::Label::textColourId, clean ? okColour : accent);

    // Avvisi sulle fette al contrario.
    const auto pat = proc.getUiPattern();
    juce::String warning;
    if (params.mode == raffica::BurstMode::pattern && pat.size > 0)
    {
        std::vector<double> q ((size_t) raffica::maxSlices + 1, 0.0);
        std::unique_ptr<bool[]> rev (new bool[(size_t) raffica::maxSlices + 1]());
        const int n = raffica::buildSchedule (params, pat, 1e9, q.data(), raffica::maxSlices + 1, rev.get());
        int shortCount = 0;
        for (int k = 1; k < n; ++k)
        {
            const double q0 = q[(size_t) k], len = q[(size_t) k + 1] - q0;
            if (! rev[(size_t) k] || len <= q0 + 1e-9)
                continue;
            if (shortCount++ == 0)
                warning = "slice " + juce::String (k + 1) + " ("
                        + sixteenths (pat.values16[(size_t) (k % pat.size)]) + "r) shortened: needs "
                        + sixteenths (len * 4.0) + "/16, recorded " + sixteenths (q0 * 4.0) + "/16";
        }
        if (shortCount > 1)
            warning << " (and " << (shortCount - 1) << ")";
        if (pat.reverse[0])
        {
            warning = warning.isEmpty() ? juce::String::fromUTF8 ("r on the first slice ignored: the first slice is the original")
                                        : warning + juce::String::fromUTF8 ("  ·  r on the first slice ignored");
        }
    }
    patternWarning.setText (warning, juce::dontSendNotification);

    // Nota sull'Avvio.
    juce::String rn;
    if (! params.run)
        rn = juce::String::fromUTF8 ("Start off: no captures, the running burst fades out "
                                     "and the dry signal passes.");
    else
    {
        const char* q = params.startQuant == raffica::StartQuant::none ? "immediately"
                      : params.startQuant == raffica::StartQuant::sixteenth ? "from the next sixteenth"
                                                                              : "from the next bar";
        rn = juce::String::fromUTF8 ("Start on: when you switch it on, captures restart ") + q
           + juce::String::fromUTF8 (params.refStart ? ", with the Interval and Offset grid restarting from the moment of the start."
                                                     : ", on the song's Interval and Offset grid.");
    }
    if (runNote.getText() != rn)
        runNote.setText (rn, juce::dontSendNotification);
}

void RafficaEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Burst", 16, 10, 200, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " RAFFICA_VERSION_LABEL " · built " RAFFICA_BUILD_DATE), 112, 16, 240, 20, juce::Justification::centredLeft);

    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("capture", 16, yCattura + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("burst", 16, yRaffica + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("output",  16, yUscita + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("start",   16, yAvvio + labelH + 5, 80, 16, juce::Justification::centredLeft);
}

void RafficaEditor::resized()
{
    const int left = 96, right = getWidth() - 16, gap = 12;
    const int colW = (right - left - 2 * gap) / 3;

    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        const int x = left + col * (colW + gap);
        const int w = colW * span + gap * (span - 1);
        label.setBounds (x, y, w, labelH);
        control.setBounds (x, y + labelH, w, controlH);
    };

    place (interval.label, interval.box, 0, yCattura);
    place (offset.label, offset.slider, 1, yCattura);
    place (totalLength.label, totalLength.slider, 2, yCattura);
    infoLine.setBounds (left, yInfo, right - left, 18);

    place (mode.label, mode.box, 0, yRaffica);
    place (patternLabel, patternEditor, 1, yRaffica, 2);
    place (curveStart.label, curveStart.slider, 1, yRaffica);
    place (curveEnd.label, curveEnd.slider, 2, yRaffica);

    // Sotto la riga della raffica: in Pattern il selettore di fine, il contatore e
    // l'aiuto; in Curva la forma.
    const int extraX = left + colW + gap, extraW = 2 * colW + gap;
    place (patternEnd.label, patternEnd.box, 0, yExtra);
    patternHelp.setBounds (extraX, yExtra, extraW, 34);
    translation.setBounds (extraX + 2, yExtra + 36, extraW - 2, 58);
    patternCounter.setBounds (extraX, yExtra + 94, extraW, 18);
    patternWarning.setBounds (extraX, yExtra + 112, extraW, 18);
    shape.label.setBounds (extraX, yExtra + 4, 60, controlH);
    shape.box.setBounds (extraX + 60, yExtra + 4, extraW - 60, controlH);

    place (mix.label, mix.box, 0, yUscita);
    place (fade.label, fade.slider, 1, yUscita);

    place (run.label, run.box, 0, yAvvio);
    place (startQuant.label, startQuant.box, 1, yAvvio);
    place (reference.label, reference.box, 2, yAvvio);
    runNote.setBounds (left, yAvvio + labelH + controlH + 2, right - left, 40);

    schedule.setBounds (16, ySchedule, getWidth() - 32, getHeight() - ySchedule - 16);
    showPlayback.setBounds (schedule.getRight() - 160, schedule.getY() + 2, 152, 19);

    presetLabel.setBounds (right - 230 - 60, 10, 56, 26);
    presetBox.setBounds (right - 230, 10, 230, 26);
}
