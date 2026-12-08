#include "PluginEditor.h"

#ifndef DIST_BUILD_DATE
 #define DIST_BUILD_DATE ""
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
    const juce::Colour curveCol    { 0xff5b8fd0 };
    const juce::Colour waveCol     { 0xff3a9e8f };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yType = 50;
    constexpr int yTransfer = 156, transferH = 150;
    constexpr int yOut = yTransfer + transferH + 14;
    constexpr int yTime = yOut + 62;
    constexpr int yLines = yTime + 56;
    constexpr int yPatView = yLines + 106, patViewH = 84;
    constexpr int yFollow = yPatView + patViewH + 16;
    constexpr int yCurve = yFollow + 52, curveH = 130;
    constexpr int editorH = yCurve + curveH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }

    juce::String typeText (dist::Type t)
    {
        switch (t)
        {
            case dist::Type::crossover:
                return u8 ("crossover: below the threshold the sound thins out, like a badly biased transistor power amp  ·  "
                           "more amount, deeper hole  ·  heard on tails and soft passages, almost nothing on loud ones");
            case dist::Type::fold:
                return u8 ("wavefold: the wave that reaches the limit folds back on itself  ·  folds = at most how many times  ·  "
                           "symmetry moves the centre and adds even harmonics");
            case dist::Type::phase:
                return u8 ("phase: a very short delay, up to 2.5 ms, moved by the sound itself  ·  no fixed harmonics, the sound gets dirty  ·  "
                           "low colour = slow smooth movement, high = rough");
            case dist::Type::harmonics: break;
        }
        return u8 ("numbers = harmonics to add (2 octave, 3 fifth above the octave, up to 9)  ·  :dB volume, e.g. 3:-6  ·  "
                   "Enter to apply  ·  on chords combination tones appear too");
    }
}

// ---------------------------------------------------------------- TransferView

TransferView::TransferView (DistorsioniProcessor& p) : proc (p) { startTimerHz (30); }

void TransferView::timerCallback() { repaint(); }

void TransferView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    proc.getEngine().copyScope (wave.data());

    const auto prm = proc.currentParams();
    const bool moving = prm.usePattern || prm.followNote;
    const double amt = moving && proc.getEngine().isRunning() ? proc.getEngine().viewAmount() : prm.amount;
    const auto h = proc.getUiHarmonics();

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    auto curveBox = inner.removeFromLeft (inner.getHeight() * 1.6f);
    inner.removeFromLeft (16.0f);
    auto waveBox = inner;

    // ---- curva
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRect (curveBox);
    g.drawHorizontalLine ((int) curveBox.getCentreY(), curveBox.getX(), curveBox.getRight());
    g.drawVerticalLine ((int) curveBox.getCentreX(), curveBox.getY(), curveBox.getBottom());

    const int N = 240;
    std::vector<double> ys ((size_t) N + 1);
    double xRange = 1.0, yMax = 1.0;
    if (prm.type == dist::Type::crossover) xRange = std::min (1.0, 3.0 * prm.threshold);
    for (int i = 0; i <= N; ++i)
    {
        const double x = xRange * (2.0 * i / N - 1.0);
        double y = x;
        switch (prm.type)
        {
            case dist::Type::harmonics: y = x + dist::harmonicsShape (x, h, amt); break;
            case dist::Type::crossover: y = dist::crossoverShape (x, prm.threshold, amt); break;
            case dist::Type::fold:      y = dist::foldShape (x, prm.folds, prm.symmetry, amt); break;
            case dist::Type::phase:     y = amt * std::tanh (2.0 * x); break;   // ritardo in frazioni di 2,5 ms
        }
        ys[(size_t) i] = y;
        if (prm.type == dist::Type::harmonics) yMax = std::max (yMax, std::abs (y));
    }
    if (prm.type == dist::Type::crossover) yMax = xRange;

    // la diagonale: il suono senza effetto
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    if (prm.type != dist::Type::phase)
        g.drawLine (curveBox.getX(), curveBox.getBottom() - curveBox.getHeight() * 0.5f * (float) (1.0 - xRange / yMax),
                    curveBox.getRight(), curveBox.getY() + curveBox.getHeight() * 0.5f * (float) (1.0 - xRange / yMax), 1.0f);

    juce::Path path;
    for (int i = 0; i <= N; ++i)
    {
        const float px = curveBox.getX() + curveBox.getWidth() * (float) i / N;
        const float py = curveBox.getCentreY() - curveBox.getHeight() * 0.5f * (float) juce::jlimit (-1.0, 1.0, ys[(size_t) i] / yMax);
        if (i == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
    }
    g.setColour (curveCol);
    g.strokePath (path, juce::PathStrokeType (2.0f));

    g.setFont (juce::FontOptions (10.5f));
    g.setColour (dimText.withAlpha (0.8f));
    juce::String axis;
    if (prm.type == dist::Type::phase) axis = u8 ("top delay +2.5 ms, bottom −2.5 ms");
    else if (prm.type == dist::Type::crossover) axis = u8 ("zoomed: up to ") + juce::String (juce::roundToInt (juce::Decibels::gainToDecibels (xRange))).replace ("-", u8 ("−")) + u8 (" dBFS");
    else axis = u8 ("input divided by its level");
    g.drawText (axis, juce::Rectangle<float> (curveBox.getX(), curveBox.getBottom() + 1.0f, curveBox.getWidth(), 12.0f),
                juce::Justification::centred);

    // ---- onda in uscita
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRect (waveBox);
    g.drawHorizontalLine ((int) waveBox.getCentreY(), waveBox.getX(), waveBox.getRight());
    float peak = 0.05f;
    for (auto v : wave) peak = std::max (peak, std::abs (v));
    juce::Path wp;
    const int W = dist::Engine::scopeSize;
    for (int i = 0; i < W; ++i)
    {
        const float px = waveBox.getX() + waveBox.getWidth() * (float) i / (W - 1);
        const float py = waveBox.getCentreY() - waveBox.getHeight() * 0.48f * juce::jlimit (-1.0f, 1.0f, wave[(size_t) i] / peak);
        if (i == 0) wp.startNewSubPath (px, py); else wp.lineTo (px, py);
    }
    g.setColour (waveCol);
    g.strokePath (wp, juce::PathStrokeType (1.3f));
    g.setColour (dimText.withAlpha (0.8f));
    g.drawText (u8 ("output, last ") + juce::String (W) + u8 (" samples (left channel), peak ")
                    + comma (juce::Decibels::gainToDecibels (peak, -100.0f), 1) + " dBFS",
                juce::Rectangle<float> (waveBox.getX(), waveBox.getBottom() + 1.0f, waveBox.getWidth(), 12.0f),
                juce::Justification::centred);

    static const char* names[] = { "harmonics", "crossover", "wavefold", "phase" };
    juce::String caption = u8 ("curve of type ") + names[(int) prm.type] + u8 (" with amount ") + juce::String (juce::roundToInt (amt * 100.0)) + " %";
    if (moving) caption << u8 (" (the current one, moved by pattern or curve)");
    caption << u8 ("  ·  on the right the output wave");
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (DistorsioniProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback()
{
    const int step = proc.getEngine().viewStep(), am = proc.getEngine().viewAmountStep();
    const auto t = proc.getUiTimes(); const auto a = proc.getUiAmounts();
    const auto cp = proc.currentParams();
    juce::String sig;
    sig << t.size << "|" << a.size << "|" << (int) cp.usePattern << (int) cp.run << (int) proc.getEngine().isRunning();
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < a.size; ++i) sig << "|" << a.steps[(size_t) i].value << (a.steps[(size_t) i].glide ? "~" : "");
    if (step != lastStep || am != lastAmount || sig != signature) { lastStep = step; lastAmount = am; signature = sig; repaint(); }
}

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto t = proc.getUiTimes(); const auto a = proc.getUiAmounts();
    const auto cp = proc.currentParams();
    if (t.size <= 0 || a.size <= 0) return;
    lastStep = proc.getEngine().viewStep();
    lastAmount = proc.getEngine().viewAmountStep();
    const float alpha = cp.usePattern ? 1.0f : 0.35f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f);
    auto timesBox = plot.removeFromTop (22.0f);
    plot.removeFromTop (6.0f);
    auto amountsBox = plot;

    // tempi
    const double total = dist::timesSum16 (t);
    double acc = 0.0;
    g.setFont (juce::FontOptions (10.5f));
    for (int i = 0; i < t.size; ++i)
    {
        const auto& s = t.steps[(size_t) i];
        const float x0 = timesBox.getX() + timesBox.getWidth() * (float) (acc / total);
        const float x1 = timesBox.getX() + timesBox.getWidth() * (float) ((acc + s.len16) / total);
        acc += s.len16;
        auto cell = juce::Rectangle<float> (x0, timesBox.getY(), x1 - x0, timesBox.getHeight()).reduced (1.5f, 0.0f);
        if (s.rest) { g.setColour (dimText.withAlpha (0.4f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
        else { g.setColour (sliderCol.withAlpha (alpha)); g.fillRoundedRectangle (cell, 3.0f); }
        g.setColour (textColour.withAlpha (0.8f * alpha));
        g.drawText (u8 (dist::formatSixteenths (s.len16)) + (s.rest ? " s" : ""), cell, juce::Justification::centred);
        if (i == lastStep) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
    }

    // quantita', una colonna per valore (si ripetono per conto loro)
    const float cw = amountsBox.getWidth() / (float) a.size;
    for (int i = 0; i < a.size; ++i)
    {
        const auto& s = a.steps[(size_t) i];
        const double prev = a.steps[(size_t) ((i - 1 + a.size) % a.size)].value;
        auto cell = juce::Rectangle<float> (amountsBox.getX() + cw * i, amountsBox.getY(), cw, amountsBox.getHeight()).reduced (1.5f, 0.0f);
        const float yNow = cell.getBottom() - cell.getHeight() * (float) s.value;
        const float yPrev = cell.getBottom() - cell.getHeight() * (float) (s.glide ? prev : s.value);
        juce::Path p;
        p.startNewSubPath (cell.getX(), cell.getBottom());
        p.lineTo (cell.getX(), std::min (yPrev, cell.getBottom() - 1.0f));
        p.lineTo (cell.getRight(), std::min (yNow, cell.getBottom() - 1.0f));
        p.lineTo (cell.getRight(), cell.getBottom());
        p.closeSubPath();
        g.setColour (curveCol.withAlpha (0.85f * alpha));
        g.fillPath (p);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawRoundedRectangle (cell, 2.0f, 1.0f);
        if (i == lastAmount) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
    }

    juce::String caption = u8 ("times: cycle of ") + u8 (dist::formatSixteenths (total)) + "/16 in " + juce::String (t.size)
                         + (t.size == 1 ? u8 (" step") : u8 (" steps")) + u8 ("  ·  below the amounts, ")
                         + juce::String (a.size) + (a.size == 1 ? u8 (" value") : u8 (" values")) + u8 (" repeating on their own");
    if (! cp.usePattern) caption << u8 ("  ·  off (fixed amount)");
    else if (! proc.getEngine().isRunning()) caption << (cp.run ? u8 ("  ·  waiting for start") : u8 ("  ·  stopped (Start off)"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- CurveEditor

CurveEditor::CurveEditor (DistorsioniProcessor& p) : proc (p)
{
    curve = proc.getUiCurve();
    startTimerHz (30);
}

void CurveEditor::timerCallback()
{
    const double pos = proc.getEngine().viewCurvePos();
    if (std::abs (pos - lastPos) > 1e-4) { lastPos = pos; repaint(); }
}

juce::Rectangle<float> CurveEditor::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 6.0f).withTrimmedTop (18.0f).withTrimmedBottom (14.0f).withTrimmedLeft (30.0f);
}

juce::Point<float> CurveEditor::toScreen (double x, double y) const
{
    const auto r = plotArea();
    return { r.getX() + r.getWidth() * (float) x, r.getBottom() - r.getHeight() * (float) y };
}

int CurveEditor::hitPoint (juce::Point<float> p) const
{
    for (int i = 0; i < curve.size; ++i)
        if (toScreen (curve.x[(size_t) i], curve.y[(size_t) i]).getDistanceFrom (p) < 8.0f) return i;
    return -1;
}

void CurveEditor::commit()
{
    proc.setCurveText (juce::String (dist::curveToString (curve)));
    curve = proc.getUiCurve();
}

void CurveEditor::mouseDown (const juce::MouseEvent& e)
{
    dragIndex = hitPoint (e.position);
    if (dragIndex < 0 && curve.size < dist::maxCurvePoints)
    {
        const auto r = plotArea();
        const double x = juce::jlimit (0.001, 0.999, (double) ((e.position.x - r.getX()) / r.getWidth()));
        const double y = juce::jlimit (0.0, 1.0, (double) ((r.getBottom() - e.position.y) / r.getHeight()));
        int at = 1;
        while (at < curve.size && curve.x[(size_t) at] < x) ++at;
        for (int i = curve.size; i > at; --i) { curve.x[(size_t) i] = curve.x[(size_t) i - 1]; curve.y[(size_t) i] = curve.y[(size_t) i - 1]; }
        curve.x[(size_t) at] = x; curve.y[(size_t) at] = y;
        ++curve.size;
        dragIndex = at;
        commit();
    }
    repaint();
}

void CurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragIndex < 0 || dragIndex >= curve.size) return;
    const auto r = plotArea();
    double x = (e.position.x - r.getX()) / r.getWidth();
    const double y = juce::jlimit (0.0, 1.0, (double) ((r.getBottom() - e.position.y) / r.getHeight()));
    const int i = dragIndex;
    if (i == 0) x = 0.0;
    else if (i == curve.size - 1) x = 1.0;
    else x = juce::jlimit (curve.x[(size_t) i - 1] + 0.001, curve.x[(size_t) i + 1] - 0.001, x);
    curve.x[(size_t) i] = x; curve.y[(size_t) i] = y;
    commit();
    repaint();
}

void CurveEditor::mouseUp (const juce::MouseEvent&) { dragIndex = -1; }

void CurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = hitPoint (e.position);
    if (i <= 0 || i >= curve.size - 1) return;
    for (int k = i; k < curve.size - 1; ++k) { curve.x[(size_t) k] = curve.x[(size_t) k + 1]; curve.y[(size_t) k] = curve.y[(size_t) k + 1]; }
    --curve.size;
    dragIndex = -1;
    commit();
    repaint();
}

void CurveEditor::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto r = plotArea();
    const auto cp = proc.currentParams();
    const float alpha = cp.followNote ? 1.0f : 0.4f;
    lastPos = proc.getEngine().viewCurvePos();

    g.setFont (juce::FontOptions (10.5f));
    for (int k = 0; k <= 4; ++k)
    {
        const float y = r.getBottom() - r.getHeight() * k / 4.0f;
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dimText.withAlpha (0.8f));
        if (k > 0) g.drawText (juce::String (k * 25) + "%", juce::Rectangle<float> (r.getX() - 34.0f, y - 6.0f, 30.0f, 12.0f), juce::Justification::centredRight);
    }
    for (int k = 0; k <= 4; ++k)
    {
        const float x = r.getX() + r.getWidth() * k / 4.0f;
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        const double ms = cp.curveMs * k / 4.0;
        g.setColour (dimText.withAlpha (0.8f));
        const auto txt = (ms >= 100.0 || k == 0 ? juce::String (juce::roundToInt (ms)) : comma (ms, 1)) + " ms";
        if (k == 0)      g.drawText (txt, juce::Rectangle<float> (x, r.getBottom() + 1.0f, 60.0f, 12.0f), juce::Justification::centredLeft);
        else if (k == 4) g.drawText (txt, juce::Rectangle<float> (x - 60.0f, r.getBottom() + 1.0f, 60.0f, 12.0f), juce::Justification::centredRight);
        else             g.drawText (txt, juce::Rectangle<float> (x - 30.0f, r.getBottom() + 1.0f, 60.0f, 12.0f), juce::Justification::centred);
    }

    juce::Path p;
    for (int i = 0; i < curve.size; ++i)
    {
        const auto pt = toScreen (curve.x[(size_t) i], curve.y[(size_t) i]);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setColour (curveCol.withAlpha (alpha));
    g.strokePath (p, juce::PathStrokeType (2.0f));
    for (int i = 0; i < curve.size; ++i)
    {
        const auto pt = toScreen (curve.x[(size_t) i], curve.y[(size_t) i]);
        g.setColour (i == dragIndex ? accent : textColour.withAlpha (alpha));
        g.fillEllipse (pt.x - 4.5f, pt.y - 4.5f, 9.0f, 9.0f);
    }
    if (lastPos >= 0.0)
    {
        const float x = r.getX() + r.getWidth() * (float) lastPos;
        g.setColour (accent.withAlpha (0.8f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    }

    juce::String caption = u8 ("curve restarting at every attack, multiplies the amount  ·  drag the points, click on empty space adds one, double-click removes it");
    if (! cp.followNote) caption << u8 ("  ·  off");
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
        a.append (u8 (t.what), t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- DistorsioniEditor

DistorsioniEditor::DistorsioniEditor (DistorsioniProcessor& p)
    : AudioProcessorEditor (&p), proc (p), transferView (p), patternView (p), curveEditor (p)
{
    setupCombo (type, "type", "Type");
    setupSlider (amount, "amount", u8 ("Amount"));
    setupSlider (threshold, "threshold", "Threshold");
    setupSlider (folds, "folds", "Folds");
    setupSlider (symmetry, "symmetry", "Symmetry");
    setupSlider (colour, "colour", "Colour");
    setupSlider (tone, "tone", "Tone (low-pass)");
    setupSlider (mix, "mix", "Mix");
    setupCombo (comp, "comp", "Volume compensation");
    setupSlider (out, "out", "Volume");
    setupCombo (amountMode, "amountMode", u8 ("Amount over time"));
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");
    setupCombo (follow, "follow", "Follows the note");
    setupSlider (curveMs, "curveMs", "Curve length");
    setupSlider (sens, "sens", u8 ("Attack sensitivity"));

    setupRow (harmonicsRow, "Harmonics", typeText (dist::Type::harmonics));
    setupRow (timesRow, "Times", u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet  ·  s clean step, no effect"));
    setupRow (amountsRow, u8 ("Step amounts"), u8 ("from 0 to 100  ·  ~ after the number: glides into it  ·  they repeat on their own"));

    typeNote.setColour (juce::Label::textColourId, dimText);
    typeNote.setFont (juce::FontOptions (12.0f));
    typeNote.setBorderSize ({ 0, 2, 0, 2 });
    typeNote.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (typeNote);

    resetCurve.setButtonText ("Start curve");
    resetCurve.onClick = [this] { proc.setCurveText ("0:0 0.3:1 1:1"); curveEditor.reload(); };
    addAndMakeVisible (resetCurve);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    distpresets::fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.3)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    addAndMakeVisible (transferView);
    addAndMakeVisible (patternView);
    addAndMakeVisible (curveEditor);
    setSize (820, editorH);
    reloadTexts();
    updateTypeControls();
    startTimerHz (10);
}

DistorsioniEditor::~DistorsioniEditor() = default;

void DistorsioniEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void DistorsioniEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void DistorsioniEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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

void DistorsioniEditor::applyRow (TextRow& r)
{
    bool ok = false;
    if (&r == &harmonicsRow) ok = proc.setHarmonicsText (r.editor.getText());
    else if (&r == &timesRow) ok = proc.setTimesText (r.editor.getText());
    else ok = proc.setAmountsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void DistorsioniEditor::reloadTexts()
{
    harmonicsRow.editor.setText (proc.getHarmonicsText(), false);
    timesRow.editor.setText (proc.getTimesText(), false);
    amountsRow.editor.setText (proc.getAmountsText(), false);
    for (auto* r : { &harmonicsRow, &timesRow, &amountsRow }) r->editor.applyColourToAllText (textColour);
    curveEditor.reload();
    seenTexts = proc.textsVersion();
    translateAll();
}

void DistorsioniEditor::translateAll()
{
    auto th = dist::describeHarmonics (harmonicsRow.editor.getText().toStdString());
    if (th.empty()) th.push_back ({ "", false, "empty row: write at least one harmonic, for example 2" });
    harmonicsRow.translation.setTokens (std::move (th));

    auto tt = dist::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        dist::TimeLine tl;
        if (dist::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + dist::formatSixteenths (dist::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));

    auto ta = dist::describeAmounts (amountsRow.editor.getText().toStdString());
    if (ta.empty()) ta.push_back ({ "", false, "empty row: write at least one value, for example 100" });
    amountsRow.translation.setTokens (std::move (ta));
}

void DistorsioniEditor::updateTypeControls()
{
    const auto t = proc.currentParams().type;
    const bool isH = t == dist::Type::harmonics;
    for (juce::Component* c : { (juce::Component*) &harmonicsRow.label, (juce::Component*) &harmonicsRow.editor,
                                (juce::Component*) &harmonicsRow.reminder, (juce::Component*) &harmonicsRow.translation })
        c->setVisible (isH);
    threshold.label.setVisible (t == dist::Type::crossover); threshold.slider.setVisible (t == dist::Type::crossover);
    folds.label.setVisible (t == dist::Type::fold);          folds.slider.setVisible (t == dist::Type::fold);
    symmetry.label.setVisible (t == dist::Type::fold);       symmetry.slider.setVisible (t == dist::Type::fold);
    colour.label.setVisible (t == dist::Type::phase);        colour.slider.setVisible (t == dist::Type::phase);
    typeNote.setVisible (! isH);
    typeNote.setText (typeText (t), juce::dontSendNotification);
    seenType = (int) t;
}

void DistorsioniEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    if ((int) proc.currentParams().type != seenType) updateTypeControls();
    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    }
}

void DistorsioniEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Distortions", 16, 10, 140, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " DIST_VERSION_LABEL " · built " DIST_BUILD_DATE), 140, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("latency ") + comma (1000.0 * proc.getLatencySamples() / juce::jmax (1.0, proc.getSampleRate()), 1) + " ms",
                getWidth() - 156, 16, 140, 20, juce::Justification::centredRight);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("type",          16, yType + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("output",        16, yOut + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("over time",     16, yTime + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("follows the note", 16, yFollow + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void DistorsioniEditor::resized()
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

    place (type.label, type.box, 0, yType);
    place (amount.label, amount.slider, 1, yType);
    place (harmonicsRow.label, harmonicsRow.editor, 2, yType, 2);
    place (threshold.label, threshold.slider, 2, yType);
    place (folds.label, folds.slider, 2, yType);
    place (symmetry.label, symmetry.slider, 3, yType);
    place (colour.label, colour.slider, 2, yType);
    harmonicsRow.reminder.setBounds (left, yType + labelH + controlH + 2, right - left, 15);
    harmonicsRow.translation.setBounds (left + 2, yType + labelH + controlH + 18, right - left - 2, 36);
    typeNote.setBounds (left, yType + labelH + controlH + 4, right - left, 48);

    transferView.setBounds (16, yTransfer, getWidth() - 32, transferH);

    place (tone.label, tone.slider, 0, yOut);
    place (mix.label, mix.slider, 1, yOut);
    place (comp.label, comp.box, 2, yOut);
    place (out.label, out.slider, 3, yOut);

    place (amountMode.label, amountMode.box, 0, yTime);
    place (run.label, run.box, 1, yTime);
    place (startQuant.label, startQuant.box, 2, yTime);
    place (reference.label, reference.box, 3, yTime);

    place (timesRow.label, timesRow.editor, 0, yLines, 2);
    place (amountsRow.label, amountsRow.editor, 2, yLines, 2);
    timesRow.reminder.setBounds (colX (0), yLines + labelH + controlH + 2, spanW (2), 15);
    amountsRow.reminder.setBounds (colX (2), yLines + labelH + controlH + 2, spanW (2), 15);
    timesRow.translation.setBounds (colX (0) + 2, yLines + labelH + controlH + 18, spanW (2) - 2, 40);
    amountsRow.translation.setBounds (colX (2) + 2, yLines + labelH + controlH + 18, spanW (2) - 2, 40);

    patternView.setBounds (16, yPatView, getWidth() - 32, patViewH);

    place (follow.label, follow.box, 0, yFollow);
    place (curveMs.label, curveMs.slider, 1, yFollow);
    place (sens.label, sens.slider, 2, yFollow);
    resetCurve.setBounds (colX (3), yFollow + labelH, colW, controlH);

    curveEditor.setBounds (16, yCurve, getWidth() - 32, curveH);

    presetLabel.setBounds (392, 12, 54, 24);
    presetBox.setBounds (450, 12, 210, 24);
}
