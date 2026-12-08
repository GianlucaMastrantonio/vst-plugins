#include "PluginEditor.h"

#ifndef SPETTRO_BUILD_DATE
 #define SPETTRO_BUILD_DATE ""
#endif

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour errorColour { 0xffd9534f };
    const juce::Colour sliderCol   { 0xff2f5683 };
    const juce::Colour liveCol     { 0xff6fa8dc };
    const juce::Colour holdCol     { 0xffe8a33d };

    constexpr int labelH = 18, controlH = 26, toggleH = 22;
    constexpr int yRow0 = 46, yTimes = 104, ySections = 206, yChord = 266, yOut = 368;
    constexpr int ySpectrum = 432, spectrumH = 170, yGrid = ySpectrum + spectrumH + 8, gridH = 62;
    constexpr int editorW = 800, editorH = yGrid + gridH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
}

// ---------------------------------------------------------------- SpectrumView

SpectrumView::SpectrumView (SpettroProcessor& p) : proc (p)
{
    live.fill (-120.0f); hold.fill (-120.0f);
    startTimerHz (30);
    timerCallback();
}

void SpectrumView::timerCallback()
{
    const auto& core = proc.getEngine().viewCore();
    for (int i = 0; i < spettro::viewPoints; ++i)
    {
        const float l = core.liveView[(size_t) i].load (std::memory_order_relaxed);
        live[(size_t) i] = std::max (l, live[(size_t) i] - 3.0f);   // caduta morbida
        hold[(size_t) i] = core.holdView[(size_t) i].load (std::memory_order_relaxed);
    }
    repaint();
}

void SpectrumView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    auto plot = area.reduced (12.0f, 8.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);

    const double sr = proc.getEngine().sampleRate();
    const double fLo = 30.0, fHi = std::min (16000.0, sr * 0.45);
    auto xOf = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    auto yOf = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 90.0f); };

    g.setFont (juce::FontOptions (11.0f));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
        g.setColour (dimText);
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + " kHz" : juce::String ((int) f) + " Hz",
                    juce::Rectangle<float> (xOf (f) + 3.0f, plot.getBottom() + 1.0f, 60.0f, 13.0f), juce::Justification::centredLeft);
    }
    for (float db : { -30.0f, -60.0f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());
    }

    const auto params = proc.currentParams();

    // Note dell'accordo, in tutte le ottave.
    if (params.chordOn)
    {
        const auto chord = proc.getUiChord();
        for (int i = 0; i < chord.size; ++i)
            for (int m = 12; m < 128; ++m)
                if (m % 12 == chord.pcs[(size_t) i])
                {
                    const double f = 440.0 * std::pow (2.0, (m - 69) / 12.0);
                    if (f < fLo || f > fHi) continue;
                    g.setColour (accent.withAlpha (0.28f));
                    g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
                    if (m / 12 - 1 == 4)
                    {
                        g.setColour (accent.withAlpha (0.8f));
                        g.drawText (spettro::noteName (chord.pcs[(size_t) i]), juce::Rectangle<float> (xOf (f) + 2.0f, plot.getY(), 40.0f, 12.0f),
                                    juce::Justification::centredLeft);
                    }
                }
    }

    auto pathOf = [&] (const std::array<float, spettro::viewPoints>& v, bool closed)
    {
        juce::Path p;
        const float w = plot.getWidth() / (float) spettro::viewPoints;
        if (closed) p.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < spettro::viewPoints; ++i)
        {
            const float x = plot.getX() + (i + 0.5f) * w, y = yOf (v[(size_t) i]);
            if (i == 0 && ! closed) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        if (closed) { p.lineTo (plot.getRight(), plot.getBottom()); p.closeSubPath(); }
        return p;
    };

    bool hasHold = false;
    for (float v : hold) if (v > -110.0f) { hasHold = true; break; }
    if (params.photoOn && hasHold)
    {
        g.setColour (holdCol.withAlpha (0.30f));
        g.fillPath (pathOf (hold, true));
        g.setColour (holdCol.withAlpha (0.8f));
        g.strokePath (pathOf (hold, false), juce::PathStrokeType (1.0f));
    }
    g.setColour (liveCol);
    g.strokePath (pathOf (live, false), juce::PathStrokeType (1.4f));

    const int lat = proc.getEngine().latencySamples (params.quality);
    juce::String cap = u8 ("live spectrum (light blue)");
    if (params.photoOn) cap << u8 ("  ·  held snapshot (orange)");
    if (params.chordOn) cap << u8 ("  ·  chord notes");
    cap << u8 ("  ·  latency ") << juce::String (1000.0 * lat / sr, 1) << " ms";
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (cap, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PhotoGridView

PhotoGridView::PhotoGridView (SpettroProcessor& p) : proc (p) { startTimerHz (30); timerCallback(); }

void PhotoGridView::timerCallback()
{
    const auto t = proc.getUiTimes();
    const int step = proc.getEngine().viewStep();
    const double sum = spettro::timesSum16 (t);
    if (step != lastStep || t.size != lastSize || std::abs (sum - lastSum) > 1e-9)
    {
        lastStep = step; lastSize = t.size; lastSum = sum;
        repaint();
    }
}

void PhotoGridView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto t = proc.getUiTimes();
    const double sum = spettro::timesSum16 (t);
    const bool on = proc.currentParams().photoOn;

    auto bar = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    double pos = 0.0;
    for (int i = 0; i < t.size && sum > 0.0; ++i)
    {
        const auto& s = t.steps[(size_t) i];
        const float x0 = bar.getX() + bar.getWidth() * (float) (pos / sum);
        const float x1 = bar.getX() + bar.getWidth() * (float) ((pos + s.len16) / sum);
        auto cell = juce::Rectangle<float> (x0, bar.getY(), x1 - x0, bar.getHeight()).reduced (1.0f, 0.0f);
        if (s.rest)
        {
            g.setColour (dimText.withAlpha (0.4f));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
        }
        else
        {
            g.setColour (holdCol.withAlpha (on ? 0.55f : 0.2f));
            g.fillRoundedRectangle (cell, 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (cell.getX(), cell.getY(), 2.0f, cell.getHeight()));
        }
        if (cell.getWidth() > 34.0f)
        {
            g.setColour (textColour.withAlpha (0.85f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (u8 (spettro::formatSixteenths (s.len16)) + "/16", cell.reduced (5.0f, 0.0f), juce::Justification::centredLeft);
        }
        if (i == lastStep)
        {
            g.setColour (accent);
            g.drawRoundedRectangle (cell.expanded (1.0f), 3.0f, 2.0f);
        }
        pos += s.len16;
    }

    int photos = 0;
    for (int i = 0; i < t.size; ++i) if (! t.steps[(size_t) i].rest) ++photos;
    juce::String cap = u8 ("snapshots: ") + juce::String (photos) + u8 (" per cycle")
                     + u8 ("  ·  cycle of ") + u8 (spettro::formatSixteenths (sum)) + "/16";
    if (! on) cap << u8 ("  ·  section off");
    else if (lastStep < 0) cap << u8 ("  ·  stopped (Start off)");
    else cap << u8 ("  ·  step ") << juce::String (lastStep + 1)
             << (t.size > lastStep && lastStep >= 0 && t.steps[(size_t) lastStep].rest ? u8 (" (skip, the previous one stays)") : u8 (" (snapshot)"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (cap, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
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
        a.append (u8 (t.what), t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- SpettroEditor

SpettroEditor::SpettroEditor (SpettroProcessor& p)
    : AudioProcessorEditor (&p), proc (p), spectrum (p), grid (p)
{
    setupToggle (photoOn, "photoOn", "Pattern snapshots");
    setupSlider (photoMix, "photoMix", "Blend (100 = snapshot only)");
    setupSlider (photoGlide, "photoGlide", "Transition (0 = hard)");
    setupCombo (quality, "quality", u8 ("Quality"));

    setupToggle (strongOn, "strongOn", u8 ("Strongest harmonics"));
    setupSlider (strongN, "strongN", "");
    setupToggle (chordOn, "chordOn", "Spectral chord");
    setupSlider (chordAmount, "chordAmount", "");
    setupToggle (stretchOn, "stretchOn", "Stretch");
    setupSlider (stretch, "stretch", "");

    setupSlider (dry, "dry", "Dry");
    setupSlider (wet, "wet", "Effect");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupText (timesEditor, timesLabel, timesReminder, "Snapshot times",
               u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet  ·  s skips the snapshot (the previous one stays)  ·  Enter to apply"));
    timesEditor.setText (proc.getTimesText(), false);
    timesEditor.onReturnKey = [this] { timesEditor.applyColourToAllText (proc.setTimesText (timesEditor.getText()) ? textColour : errorColour); };
    timesEditor.onFocusLost = timesEditor.onReturnKey;
    timesEditor.onTextChange = [this]
    {
        auto t = spettro::describeTimes (timesEditor.getText().toStdString());
        if (t.empty()) t.push_back ({ "", false, "empty row: write at least one time, for example 4" });
        timesTranslation.setTokens (std::move (t));
    };
    addAndMakeVisible (timesTranslation);

    setupText (chordEditor, chordLabel, chordReminder, "Chord",
               u8 ("C D E F G A B  (or Do Re Mi Fa Sol La Si)  ·  # sharp, b flat (Eb)  ·  in all octaves  ·  Enter to apply"));
    chordEditor.setText (proc.getChordText(), false);
    chordEditor.onReturnKey = [this] { chordEditor.applyColourToAllText (proc.setChordText (chordEditor.getText()) ? textColour : errorColour); };
    chordEditor.onFocusLost = chordEditor.onReturnKey;
    chordEditor.onTextChange = [this]
    {
        auto t = spettro::describeChord (chordEditor.getText().toStdString());
        if (t.empty()) t.push_back ({ "", false, "empty chord: write at least one note, for example A" });
        chordTranslation.setTokens (std::move (t));
    };
    addAndMakeVisible (chordTranslation);

    addAndMakeVisible (spectrum);
    addAndMakeVisible (grid);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    spettropresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (editorW, editorH);
    timesEditor.onTextChange();
    chordEditor.onTextChange();
    startTimerHz (10);
}

SpettroEditor::~SpettroEditor() = default;

void SpettroEditor::timerCallback()
{
    updatePreset();
}

void SpettroEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);

    // Il preset o lo stato caricato possono aver cambiato le righe.
    timesEditor.setText (proc.getTimesText(), false);
    chordEditor.setText (proc.getChordText(), false);
    timesEditor.applyColourToAllText (textColour);
    chordEditor.applyColourToAllText (textColour);
    timesEditor.onTextChange();
    chordEditor.onTextChange();
}

void SpettroEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void SpettroEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
{
    s.label.setText (text, juce::dontSendNotification);
    s.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (s.label);
    s.slider.setSliderStyle (juce::Slider::LinearBar);
    s.slider.setColour (juce::Slider::trackColourId, sliderCol);
    s.slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    s.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s.slider);
    s.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, s.slider);
}

void SpettroEditor::setupToggle (Toggle& t, const juce::String& paramId, const juce::String& text)
{
    t.button.setButtonText (text);
    t.button.setColour (juce::ToggleButton::textColourId, textColour);
    t.button.setColour (juce::ToggleButton::tickColourId, accent);
    t.button.setColour (juce::ToggleButton::tickDisabledColourId, dimText);
    addAndMakeVisible (t.button);
    t.attachment = std::make_unique<ButtonAttachment> (proc.apvts, paramId, t.button);
}

void SpettroEditor::setupText (juce::TextEditor& e, juce::Label& label, juce::Label& reminder, const juce::String& title, const juce::String& hint)
{
    label.setText (title, juce::dontSendNotification);
    label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (label);
    e.setColour (juce::TextEditor::backgroundColourId, panel);
    e.setColour (juce::TextEditor::textColourId, textColour);
    e.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    e.setFont (juce::FontOptions (16.0f));
    addAndMakeVisible (e);
    reminder.setText (hint, juce::dontSendNotification);
    reminder.setColour (juce::Label::textColourId, dimText);
    reminder.setFont (juce::FontOptions (12.0f));
    reminder.setBorderSize ({ 0, 2, 0, 2 });
    addAndMakeVisible (reminder);
}

void SpettroEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Spectrum", 16, 10, 120, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " SPETTRO_VERSION_LABEL " · built " SPETTRO_BUILD_DATE), 108, 16, 240, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("1. snapshots", 16, yRow0 + labelH + 5, 90, 16, juce::Justification::centredLeft);
    g.drawText ("times",         16, yTimes + labelH + 5, 90, 16, juce::Justification::centredLeft);
    g.drawText ("2. 3. 4.",      16, ySections + toggleH + 5, 90, 16, juce::Justification::centredLeft);
    g.drawText ("chord",       16, yChord + labelH + 5, 90, 16, juce::Justification::centredLeft);
    g.drawText ("output",        16, yOut + labelH + 5, 90, 16, juce::Justification::centredLeft);
}

void SpettroEditor::resized()
{
    const int left = 110, right = getWidth() - 16, gap = 12;
    const int colW = (right - left - 3 * gap) / 4;
    auto colX = [&] (int col) { return left + col * (colW + gap); };
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        const int w = colW * span + gap * (span - 1);
        label.setBounds (colX (col), y, w, labelH);
        control.setBounds (colX (col), y + labelH, w, controlH);
    };

    photoOn.button.setBounds (colX (0), yRow0 + labelH, colW, controlH);
    place (photoMix.label, photoMix.slider, 1, yRow0);
    place (photoGlide.label, photoGlide.slider, 2, yRow0);
    place (quality.label, quality.box, 3, yRow0);

    place (timesLabel, timesEditor, 0, yTimes, 4);
    timesReminder.setBounds (left, yTimes + labelH + controlH + 2, right - left, 15);
    timesTranslation.setBounds (left + 2, yTimes + labelH + controlH + 18, right - left - 2, 36);

    const int w3 = (right - left - 2 * gap) / 3;
    auto section = [&] (Toggle& t, LabelledSlider& s, int i)
    {
        const int x = left + i * (w3 + gap);
        t.button.setBounds (x, ySections, w3, toggleH);
        s.slider.setBounds (x, ySections + toggleH + 2, w3, controlH);
        s.label.setBounds (0, 0, 0, 0);
    };
    section (strongOn, strongN, 0);
    section (chordOn, chordAmount, 1);
    section (stretchOn, stretch, 2);

    place (chordLabel, chordEditor, 0, yChord, 4);
    chordReminder.setBounds (left, yChord + labelH + controlH + 2, right - left, 15);
    chordTranslation.setBounds (left + 2, yChord + labelH + controlH + 18, right - left - 2, 36);

    const int w5 = (right - left - 4 * gap) / 5;
    auto five = [&] (juce::Component& label, juce::Component& control, int i)
    {
        const int x = left + i * (w5 + gap);
        label.setBounds (x, yOut, w5, labelH);
        control.setBounds (x, yOut + labelH, w5, controlH);
    };
    five (dry.label, dry.slider, 0);
    five (wet.label, wet.slider, 1);
    five (run.label, run.box, 2);
    five (startQuant.label, startQuant.box, 3);
    five (reference.label, reference.box, 4);

    spectrum.setBounds (16, ySpectrum, getWidth() - 32, spectrumH);
    grid.setBounds (16, yGrid, getWidth() - 32, gridH);

    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
}
