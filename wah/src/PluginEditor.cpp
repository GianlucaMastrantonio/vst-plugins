#include "PluginEditor.h"

#ifndef WAH_BUILD_DATE
 #define WAH_BUILD_DATE ""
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
    const juce::Colour pitchCol    { 0xff3a9e8f };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yA = 50, yB = 112;
    constexpr int yResp = 176, respH = 150;
    constexpr int yC = yResp + respH + 12;
    constexpr int yLines = yC + 62, linesH = 140;
    constexpr int yPat = yLines + linesH, patH = 116;
    constexpr int yCurveRow = yPat + patH + 12;
    constexpr int yCurve = yCurveRow + 52, curveH = 124;
    constexpr int editorW = 960, editorH = yCurve + curveH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }
    juce::String minus (const juce::String& s) { return s.replace ("-", u8 ("−")); }

    juce::String hzText (double f)
    {
        if (f >= 1000.0) return comma (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (f)) + " Hz";
    }

    juce::String noteOf (double f)
    {
        if (f <= 0.0) return {};
        const double m = 69.0 + 12.0 * std::log2 (f / 440.0);
        const int mi = (int) std::lround (m);
        const int c = (int) std::lround ((m - mi) * 100.0);
        juce::String s = u8 (wah::noteName (mi));
        if (c != 0) s << " " << (c > 0 ? "+" : u8 ("−")) << std::abs (c) << " cents";
        return s;
    }

    const juce::String timesReminder = juce::String::fromUTF8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  s the pedal stays still, e.g. 4s");
    const juce::String levelsReminder = juce::String::fromUTF8 ("from 0 (closed) to 100 (open)  ·  ~ attached to the number: glides into it, e.g. 80~");
    const juce::String notesReminder = juce::String::fromUTF8 ("C D E F G A B (or Do Re Mi Fa Sol La Si)  ·  then # or b  ·  then the octave, A3 = 440 Hz  ·  ~ gliding, e.g. E4~");
    const juce::String accentsReminder = juce::String::fromUTF8 ("> strong  ·  . weak  ·  - normal  ·  also joined, e.g. >-.-");
}

// ---------------------------------------------------------------- ResponseView

ResponseView::ResponseView (WahProcessor& p) : proc (p) { startTimerHz (30); }

void ResponseView::timerCallback()
{
    history[(size_t) historyPos] = (float) proc.getEngine().viewFreq();
    historyPos = (historyPos + 1) % historyLen;
    historyFill = std::min (historyFill + 1, historyLen);
    repaint();
}

void ResponseView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();
    const double sr = proc.sampleRateForView();
    const double fc = eng.viewFreq(), q = eng.viewQ(), pitch = eng.viewPitch();
    const double fLo = 20.0, fHi = 20000.0;

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    auto respBox = inner.removeFromLeft (inner.getWidth() * 0.64f).withTrimmedLeft (26.0f);
    inner.removeFromLeft (18.0f);
    auto histBox = inner;

    auto xOf = [&] (double f) { return respBox.getX() + respBox.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    const double dbTop = 12.0, dbBot = -36.0;
    auto yOf = [&] (double db) { return respBox.getY() + respBox.getHeight() * (float) ((dbTop - juce::jlimit (dbBot, dbTop, db)) / (dbTop - dbBot)); };

    // ---- zona fra chiuso e aperto (conta solo nel modo 0-100 e con il pedale)
    const bool rangeUsed = prm.mode == wah::PosMode::levels || (! prm.usePattern && prm.mode != wah::PosMode::follow);
    g.setColour (curveCol.withAlpha (rangeUsed ? 0.08f : 0.0f));
    const float xc = xOf (juce::jlimit (fLo, fHi, prm.closedHz)), xo = xOf (juce::jlimit (fLo, fHi, prm.openHz));
    g.fillRect (juce::Rectangle<float> (std::min (xc, xo), respBox.getY(), std::abs (xo - xc), respBox.getHeight()));

    g.setFont (juce::FontOptions (10.5f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xOf (f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, respBox.getY(), respBox.getBottom());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (f >= 1000.0 ? juce::String (juce::roundToInt (f / 1000.0)) + "k" : juce::String (juce::roundToInt (f)),
                    juce::Rectangle<float> (x - 20.0f, respBox.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    for (double db : { 0.0, -12.0, -24.0 })
    {
        const float y = yOf (db);
        g.setColour (juce::Colours::white.withAlpha (std::abs (db) < 0.5 ? 0.14f : 0.07f));
        g.drawHorizontalLine ((int) y, respBox.getX(), respBox.getRight());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (minus (juce::String (juce::roundToInt (db))), juce::Rectangle<float> (respBox.getX() - 28.0f, y - 6.0f, 24.0f, 12.0f),
                    juce::Justification::centredRight);
    }

    // ---- posizioni della riga (tacche in basso)
    if (prm.mode != wah::PosMode::follow && ! prm.usePattern)
    {
        const float x = xOf (juce::jlimit (fLo, fHi, wah::levelToHz (prm.pedal, prm.closedHz, prm.openHz)));
        g.setColour (textColour.withAlpha (0.45f));
        g.drawLine (x, respBox.getBottom() - 7.0f, x, respBox.getBottom(), 1.5f);
    }
    else if (prm.mode != wah::PosMode::follow)
    {
        const auto line = prm.mode == wah::PosMode::notes ? proc.getUiNotes() : proc.getUiLevels();
        g.setColour (textColour.withAlpha (0.45f));
        for (int i = 0; i < line.size; ++i)
        {
            const double v = line.steps[(size_t) i].value;
            const double f = prm.mode == wah::PosMode::notes ? v : wah::levelToHz (v, prm.closedHz, prm.openHz);
            const float x = xOf (juce::jlimit (fLo, fHi, f));
            g.drawLine (x, respBox.getBottom() - 7.0f, x, respBox.getBottom(), 1.5f);
        }
    }

    // ---- risposta
    juce::Path path;
    const int N = 300;
    for (int i = 0; i <= N; ++i)
    {
        const double f = fLo * std::pow (fHi / fLo, (double) i / N);
        const double db = f < 0.5 * sr ? 20.0 * std::log10 (std::max (1e-6, wah::bandpassGain (f, fc, q, sr))) : dbBot;
        const float x = xOf (f), y = yOf (db);
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    g.setColour (curveCol);
    g.strokePath (path, juce::PathStrokeType (2.0f));

    if (prm.mode == wah::PosMode::follow && pitch > 0.0)
    {
        const float xp = xOf (juce::jlimit (fLo, fHi, pitch));
        g.setColour (pitchCol);
        const float dash[] = { 3.0f, 3.0f };
        g.drawDashedLine (juce::Line<float> (xp, respBox.getY(), xp, respBox.getBottom()), dash, 2, 1.2f);
    }
    const float xf = xOf (juce::jlimit (fLo, fHi, fc));
    g.setColour (accent);
    g.fillEllipse (xf - 3.5f, yOf (0.0) - 3.5f, 7.0f, 7.0f);

    // ---- storia del picco: scala fra chiuso e aperto, allargata se il picco ne esce
    double hLo = rangeUsed ? std::min (prm.closedHz, prm.openHz) : 20000.0, hHi = rangeUsed ? std::max (prm.closedHz, prm.openHz) : 20.0;
    if (! rangeUsed && historyFill == 0) { hLo = 200.0; hHi = 2000.0; }
    for (int i = 0; i < historyFill; ++i) { hLo = std::min (hLo, (double) history[(size_t) i]); hHi = std::max (hHi, (double) history[(size_t) i]); }
    hLo = std::max (20.0, hLo / 1.5); hHi = std::min (20000.0, hHi * 1.5);
    if (hHi < hLo * 2.0) { const double mid = std::sqrt (hLo * hHi); hLo = mid / std::sqrt (2.0); hHi = mid * std::sqrt (2.0); }
    auto hy = [&] (double f) { return histBox.getBottom() - histBox.getHeight() * (float) (std::log (juce::jlimit (hLo, hHi, f) / hLo) / std::log (hHi / hLo)); };
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawRect (histBox);
    g.setFont (juce::FontOptions (10.5f));
    for (auto [f, name] : { std::pair<double, const char*> { prm.closedHz, "closed " }, { prm.openHz, "open " } })
    {
        if (! rangeUsed) break;
        const float y = hy (f);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawHorizontalLine ((int) y, histBox.getX(), histBox.getRight());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (u8 (name) + hzText (f), juce::Rectangle<float> (histBox.getX() + 3.0f, y + 1.0f, 120.0f, 11.0f), juce::Justification::centredLeft);
    }
    if (historyFill > 1)
    {
        juce::Path hp;
        for (int i = 0; i < historyFill; ++i)
        {
            const int idx = (historyPos - historyFill + i + 2 * historyLen) % historyLen;
            const float x = histBox.getRight() - histBox.getWidth() * (float) (historyFill - 1 - i) / (historyLen - 1);
            const float y = hy (history[(size_t) idx]);
            if (i == 0) hp.startNewSubPath (x, y); else hp.lineTo (x, y);
        }
        g.setColour (accent.withAlpha (0.9f));
        g.strokePath (hp, juce::PathStrokeType (1.6f));
    }
    g.setColour (dimText.withAlpha (0.8f));
    g.drawText (u8 ("where the peak has been, last 3 seconds"),
                juce::Rectangle<float> (histBox.getX(), histBox.getBottom() + 1.0f, histBox.getWidth(), 12.0f), juce::Justification::centred);

    juce::String caption = u8 ("current filter: peak ") + hzText (fc) + " (" + noteOf (fc) + u8 (")  ·  Q ") + comma (q, 1);
    if (prm.mode == wah::PosMode::follow)
        caption << (pitch > 0.0 ? u8 ("  ·  detected note ") + hzText (pitch) + " (" + noteOf (pitch) + ")" : u8 ("  ·  no note detected"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (WahProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback()
{
    const auto& e = proc.getEngine();
    const int step = e.viewStep(), pos = e.viewPosStep(), acc = e.viewAccentStep();
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto l = cp.mode == wah::PosMode::notes ? proc.getUiNotes() : proc.getUiLevels();
    const auto a = proc.getUiAccents();
    juce::String sig;
    sig << t.size << "|" << l.size << "|" << a.size << "|" << (int) cp.mode << (int) cp.usePattern << (int) cp.run << (int) e.isRunning();
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < l.size; ++i) sig << "|" << l.steps[(size_t) i].value << (l.steps[(size_t) i].glide ? "~" : "");
    for (int i = 0; i < a.size; ++i) sig << "|" << (int) a.steps[(size_t) i];
    if (step != lastStep || pos != lastPos || acc != lastAcc || sig != signature)
    { lastStep = step; lastPos = pos; lastAcc = acc; signature = sig; repaint(); }
}

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const bool notes = cp.mode == wah::PosMode::notes, follow = cp.mode == wah::PosMode::follow;
    const auto l = notes ? proc.getUiNotes() : proc.getUiLevels();
    const auto a = proc.getUiAccents();
    lastStep = proc.getEngine().viewStep();
    lastPos = proc.getEngine().viewPosStep();
    lastAcc = proc.getEngine().viewAccentStep();
    const float alpha = cp.usePattern ? 1.0f : 0.35f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f);
    auto leftCol = plot.removeFromLeft (66.0f);
    auto timesBox = plot.removeFromTop (22.0f);
    plot.removeFromTop (5.0f);
    auto accBox = plot.removeFromBottom (18.0f);
    plot.removeFromBottom (5.0f);
    auto posBox = plot;

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("times", leftCol.withY (timesBox.getY()).withHeight (timesBox.getHeight()), juce::Justification::centredLeft);
    g.drawText (notes ? "notes" : "positions", leftCol.withY (posBox.getY()).withHeight (posBox.getHeight()), juce::Justification::centredLeft);
    g.drawText ("accents", leftCol.withY (accBox.getY()).withHeight (accBox.getHeight()), juce::Justification::centredLeft);

    // ---- tempi
    if (t.size > 0)
    {
        const double total = wah::timesSum16 (t);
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
            g.drawText (u8 (wah::formatSixteenths (s.len16)) + (s.rest ? " s" : ""), cell, juce::Justification::centred);
            if (i == lastStep) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    // ---- posizioni o note: una colonna per valore, alta quanto il pedale e' aperto
    if (follow)
    {
        g.setColour (dimText);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (u8 ("follows the note: the position comes from the played note times the ratio, the positions row is not needed"),
                    posBox, juce::Justification::centred);
    }
    else if (l.size > 0)
    {
        double lo = 0.0, hi = 1.0;
        if (notes)
        {
            lo = 1e9; hi = -1e9;
            for (int i = 0; i < l.size; ++i) { const double v = std::log2 (l.steps[(size_t) i].value); lo = std::min (lo, v); hi = std::max (hi, v); }
            const double pad = std::max (0.25, 0.15 * (hi - lo));
            lo -= pad; hi += pad;
        }
        auto norm = [&] (double v) { return notes ? (std::log2 (v) - lo) / (hi - lo) : v; };
        const float cw = posBox.getWidth() / (float) l.size;
        g.setFont (juce::FontOptions (10.5f));
        for (int i = 0; i < l.size; ++i)
        {
            const auto& s = l.steps[(size_t) i];
            const double prev = l.steps[(size_t) ((i - 1 + l.size) % l.size)].value;
            auto cell = juce::Rectangle<float> (posBox.getX() + cw * i, posBox.getY(), cw, posBox.getHeight()).reduced (1.5f, 0.0f);
            const float yNow = cell.getBottom() - cell.getHeight() * (float) norm (s.value);
            const float yPrev = cell.getBottom() - cell.getHeight() * (float) norm (s.glide ? prev : s.value);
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
            juce::String txt;
            if (notes)
            {
                const int m = (int) std::lround (69.0 + 12.0 * std::log2 (s.value / 440.0));
                txt = u8 (wah::noteName (m));
            }
            else txt = juce::String (juce::roundToInt (s.value * 100.0));
            if (s.glide) txt << "~";
            g.setColour (textColour.withAlpha (0.85f * alpha));
            g.drawText (txt, cell.withHeight (13.0f).translated (0.0f, 1.0f), juce::Justification::centred);
            if (i == lastPos) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    // ---- accenti
    if (a.size > 0)
    {
        const float cw = accBox.getWidth() / (float) a.size;
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        for (int i = 0; i < a.size; ++i)
        {
            const auto k = a.steps[(size_t) i];
            auto cell = juce::Rectangle<float> (accBox.getX() + cw * i, accBox.getY(), cw, accBox.getHeight()).reduced (1.5f, 0.0f);
            if (k == wah::Accent::strong) { g.setColour (accent.withAlpha (0.55f * alpha)); g.fillRoundedRectangle (cell, 3.0f); }
            else if (k == wah::Accent::weak) { g.setColour (sliderCol.withAlpha (0.45f * alpha)); g.fillRoundedRectangle (cell, 3.0f); }
            else { g.setColour (dimText.withAlpha (0.35f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
            g.setColour (textColour.withAlpha (0.85f * alpha));
            g.drawText (k == wah::Accent::strong ? ">" : (k == wah::Accent::weak ? "." : "-"), cell, juce::Justification::centred);
            if (i == lastAcc) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    juce::String caption;
    if (t.size > 0)
        caption << u8 ("time cycle ") << u8 (wah::formatSixteenths (wah::timesSum16 (t))) << "/16 in " << t.size << (t.size == 1 ? u8 (" step") : u8 (" steps"));
    if (! follow) caption << "  ·  " << l.size << (notes ? (l.size == 1 ? u8 (" note") : u8 (" notes")) : (l.size == 1 ? u8 (" position") : u8 (" positions")));
    caption << "  ·  " << a.size << (a.size == 1 ? u8 (" accent") : u8 (" accents")) << u8 (", each row repeats on its own");
    if (! cp.usePattern) caption << u8 ("  ·  off (pedal still)");
    else if (! proc.getEngine().isRunning()) caption << (cp.run ? u8 ("  ·  waiting for start") : u8 ("  ·  stopped (Start off)"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- CurveEditor

CurveEditor::CurveEditor (WahProcessor& p) : proc (p)
{
    curve = proc.getUiCurve();
    startTimerHz (30);
}

void CurveEditor::timerCallback()
{
    const double pos = proc.getEngine().viewCurvePos();
    const auto cp = proc.currentParams();
    if (std::abs (pos - lastPos) > 1e-4 || std::abs ((float) cp.curveDepthOct - lastDepth) > 1e-5f || std::abs ((float) cp.curveMs - lastMs) > 1e-3f || cp.curveOn != lastOn)
    {
        lastPos = pos; lastDepth = (float) cp.curveDepthOct; lastMs = (float) cp.curveMs; lastOn = cp.curveOn;
        repaint();
    }
}

juce::Rectangle<float> CurveEditor::plotArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 6.0f).withTrimmedTop (18.0f).withTrimmedBottom (14.0f).withTrimmedLeft (44.0f);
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
    proc.setCurveText (juce::String (wah::curveToString (curve)));
    curve = proc.getUiCurve();
}

void CurveEditor::mouseDown (const juce::MouseEvent& e)
{
    dragIndex = hitPoint (e.position);
    if (dragIndex < 0 && curve.size < wah::maxCurvePoints)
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
    const float alpha = cp.curveOn ? 1.0f : 0.4f;
    lastPos = proc.getEngine().viewCurvePos();

    g.setFont (juce::FontOptions (10.5f));
    for (int k = 0; k <= 4; ++k)
    {
        const float y = r.getBottom() - r.getHeight() * k / 4.0f;
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setColour (dimText.withAlpha (0.8f));
        const double oct = (k / 4.0 - 1.0) * cp.curveDepthOct;
        const auto txt = k == 4 ? juce::String ("0 oct") : minus (comma (oct, std::abs (oct * 2.0 - std::round (oct * 2.0)) < 1e-6 ? 1 : 2)) + " oct";
        g.drawText (txt, juce::Rectangle<float> (r.getX() - 48.0f, y - 6.0f, 44.0f, 12.0f), juce::Justification::centredRight);
    }
    for (int k = 0; k <= 4; ++k)
    {
        const float x = r.getX() + r.getWidth() * k / 4.0f;
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        const double ms = cp.curveMs * k / 4.0;
        g.setColour (dimText.withAlpha (0.8f));
        const bool whole = std::abs (ms - std::round (ms)) < 0.05;
        const auto txt = (ms >= 100.0 || whole ? juce::String (juce::roundToInt (ms)) : comma (ms, 1)) + " ms";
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

    juce::String caption = u8 ("per-note curve: restarts at every attack and moves the peak, at the top it stays where the pattern puts it  ·  "
                               "drag the points, click on empty space adds one, double-click removes it");
    if (! cp.curveOn) caption << u8 ("  ·  off");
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

// ---------------------------------------------------------------- WahEditor

WahEditor::WahEditor (WahProcessor& p)
    : AudioProcessorEditor (&p), proc (p), responseView (p), patternView (p), curveEditor (p)
{
    setupCombo (mode, "mode", "Positions");
    setupCombo (motion, "motion", "Movement");
    setupSlider (pedal, "pedal", "Pedal");
    setupSlider (ratio, "ratio", "Ratio to the note");
    setupSlider (glide, "glide", "Glide");
    setupSlider (accentAmt, "accent", "Accent");
    setupSlider (closed, "closed", "Closed");
    setupSlider (open, "open", "Open");
    setupSlider (resonance, "resonance", "Resonance");
    setupSlider (mix, "mix", "Mix");
    setupSlider (out, "out", "Volume");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");
    setupCombo (curveOn, "curveOn", "Per-note curve");
    setupSlider (curveMs, "curveMs", "Curve length");
    setupSlider (curveDepth, "curveDepth", u8 ("Curve depth"));
    setupSlider (sens, "sens", u8 ("Attack sensitivity"));

    setupRow (timesRow, "Times", timesReminder);
    setupRow (levelsRow, u8 ("Positions (0–100)"), levelsReminder);
    setupRow (notesRow, "Notes", notesReminder);
    setupRow (accentsRow, "Accents", accentsReminder);

    for (auto* l : { &followNote, &modeNote })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setBorderSize ({ 0, 2, 0, 2 });
        l->setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (*l);
    }
    followNote.setText (u8 ("Follows the note: no positions row is needed. The peak goes to the played note multiplied by the ratio. "
                            "Times and accents stay active, and so does the per-note curve."), juce::dontSendNotification);

    resetCurve.setButtonText ("Start curve");
    resetCurve.onClick = [this] { proc.setCurveText ("0:0 0.15:1 1:0.4"); curveEditor.reload(); };
    addAndMakeVisible (resetCurve);

    addAndMakeVisible (responseView);
    addAndMakeVisible (patternView);
    addAndMakeVisible (curveEditor);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    wahpresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (editorW, editorH);
    reloadTexts();
    updateModeControls();
    startTimerHz (10);
}

WahEditor::~WahEditor() = default;

void WahEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void WahEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void WahEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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
    r.reminder.setJustificationType (juce::Justification::topLeft);
    r.reminder.setMinimumHorizontalScale (1.0f);   // va a capo invece di stringersi
    addAndMakeVisible (r.reminder);
    addAndMakeVisible (r.translation);
}

void WahEditor::applyRow (TextRow& r)
{
    bool ok = false;
    if (&r == &timesRow) ok = proc.setTimesText (r.editor.getText());
    else if (&r == &levelsRow) ok = proc.setLevelsText (r.editor.getText());
    else if (&r == &notesRow) ok = proc.setNotesText (r.editor.getText());
    else ok = proc.setAccentsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void WahEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    levelsRow.editor.setText (proc.getLevelsText(), false);
    notesRow.editor.setText (proc.getNotesText(), false);
    accentsRow.editor.setText (proc.getAccentsText(), false);
    for (auto* r : { &timesRow, &levelsRow, &notesRow, &accentsRow }) r->editor.applyColourToAllText (textColour);
    curveEditor.reload();
    seenTexts = proc.textsVersion();
    translateAll();
}

void WahEditor::translateAll()
{
    auto tt = wah::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        wah::TimeLine tl;
        if (wah::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + wah::formatSixteenths (wah::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));

    auto tl = wah::describeLevels (levelsRow.editor.getText().toStdString());
    if (tl.empty()) tl.push_back ({ "", false, "empty row: write at least one position, for example 50" });
    levelsRow.translation.setTokens (std::move (tl));

    auto tn = wah::describeNotes (notesRow.editor.getText().toStdString());
    if (tn.empty()) tn.push_back ({ "", false, "empty row: write at least one note, for example A3" });
    notesRow.translation.setTokens (std::move (tn));

    auto ta = wah::describeAccents (accentsRow.editor.getText().toStdString());
    if (ta.empty()) ta.push_back ({ "", false, "empty row: write at least one accent, for example -" });
    accentsRow.translation.setTokens (std::move (ta));
}

void WahEditor::updateModeControls()
{
    const auto cp = proc.currentParams();
    const int m = (int) cp.mode;
    auto show = [] (std::initializer_list<juce::Component*> cs, bool v) { for (auto* c : cs) c->setVisible (v); };
    show ({ &levelsRow.label, &levelsRow.editor, &levelsRow.reminder, &levelsRow.translation }, m == 0);
    show ({ &notesRow.label, &notesRow.editor, &notesRow.reminder, &notesRow.translation }, m == 1);
    show ({ &followNote }, m == 2);
    show ({ &pedal.label, &pedal.slider }, m != 2);
    show ({ &ratio.label, &ratio.slider }, m == 2);
    pedal.slider.setEnabled (! cp.usePattern);
    pedal.slider.setAlpha (cp.usePattern ? 0.5f : 1.0f);
    seenMode = m;
    seenMotion = cp.usePattern ? 0 : 1;
}

void WahEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
}

void WahEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    updatePreset();
    const auto cp = proc.currentParams();
    if ((int) cp.mode != seenMode || (cp.usePattern ? 0 : 1) != seenMotion) updateModeControls();

    juce::String note;
    if (cp.mode == wah::PosMode::levels)
        note = u8 ("0 is closed, ") + hzText (cp.closedHz) + u8 (". 100 is open, ") + hzText (cp.openHz)
             + u8 (". In between the steps are equal to the ear: 50 is ") + hzText (wah::levelToHz (0.5, cp.closedHz, cp.openHz)) + ".";
    else if (cp.mode == wah::PosMode::notes)
        note = u8 ("The peak tunes to the written note. A3 is 440 Hz, C3 is middle C as in Ableton.")
             + (cp.usePattern ? u8 (" Closed and open do not count here.") : juce::String());
    else
        note = u8 ("The peak goes to the played note times ") + comma (cp.ratio, 2) + u8 (". Latency of 10 ms, reported to the host.");
    if (! cp.usePattern)
        note << (cp.mode == wah::PosMode::follow ? u8 (" Movement Pedal: the accents are still.")
                                                 : u8 (" Movement Pedal: the Pedal knob between closed and open counts, times and accents are still."));
    if (note != seenModeNote) { modeNote.setText (note, juce::dontSendNotification); seenModeNote = note; }
    repaint (getWidth() - 260, 10, 250, 30);
}

void WahEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Wah", 16, 10, 80, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " WAH_VERSION_LABEL " · built " WAH_BUILD_DATE), 70, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("latency ") + comma (1000.0 * proc.getLatencySamples() / juce::jmax (1.0, proc.getSampleRate()), 1) + " ms",
                314, 16, 140, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("positions", 16, yA + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("filter",    16, yB + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("over time", 16, yC + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("rows",     16, yLines + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("curve",     16, yCurveRow + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void WahEditor::resized()
{
    const int left = 100, right = getWidth() - 16, gap = 12;
    const int colW = (right - left - 4 * gap) / 5;
    auto colX = [&] (int col) { return left + col * (colW + gap); };
    auto spanW = [&] (int span) { return colW * span + gap * (span - 1); };
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        label.setBounds (colX (col), y, spanW (span), labelH);
        control.setBounds (colX (col), y + labelH, spanW (span), controlH);
    };

    place (mode.label, mode.box, 0, yA);
    place (motion.label, motion.box, 1, yA);
    place (pedal.label, pedal.slider, 2, yA);
    place (ratio.label, ratio.slider, 2, yA);
    place (glide.label, glide.slider, 3, yA);
    place (accentAmt.label, accentAmt.slider, 4, yA);

    place (closed.label, closed.slider, 0, yB);
    place (open.label, open.slider, 1, yB);
    place (resonance.label, resonance.slider, 2, yB);
    place (mix.label, mix.slider, 3, yB);
    place (out.label, out.slider, 4, yB);

    responseView.setBounds (16, yResp, getWidth() - 32, respH);

    place (run.label, run.box, 0, yC);
    place (startQuant.label, startQuant.box, 1, yC);
    place (reference.label, reference.box, 2, yC);
    modeNote.setBounds (colX (3), yC + 2, spanW (2), 58);

    const int yRem = yLines + labelH + controlH + 3, yTr = yRem + 32;
    auto placeRow = [&] (TextRow& r, int col, int span)
    {
        place (r.label, r.editor, col, yLines, span);
        r.reminder.setBounds (colX (col), yRem, spanW (span), 30);
        r.translation.setBounds (colX (col) + 2, yTr, spanW (span) - 2, linesH - (yTr - yLines) - 4);
    };
    placeRow (timesRow, 0, 2);
    placeRow (levelsRow, 2, 2);
    placeRow (notesRow, 2, 2);
    placeRow (accentsRow, 4, 1);
    followNote.setBounds (colX (2), yLines + labelH, spanW (2), linesH - labelH - 4);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    place (curveOn.label, curveOn.box, 0, yCurveRow);
    place (curveMs.label, curveMs.slider, 1, yCurveRow);
    place (curveDepth.label, curveDepth.slider, 2, yCurveRow);
    place (sens.label, sens.slider, 3, yCurveRow);
    resetCurve.setBounds (colX (4), yCurveRow + labelH, colW, controlH);

    curveEditor.setBounds (16, yCurve, getWidth() - 32, curveH);

    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
}
