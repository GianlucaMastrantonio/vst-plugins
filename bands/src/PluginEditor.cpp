#include "PluginEditor.h"

#ifndef BANDE_BUILD_DATE
 #define BANDE_BUILD_DATE ""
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

    constexpr int labelH = 18, controlH = 26;
    constexpr int yA = 48, yB = 104;
    constexpr int yView = 158, viewH = 132;
    constexpr int yHead = yView + viewH + 10, headH = 18;
    constexpr int yRows = yHead + headH + 2, rowH = 21;
    constexpr int yRem = yRows + bande::maxBands * rowH + 8, remH = 34;
    constexpr int yTr = yRem + remH + 2, trH = 46;
    constexpr int editorW = 1120, editorH = yTr + trH + 10;

    // colonne della tabella
    constexpr int xNum = 16, wNum = 120;
    constexpr int xTimes = xNum + wNum + 4, wTimes = 290;
    constexpr int xSum = xTimes + wTimes + 4, wSum = 56;
    constexpr int xAtt = xSum + wSum + 4, wAtt = 56;
    constexpr int xRel = xAtt + wAtt + 4, wRel = 62;
    constexpr int xVol = xRel + wRel + 4, wVol = 60;
    constexpr int xLane = xVol + wVol + 10;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }

    juce::String hzShort (double f)
    {
        if (f >= 1000.0) return comma (f / 1000.0, f >= 10000.0 ? 1 : 2) + "k";
        return juce::String (juce::roundToInt (f));
    }
    juce::String hzText (double f)
    {
        if (f >= 1000.0) return comma (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (f)) + " Hz";
    }

    juce::Colour bandColour (int k, int B)
    {
        const float t = B > 1 ? (float) k / (float) (B - 1) : 0.0f;
        return juce::Colour::fromHSV (0.60f - 0.52f * t, 0.55f, 0.88f, 1.0f);
    }

    const char* reminders[5] = {
        "Times: numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  s rest, the band does not open, e.g. 4s  ·  "
        "every step that is not a rest opens the band  ·  empty row: band always open  ·  each row repeats on its own",
        "Attack in milliseconds, from 0.5 to 2000: the time the band takes to open fully on each hit (cosine curve)",
        "Release in milliseconds, from 1 to 10000: after the attack the band closes again and reaches −60 dB at the end of the release",
        "Band volume in dB, from −60 to +12, or mute  ·  applies both open and closed",
        "Manual frequencies: the band centres in Hz, in ascending order, as many as the bands  ·  1.5k = 1500 Hz  ·  "
        "at least a semitone between neighbours  ·  the edges sit halfway (geometric mean)" };
}

// ---------------------------------------------------------------- BandView

BandView::BandView (BandeEditor& e) : ed (e) { startTimerHz (30); }

void BandView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = ed.proc.getEngine();
    const auto prm = ed.proc.currentParams();
    const double sr = ed.proc.sampleRateForView();
    const auto l = ed.currentLayout();
    const int B = l.bands;
    const double fLo = 20.0, fHi = std::min (20000.0, 0.5 * sr);

    auto plot = area.reduced (14.0f, 6.0f).withTrimmedTop (18.0f).withTrimmedBottom (14.0f);
    auto xOf = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };

    g.setFont (juce::FontOptions (10.5f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
    {
        if (f > fHi) continue;
        const float x = xOf (f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (f >= 1000.0 ? juce::String (juce::roundToInt (f / 1000.0)) + "k" : juce::String (juce::roundToInt (f)),
                    juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred);
    }

    // livello in dB -> altezza: 0 dB all'80 %, -48 dB a zero, +12 dB in cima
    auto levelOf = [] (double gain) { return gain <= 0.0 ? 0.0 : juce::jlimit (0.0, 1.0, (juce::Decibels::gainToDecibels (gain, -100.0) + 48.0) / 60.0); };
    const int NP = 220;
    for (int k = 0; k < B; ++k)
    {
        const auto col = bandColour (k, B);
        const double open = eng.viewOpen (k);
        const double rowVol = ed.proc.getUiRows()[(size_t) k].mute ? 0.0 : juce::Decibels::decibelsToGain (ed.proc.getUiRows()[(size_t) k].volDb);
        const double lvOpen = levelOf (rowVol), lvNow = levelOf (open);
        juce::Path outline, fill;
        for (int i = 0; i <= NP; ++i)
        {
            const double f = fLo * std::pow (fHi / fLo, (double) i / NP);
            const double w = bande::bandWeight (l, k, f);
            const float x = xOf (f);
            const float yO = plot.getBottom() - plot.getHeight() * (float) (w * lvOpen);
            const float yN = plot.getBottom() - plot.getHeight() * (float) (w * lvNow);
            if (i == 0) { outline.startNewSubPath (x, yO); fill.startNewSubPath (x, plot.getBottom()); }
            else outline.lineTo (x, yO);
            fill.lineTo (x, yN);
        }
        fill.lineTo (xOf (fHi), plot.getBottom());
        fill.closeSubPath();
        g.setColour (col.withAlpha (0.55f));
        g.fillPath (fill);
        g.setColour (col.withAlpha (0.45f));
        g.strokePath (outline, juce::PathStrokeType (1.0f));
        const double c = juce::jlimit (fLo * 1.2, fHi / 1.2, l.center[(size_t) k]);
        g.setColour (textColour.withAlpha (0.8f));
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (juce::String (k + 1), juce::Rectangle<float> (xOf (c) - 10.0f, plot.getY() - 2.0f, 20.0f, 12.0f), juce::Justification::centred);
    }
    // bordi
    for (int j = 1; j < B; ++j)
    {
        const double e = l.edge[(size_t) j];
        if (e <= fLo || e >= fHi) continue;
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawVerticalLine ((int) xOf (e), plot.getY() + 10.0f, plot.getBottom());
    }
    const float y0 = plot.getBottom() - plot.getHeight() * 0.8f;
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine ((int) y0, plot.getX(), plot.getRight());

    juce::String caption;
    caption << B << u8 (" bands ");
    if (l.manual) caption << u8 ("with manual frequencies");
    else
    {
        caption << u8 ("uniform in octaves from ") << hzText (l.edge[0]) << " to " << hzText (l.edge[(size_t) B]);
        if (prm.manual) caption << u8 ("  (manual frequencies not valid: uniform)");
    }
    caption << u8 ("  ·  solid colour: current opening  ·  line: open band  ·  latency ")
            << comma (1000.0 * bande::fftSizeFor (sr) / sr, 1) << " ms";
    if (! eng.viewRunning()) caption << (prm.run ? u8 ("  ·  waiting for start") : u8 ("  ·  Start off, dry sound"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- LaneView

void LaneView::paint (juce::Graphics& g)
{
    const auto& eng = ed.proc.getEngine();
    const auto rows = ed.proc.getUiRows();
    const int B = ed.activeBands();
    const bool on = eng.viewRunning();
    const double q = eng.viewQ();
    const double base = eng.viewOrigin();
    const double span = 8.0;   // due battute da 4/4
    const double w0 = base + std::floor ((q - base) / span) * span;
    const float W = (float) getWidth();
    auto xOf = [&] (double t) { return W * (float) ((t - w0) / span); };

    for (int k = 0; k < bande::maxBands; ++k)
    {
        const float y = (float) (k * rowHeight) + 1.0f, h = (float) rowHeight - 3.0f;
        const bool active = k < B;
        const float alpha = active ? (on ? 1.0f : 0.5f) : 0.22f;
        g.setColour (panel);
        g.fillRoundedRectangle (0.0f, y, W, h, 3.0f);
        for (int b = 1; b < 32; ++b)
        {
            const float x = W * (float) b / 32.0f;
            g.setColour (juce::Colours::white.withAlpha (b % 16 == 0 ? 0.20f : b % 4 == 0 ? 0.09f : 0.03f));
            g.drawVerticalLine ((int) x, y, y + h);
        }
        const auto col = bandColour (std::min (k, B - 1), B);
        const auto& tl = rows[(size_t) k].times;
        if (tl.size == 0)
        {
            g.setColour (col.withAlpha (0.25f * alpha));
            g.fillRoundedRectangle (1.0f, y + 2.0f, W - 2.0f, h - 4.0f, 2.0f);
            g.setColour (textColour.withAlpha (0.6f * alpha));
            g.setFont (juce::FontOptions (10.5f));
            g.drawText (u8 ("always open"), juce::Rectangle<float> (0.0f, y, W, h), juce::Justification::centred);
            continue;
        }
        const double cycle = bande::timesSum16 (tl) / 4.0;
        double t = base + std::floor ((w0 - base) / cycle) * cycle;
        int i = 0, guard = 0;
        while (t < w0 + span && guard++ < 2048)
        {
            const auto& s = tl.steps[(size_t) i];
            const double len = s.len16 / 4.0;
            if (t + len > w0)
            {
                const float x0 = std::max (0.0f, xOf (t)), x1 = std::min (W, xOf (t + len));
                auto cell = juce::Rectangle<float> (x0, y + 2.0f, std::max (1.0f, x1 - x0), h - 4.0f).reduced (0.5f, 0.0f);
                const bool now = on && active && q >= t && q < t + len;
                if (s.rest)
                {
                    g.setColour (col.withAlpha (0.25f * alpha));
                    g.drawRoundedRectangle (cell, 2.0f, 1.0f);
                }
                else
                {
                    g.setColour (col.withAlpha (0.55f * alpha));
                    g.fillRoundedRectangle (cell, 2.0f);
                    if (t >= w0) { g.setColour (col.brighter (0.4f).withAlpha (alpha)); g.fillRect (cell.withWidth (std::min (2.0f, cell.getWidth()))); }
                }
                if (now) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (0.5f, 1.0f), 2.0f, 1.6f); }
            }
            t += len;
            i = (i + 1) % tl.size;
        }
    }
    if (on)
    {
        const float x = xOf (q);
        g.setColour (accent.withAlpha (0.8f));
        g.drawVerticalLine ((int) x, 0.0f, (float) getHeight());
    }
}

// ---------------------------------------------------------------- TokenLine

void TokenLine::paint (juce::Graphics& g)
{
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    const juce::FontOptions font (12.5f);
    const juce::FontOptions bold = juce::FontOptions (12.5f).withStyle ("Bold");
    a.append (title + "  ", juce::Font (bold), accent);
    if (tokens.empty()) a.append (u8 ("(empty)"), juce::Font (font), dimText);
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

// ---------------------------------------------------------------- CellEditor

void CellEditor::focusGained (FocusChangeType t)
{
    juce::TextEditor::focusGained (t);
    ed.selectCell (row, col);
}

// ---------------------------------------------------------------- BandeEditor

BandeEditor::BandeEditor (BandeProcessor& p)
    : AudioProcessorEditor (&p), proc (p), bandView (*this), lanes (*this, rowH)
{
    setupCombo (bands, "bands", "Bands");
    setupCombo (dist, "dist", "Distribution");
    setupSlider (fmin, "fmin", "Min frequency");
    setupSlider (fmax, "fmax", "Max frequency");
    setupSlider (depth, "depth", u8 ("Depth"));
    setupSlider (mix, "mix", "Mix");
    setupSlider (out, "out", "Volume");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    const char* heads[7] = { "band (Hz)", "times", "cycle", "attack", "release", "volume", "pattern, two bars" };
    for (int i = 0; i < 7; ++i)
    {
        headers[(size_t) i].setText (u8 (heads[i]), juce::dontSendNotification);
        headers[(size_t) i].setColour (juce::Label::textColourId, dimText);
        headers[(size_t) i].setFont (juce::FontOptions (12.0f));
        headers[(size_t) i].setBorderSize ({ 0, 2, 0, 2 });
        addAndMakeVisible (headers[(size_t) i]);
    }
    for (int k = 0; k < bande::maxBands; ++k)
    {
        for (auto* lab : { &rowLabels[(size_t) k], &sumLabels[(size_t) k] })
        {
            lab->setFont (juce::FontOptions (12.0f));
            lab->setColour (juce::Label::textColourId, textColour);
            lab->setBorderSize ({ 0, 3, 0, 3 });
            lab->setMinimumHorizontalScale (0.8f);
            addAndMakeVisible (*lab);
        }
        for (int c = 0; c < 4; ++c)
        {
            cells.push_back (std::make_unique<CellEditor> (*this, k, c));
            setupCell (*cells.back());
        }
    }
    cells.push_back (std::make_unique<CellEditor> (*this, 0, 4));
    setupCell (*cells.back());
    freqsLabel.setText (u8 ("Manual frequencies (band centres)"), juce::dontSendNotification);
    freqsLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (freqsLabel);

    reminder.setColour (juce::Label::textColourId, dimText);
    reminder.setFont (juce::FontOptions (12.0f));
    reminder.setBorderSize ({ 0, 2, 0, 2 });
    reminder.setJustificationType (juce::Justification::topLeft);
    reminder.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (reminder);
    extraNote.setColour (juce::Label::textColourId, dimText);
    extraNote.setFont (juce::FontOptions (11.5f));
    extraNote.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (extraNote);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    bande::fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.3)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    addAndMakeVisible (translation);
    addAndMakeVisible (bandView);
    addAndMakeVisible (lanes);

    setSize (editorW, editorH);
    reloadTexts();
    selectCell (0, 0);
    timerCallback();
    startTimerHz (10);
}

BandeEditor::~BandeEditor() = default;

void BandeEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void BandeEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void BandeEditor::setupCell (CellEditor& c)
{
    c.setColour (juce::TextEditor::backgroundColourId, panel);
    c.setColour (juce::TextEditor::textColourId, textColour);
    c.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    c.setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.7f));
    c.setFont (juce::FontOptions (c.col == 0 || c.col == 4 ? 14.0f : 13.0f));
    c.setIndents (4, 2);
    c.onReturnKey = [this, &c] { applyCell (c); };
    c.onFocusLost = [this, &c] { applyCell (c); };
    c.onTextChange = [this] { translate(); };
    addAndMakeVisible (c);
}

CellEditor* BandeEditor::cellFor (int row, int col)
{
    if (col == 4) return cells.back().get();
    return cells[(size_t) (row * 4 + col)].get();
}

void BandeEditor::applyCell (CellEditor& c)
{
    const bool ok = c.col == 4 ? proc.setCentersText (c.getText()) : proc.setCellText (c.row, (Cell) c.col, c.getText());
    c.applyColourToAllText (ok ? textColour : errorColour);
    refreshRowLabels();
    translate();
}

void BandeEditor::reloadTexts()
{
    for (auto& c : cells)
    {
        c->setText (c->col == 4 ? proc.getCentersText() : proc.getCellText (c->row, (Cell) c->col), false);
        c->applyColourToAllText (textColour);
    }
    seenTexts = proc.textsVersion();
    refreshRowLabels();
    translate();
}

bande::Layout BandeEditor::currentLayout() const
{
    const auto p = proc.currentParams();
    const double sr = proc.sampleRateForView();
    const auto c = proc.getUiCenters();
    return bande::computeLayout (p.bands, p.fmin, p.fmax, p.manual ? &c : nullptr, sr, bande::fftSizeFor (sr));
}

void BandeEditor::refreshRowLabels()
{
    const auto l = currentLayout();
    const auto rows = proc.getUiRows();
    for (int k = 0; k < bande::maxBands; ++k)
    {
        const bool active = k < l.bands;
        juce::String r;
        if (! active) r = juce::String (k + 1) + u8 ("   only with 16");
        else if (k == 0) r = "1   up to " + hzShort (l.edge[1]);
        else if (k == l.bands - 1) r = juce::String (k + 1) + u8 ("   from ") + hzShort (l.edge[(size_t) k]);
        else r = juce::String (k + 1) + "   " + hzShort (l.edge[(size_t) k]) + u8 ("–") + hzShort (l.edge[(size_t) k + 1]);
        rowLabels[(size_t) k].setText (r, juce::dontSendNotification);
        const auto& tl = rows[(size_t) k].times;
        sumLabels[(size_t) k].setText (tl.size == 0 ? u8 ("always") : u8 (bande::formatSixteenths (bande::timesSum16 (tl))) + "/16",
                                       juce::dontSendNotification);
        const float a = active ? 1.0f : 0.45f;
        rowLabels[(size_t) k].setColour (juce::Label::textColourId, (active ? bandColour (k, l.bands).brighter (0.3f) : dimText).withAlpha (a));
        sumLabels[(size_t) k].setColour (juce::Label::textColourId, textColour.withAlpha (0.8f * a));
        for (int c = 0; c < 4; ++c) cellFor (k, c)->setAlpha (active ? 1.0f : 0.55f);
    }
}

void BandeEditor::selectCell (int row, int col)
{
    selRow = row;
    selCol = col;
    reminder.setText (u8 (reminders[juce::jlimit (0, 4, col)]), juce::dontSendNotification);
    translate();
}

void BandeEditor::translate()
{
    auto* c = cellFor (selRow, selCol);
    if (c == nullptr) return;
    const std::string text = c->getText().toStdString();
    std::vector<bande::TokenInfo> t;
    juce::String head;
    if (selCol == 0)
    {
        head = "Band " + juce::String (selRow + 1) + ", times:";
        t = bande::describeTimes (text);
        bande::TimeLine tl;
        if (t.empty()) t.push_back ({ "", true, "empty row: the band stays always open" });
        else if (bande::parseTimes (text, tl))
        {
            const int n = bande::nonRestCount (tl);
            t.push_back ({ "", true, "cycle " + bande::formatSixteenths (bande::timesSum16 (tl)) + "/16, "
                                     + (n == 0 ? std::string ("no openings: the band stays closed")
                                               : std::to_string (n) + (n == 1 ? " opening" : " openings")) });
        }
        else t.push_back ({ "", false, "the row does not apply while there is an error: the previous one stays" });
    }
    else if (selCol == 4)
    {
        const int B = proc.currentParams().bands;
        head = u8 ("Manual frequencies:");
        t = bande::describeCenters (text, proc.sampleRateForView());
        std::vector<double> v;
        std::string why;
        if (! bande::parseCenters (text, B, proc.sampleRateForView(), v, why))
            t.push_back ({ "", false, why + (proc.currentParams().manual ? ": the uniform distribution is used" : "") });
        else if (! proc.currentParams().manual)
            t.push_back ({ "", true, "they apply with Distribution manual" });
    }
    else
    {
        static const char* names[] = { "", "attack", "release", "volume" };
        head = "Band " + juce::String (selRow + 1) + ", " + names[selCol] + ":";
        std::string why;
        bande::TokenInfo info { text, false, {} };
        if (selCol == 3)
        {
            double db = 0.0; bool mute = false;
            if (bande::parseVolume (text, db, mute, why))
            {
                info.ok = true;
                info.what = mute ? std::string ("mute, the band is silent") : (db > 0 ? "+" : "") + bande::formatNumber (db, 1) + " dB";
                if (! why.empty()) info.what += " (" + why + ")";
            }
            else info.what = why;
        }
        else
        {
            double ms = 0.0;
            const bool ok = selCol == 1 ? bande::parseAttack (text, ms, why) : bande::parseRelease (text, ms, why);
            if (ok)
            {
                info.ok = true;
                info.what = bande::formatNumber (ms, 1) + " ms" + (why.empty() ? std::string() : " (" + why + ")");
            }
            else info.what = why;
        }
        t.push_back (info);
    }
    translation.setTokens (head, std::move (t));
}

void BandeEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    }
    const auto p = proc.currentParams();
    juce::String sig;
    sig << p.bands << (int) p.manual << p.fmin << p.fmax << proc.sampleRateForView();
    if (sig != seenSig)
    {
        seenSig = sig;
        refreshRowLabels();
        const bool manual = p.manual;
        cells.back()->setAlpha (manual ? 1.0f : 0.5f);
        fmin.slider.setAlpha (manual ? 0.45f : 1.0f);
        fmax.slider.setAlpha (manual ? 0.45f : 1.0f);
        extraNote.setText (p.bands == 8 ? u8 ("with 8 bands rows 1 to 8 apply") : u8 ("16 bands: all rows"), juce::dontSendNotification);
        translate();
    }
}

void BandeEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Bands", 16, 10, 80, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " BANDE_VERSION_LABEL " · built " BANDE_BUILD_DATE), 88, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("the sound split into narrow bands, each band with its own rhythm"), getWidth() - 456, 16, 440, 20,
                juce::Justification::centredRight);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("bands", 16, yA + labelH + 5, 70, 16, juce::Justification::centredLeft);
    g.drawText ("start", 16, yB + labelH + 5, 70, 16, juce::Justification::centredLeft);
}

void BandeEditor::resized()
{
    const int left = 88, right = getWidth() - 16, gap = 10;
    const int colW = (right - left - 6 * gap) / 7;
    auto colX = [&] (int col) { return left + col * (colW + gap); };
    auto spanW = [&] (int span) { return colW * span + gap * (span - 1); };
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        label.setBounds (colX (col), y, spanW (span), labelH);
        control.setBounds (colX (col), y + labelH, spanW (span), controlH);
    };

    place (bands.label, bands.box, 0, yA);
    place (dist.label, dist.box, 1, yA);
    place (fmin.label, fmin.slider, 2, yA);
    place (fmax.label, fmax.slider, 3, yA);
    place (depth.label, depth.slider, 4, yA);
    place (mix.label, mix.slider, 5, yA);
    place (out.label, out.slider, 6, yA);

    place (run.label, run.box, 0, yB);
    place (startQuant.label, startQuant.box, 1, yB);
    place (reference.label, reference.box, 2, yB);
    place (freqsLabel, *cells.back(), 3, yB, 4);

    bandView.setBounds (16, yView, getWidth() - 32, viewH);

    const int xs[7] = { xNum, xTimes, xSum, xAtt, xRel, xVol, xLane };
    const int ws[7] = { wNum, wTimes, wSum, wAtt, wRel, wVol, getWidth() - 16 - xLane };
    for (int i = 0; i < 7; ++i) headers[(size_t) i].setBounds (xs[i], yHead, ws[i], headH);
    extraNote.setBounds (getWidth() - 16 - 300, yHead, 300, headH);
    for (int k = 0; k < bande::maxBands; ++k)
    {
        const int y = yRows + k * rowH;
        rowLabels[(size_t) k].setBounds (xNum, y, wNum, rowH - 2);
        cellFor (k, 0)->setBounds (xTimes, y, wTimes, rowH - 2);
        sumLabels[(size_t) k].setBounds (xSum, y, wSum, rowH - 2);
        cellFor (k, 1)->setBounds (xAtt, y, wAtt, rowH - 2);
        cellFor (k, 2)->setBounds (xRel, y, wRel, rowH - 2);
        cellFor (k, 3)->setBounds (xVol, y, wVol, rowH - 2);
    }
    lanes.setBounds (xLane, yRows, getWidth() - 16 - xLane, bande::maxBands * rowH);
    reminder.setBounds (16, yRem, getWidth() - 32, remH);
    translation.setBounds (18, yTr, getWidth() - 36, trH);

    presetLabel.setBounds (330, 12, 60, 24);
    presetBox.setBounds (396, 12, 250, 24);
}
