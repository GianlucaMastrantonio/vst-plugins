#include "PluginEditor.h"

#ifndef SENI_BUILD_DATE
 #define SENI_BUILD_DATE ""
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
    const juce::Colour sineCol     { 0xff5b8fd0 };
    const juce::Colour quasiCol    { 0xff8a6fc0 };
    const juce::Colour subCol      { 0xff3a9e8f };

    constexpr int labelH = 18, controlH = 26, rowStep = 56;
    constexpr int yPartials = 50, yR1 = 156, yR2 = yR1 + rowStep, yR3 = yR2 + rowStep, yR4 = yR3 + rowStep;
    constexpr int yPView = yR4 + rowStep + 4, pViewH = 104;
    constexpr int yPulse = yPView + pViewH + 18, yP1 = yPulse + 104, yP2 = yP1 + rowStep;
    constexpr int yPulseView = yP2 + rowStep + 4, pulseViewH = 74;
    constexpr int editorH = yPulseView + pulseViewH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    juce::String noteName (int n)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
    }

    juce::String hz (double f)
    {
        if (f < 1000.0) return juce::String (juce::roundToInt (f)) + " Hz";
        const double k = f / 1000.0;
        if (std::abs (k - std::round (k)) < 0.005) return juce::String (juce::roundToInt (k)) + " kHz";
        return juce::String (k, k < 10.0 ? 2 : 1) + " kHz";
    }

    juce::String partialsReminder (seni::PartialMode m)
    {
        return m == seni::PartialMode::harmonics
            ? u8 ("numbers = harmonics (1 the note, 2 the octave above, 3 the fifth above the octave)  ·  decimals or fractions for inharmonic sines  ·  :dB volume, e.g. 3:-12  ·  Enter to apply")
            : u8 ("numbers = semitones from the note (12 octave, 7 fifth, -12 octave below)  ·  decimals for cents  ·  :dB volume, e.g. 19:-10  ·  Enter to apply");
    }
}

// ---------------------------------------------------------------- PartialsView

PartialsView::PartialsView (SeniProcessor& p) : proc (p) { startTimerHz (15); }

void PartialsView::timerCallback()
{
    const int note = proc.getEngine().viewNote();
    const auto pl = proc.getUiPartials();
    const auto prm = proc.currentParams();
    juce::String sig;
    sig << note << "|" << pl.size << "|" << prm.inharmonicity << "|" << prm.widthHz << "|" << prm.quasi << "|" << prm.subOctaves << "|" << prm.subGain << "|" << (int) prm.mode;
    for (int i = 0; i < pl.size; ++i) sig << "|" << pl.items[(size_t) i].ratio << ":" << pl.items[(size_t) i].gainDb;
    if (sig != signature) { signature = sig; repaint(); }
}

void PartialsView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const int noteRaw = proc.getEngine().viewNote();
    const int note = noteRaw < 0 ? 57 : noteRaw;
    const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
    const auto pl = proc.getUiPartials();
    const auto prm = proc.currentParams();

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f).withTrimmedBottom (12.0f);
    const float midY = plot.getCentreY();
    const double lo = std::log (20.0), hi = std::log (20000.0);
    auto xOf = [&] (double f) { return plot.getX() + plot.getWidth() * (float) ((std::log (juce::jlimit (20.0, 20000.0, f)) - lo) / (hi - lo)); };

    // griglia delle frequenze
    g.setFont (juce::FontOptions (10.5f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xOf (f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (hz (f), juce::Rectangle<float> (x - 30.0f, plot.getBottom(), 60.0f, 12.0f), juce::Justification::centred);
    }
    g.setColour (errorColour.withAlpha (0.6f));
    g.drawVerticalLine ((int) xOf (seni::maxFreqHz), plot.getY(), plot.getBottom());
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawHorizontalLine ((int) midY, plot.getX(), plot.getRight());

    double sum = 0.0;
    for (int i = 0; i < pl.size; ++i) sum += std::pow (10.0, pl.items[(size_t) i].gainDb / 20.0);
    const double norm = 1.0 / std::max (1.0, sum);
    const float halfH = plot.getHeight() * 0.5f - 2.0f;
    auto barH = [&] (double lin) { const double d = 20.0 * std::log10 (std::max (lin, 1e-6)); return (float) juce::jlimit (0.0, 1.0, (d + 60.0) / 60.0) * halfH; };
    auto bar = [&] (double f, double lin, juce::Colour c, bool up)
    {
        if (f >= seni::maxFreqHz) c = c.withAlpha (0.25f);
        const float x = xOf (f), h = barH (lin);
        g.setColour (c);
        if (up) g.fillRect (juce::Rectangle<float> (x - 1.5f, midY - h, 3.0f, h));
        else    g.fillRect (juce::Rectangle<float> (x - 1.5f, midY, 3.0f, h));
    };

    const double half = 0.5 * prm.widthHz;
    for (int i = 0; i < pl.size; ++i)
    {
        const auto& pt = pl.items[(size_t) i];
        const double r = seni::stretchedRatio (pt.ratio, prm.inharmonicity);
        const double lin = std::pow (10.0, pt.gainDb / 20.0) * norm;
        const double f = f0 * r, sign = (i % 2 == 0) ? 1.0 : -1.0;
        bar (f - half * sign, lin, sineCol, true);
        bar (f + half * sign, lin, sineCol, false);
        double h2 = 0, h3 = 0;
        seni::quasiLevels (f, prm.quasi, h2, h3);
        if (h2 > 0) { bar (2 * f, lin * h2, quasiCol, true); bar (2 * f, lin * h2, quasiCol, false); }
        if (h3 > 0) { bar (3 * f, lin * h3, quasiCol, true); bar (3 * f, lin * h3, quasiCol, false); }
    }
    if (prm.subOctaves > 0)
    {
        const double f = f0 * std::ldexp (1.0, -prm.subOctaves);
        bar (f, prm.subGain * norm, subCol, true);
        bar (f, prm.subGain * norm, subCol, false);
    }

    juce::String caption = (noteRaw < 0 ? u8 ("example note ") : u8 ("last note ")) + noteName (note) + " (" + hz (f0) + u8 (")  ·  top left, bottom right");
    if (prm.widthHz > 0.0) caption << u8 ("  ·  detuned by ±") << juce::String (half, 2) << " Hz";
    caption << u8 ("  ·  blue sines, violet almost pure, green sub, red 16 kHz limit");
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PulseView

PulseView::PulseView (SeniProcessor& p) : proc (p) { startTimerHz (30); }

void PulseView::timerCallback()
{
    const int step = proc.getEngine().viewTimeStep(), acc = proc.getEngine().viewAccentStep();
    const auto t = proc.getUiTimes(); const auto a = proc.getUiAccents();
    juce::String sig; const auto cp = proc.currentParams();
    sig << t.size << "|" << a.size << "|" << cp.pulseDepthDb << "|" << (int) cp.run;
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < a.size; ++i) sig << (int) a.steps[(size_t) i];
    if (step != lastStep || acc != lastAccent || sig != signature) { lastStep = step; lastAccent = acc; signature = sig; repaint(); }
}

void PulseView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto t = proc.getUiTimes(); const auto a = proc.getUiAccents();
    const double depth = proc.currentParams().pulseDepthDb;
    if (t.size <= 0) return;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f);
    const double total = seni::timesSum16 (t);
    double acc = 0.0;
    for (int i = 0; i < t.size; ++i)
    {
        const auto& s = t.steps[(size_t) i];
        const float x0 = plot.getX() + plot.getWidth() * (float) (acc / total);
        const float x1 = plot.getX() + plot.getWidth() * (float) ((acc + s.len16) / total);
        acc += s.len16;
        auto cell = juce::Rectangle<float> (x0, plot.getY(), x1 - x0, plot.getHeight()).reduced (1.5f, 0.0f);
        float level = 1.0f;
        if (s.rest) level = 0.0f;
        else if (a.size > 0 && depth > 0.0)
        {
            const auto ac = a.steps[(size_t) (i % a.size)];
            level = ac == seni::Accent::strong ? 1.0f : (ac == seni::Accent::weak ? 0.33f : 0.66f);
        }
        if (s.rest)
        {
            g.setColour (dimText.withAlpha (0.4f));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
        }
        else
        {
            g.setColour (sineCol.withAlpha (0.85f));
            g.fillRoundedRectangle (cell.withTrimmedTop (cell.getHeight() * (1.0f - (0.15f + 0.85f * level))), 3.0f);
        }
        if (i == lastStep)
        {
            g.setColour (accent);
            g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f);
        }
    }
    juce::String caption = u8 ("pulse: cycle of ") + juce::String::fromUTF8 (seni::formatSixteenths (total).c_str()) + "/16 in "
                         + juce::String (t.size) + (t.size == 1 ? u8 (" step") : u8 (" steps"))
                         + u8 (", accents ") + juce::String (a.size) + u8 (" repeating on their own");
    if (depth <= 0.0) caption << u8 ("  ·  off (depth 0 dB)");
    else caption << u8 ("  ·  depth ") << juce::String (depth, 1) << " dB";
    if (lastStep < 0)
        caption << (proc.currentParams().run ? u8 ("  ·  waiting for the first audio block") : u8 ("  ·  stopped (Start off)"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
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

// ---------------------------------------------------------------- SeniEditor

SeniEditor::SeniEditor (SeniProcessor& p)
    : AudioProcessorEditor (&p), proc (p), partialsView (p), pulseView (p)
{
    setupCombo (mode, "mode", "Sines by");
    setupSlider (inharm, "inharm", u8 ("Inharmonicity"));
    setupSlider (width, "width", "Width (L/R)");
    setupSlider (quasi, "quasi", "Almost pure");
    setupSlider (click, "click", "Attack click");
    setupSlider (attack, "attack", "Attack");
    setupSlider (decay, "decay", "Decay");
    setupSlider (sustain, "sustain", "Sustain");
    setupSlider (release, "release", "Release");
    setupSlider (tilt, "tilt", "Short highs");
    setupCombo (sub, "sub", "Sub");
    setupSlider (subLevel, "subLevel", "Sub level");
    setupSlider (vel, "vel", "Velocity");
    setupCombo (voice, "voice", "Voices");
    setupSlider (glide, "glide", "Portamento (mono)");
    setupSlider (level, "level", "Volume");
    setupSlider (depth, "depth", u8 ("Depth"));
    setupSlider (fall, "fall", "Drop in step");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (partialsRow, "Sines of the note", partialsReminder (proc.currentMode()));
    setupRow (timesRow, "Pulse times", u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet  ·  s silent step"));
    setupRow (accentsRow, "Accents", u8 ("> strong  ·  . weak  ·  - normal  ·  they repeat on their own"));

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    for (int i = 0; i < SeniProcessor::numMenuPresets(); ++i) presetBox.addItem (SeniProcessor::menuPresetName (i), i + 1);
    presetBox.setSelectedId (proc.currentMenuPreset() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0) proc.applyMenuPreset (presetBox.getSelectedId() - 1);
        reloadTexts();
    };
    addAndMakeVisible (presetBox);

    addAndMakeVisible (partialsView);
    addAndMakeVisible (pulseView);
    setSize (780, editorH);
    reloadTexts();
    startTimerHz (10);
}

SeniEditor::~SeniEditor() = default;

void SeniEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void SeniEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void SeniEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
{
    r.label.setText (label, juce::dontSendNotification);
    r.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (r.label);
    r.editor.setColour (juce::TextEditor::backgroundColourId, panel);
    r.editor.setColour (juce::TextEditor::textColourId, textColour);
    r.editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    r.editor.setFont (juce::FontOptions (16.0f));
    r.editor.onReturnKey = [this, &r] { applyRow (r); };
    r.editor.onFocusLost = [this, &r] { applyRow (r); };
    r.editor.onTextChange = [this] { translateAll(); };
    addAndMakeVisible (r.editor);
    r.reminder.setText (reminder, juce::dontSendNotification);
    r.reminder.setColour (juce::Label::textColourId, dimText);
    r.reminder.setFont (juce::FontOptions (12.0f));
    r.reminder.setBorderSize ({ 0, 2, 0, 2 });
    r.reminder.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (r.reminder);
    addAndMakeVisible (r.translation);
}

void SeniEditor::applyRow (TextRow& r)
{
    bool ok = false;
    if (&r == &partialsRow) ok = proc.setPartialsText (r.editor.getText());
    else if (&r == &timesRow) ok = proc.setTimesText (r.editor.getText());
    else ok = proc.setAccentsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void SeniEditor::reloadTexts()
{
    partialsRow.editor.setText (proc.getPartialsText(), false);
    timesRow.editor.setText (proc.getTimesText(), false);
    accentsRow.editor.setText (proc.getAccentsText(), false);
    for (auto* r : { &partialsRow, &timesRow, &accentsRow }) r->editor.applyColourToAllText (textColour);
    presetBox.setSelectedId (proc.currentMenuPreset() + 1, juce::dontSendNotification);
    seenLines = proc.linesVersion();
    translateAll();
}

void SeniEditor::translateAll()
{
    const auto m = proc.currentMode();
    auto t = seni::describePartials (partialsRow.editor.getText().toStdString(), m);
    if (t.empty()) t.push_back ({ "", false, "empty row: write at least one sine, for example 1" });
    partialsRow.translation.setTokens (std::move (t));
    auto tt = seni::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        seni::TimeLine tl;
        if (seni::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + seni::formatSixteenths (seni::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));
    auto ta = seni::describeAccents (accentsRow.editor.getText().toStdString());
    if (ta.empty()) ta.push_back ({ "", false, "empty row: write at least one accent, for example >" });
    accentsRow.translation.setTokens (std::move (ta));
    partialsRow.reminder.setText (partialsReminder (m), juce::dontSendNotification);
    seenMode = (int) m;
}

void SeniEditor::timerCallback()
{
    if (proc.linesVersion() != seenLines) reloadTexts();
    else if ((int) proc.currentMode() != seenMode)
        translateAll();   // la riga si rilegge nel modo nuovo (i due modi sono gia' pronti)
}

void SeniEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Sines", 16, 10, 80, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " SENI_VERSION_LABEL " · built " SENI_BUILD_DATE), 76, 16, 240, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("sines",       16, yPartials + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("timbre",     16, yR1 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("envelope",  16, yR2 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("sub",        16, yR3 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("voices",       16, yR4 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("pulse", 16, yPulse + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("start",      16, yP2 + labelH + 5, 80, 16, juce::Justification::centredLeft);
}

void SeniEditor::resized()
{
    const int left = 100, right = getWidth() - 16, gap = 12;
    const int colW = (right - left - 3 * gap) / 4;
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        const int x = left + col * (colW + gap);
        const int w = colW * span + gap * (span - 1);
        label.setBounds (x, y, w, labelH);
        control.setBounds (x, y + labelH, w, controlH);
    };
    auto colX = [&] (int col) { return left + col * (colW + gap); };
    auto spanW = [&] (int span) { return colW * span + gap * (span - 1); };

    presetLabel.setBounds (right - 260, 12, 60, 24);
    presetBox.setBounds (right - 196, 12, 196, 24);

    place (mode.label, mode.box, 0, yPartials);
    place (partialsRow.label, partialsRow.editor, 1, yPartials, 3);
    partialsRow.reminder.setBounds (left, yPartials + labelH + controlH + 2, right - left, 15);
    partialsRow.translation.setBounds (left + 2, yPartials + labelH + controlH + 18, right - left - 2, 36);

    place (inharm.label, inharm.slider, 0, yR1);   place (width.label, width.slider, 1, yR1);
    place (quasi.label, quasi.slider, 2, yR1);     place (click.label, click.slider, 3, yR1);
    place (attack.label, attack.slider, 0, yR2);   place (decay.label, decay.slider, 1, yR2);
    place (sustain.label, sustain.slider, 2, yR2); place (release.label, release.slider, 3, yR2);
    place (sub.label, sub.box, 0, yR3);            place (subLevel.label, subLevel.slider, 1, yR3);
    place (tilt.label, tilt.slider, 2, yR3);       place (vel.label, vel.slider, 3, yR3);
    place (voice.label, voice.box, 0, yR4);        place (glide.label, glide.slider, 1, yR4);
    place (level.label, level.slider, 3, yR4);

    partialsView.setBounds (16, yPView, getWidth() - 32, pViewH);

    place (timesRow.label, timesRow.editor, 0, yPulse, 2);
    place (accentsRow.label, accentsRow.editor, 2, yPulse, 2);
    timesRow.reminder.setBounds (colX (0), yPulse + labelH + controlH + 2, spanW (2), 15);
    accentsRow.reminder.setBounds (colX (2), yPulse + labelH + controlH + 2, spanW (2), 15);
    timesRow.translation.setBounds (colX (0) + 2, yPulse + labelH + controlH + 18, spanW (2) - 2, 40);
    accentsRow.translation.setBounds (colX (2) + 2, yPulse + labelH + controlH + 18, spanW (2) - 2, 40);

    place (depth.label, depth.slider, 0, yP1);     place (fall.label, fall.slider, 1, yP1);
    place (run.label, run.box, 0, yP2);            place (startQuant.label, startQuant.box, 1, yP2);
    place (reference.label, reference.box, 2, yP2);

    pulseView.setBounds (16, yPulseView, getWidth() - 32, pulseViewH);
}
