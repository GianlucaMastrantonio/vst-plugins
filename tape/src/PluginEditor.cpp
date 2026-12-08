#include "PluginEditor.h"

#include <numeric>

#ifndef NASTRO_BUILD_DATE
 #define NASTRO_BUILD_DATE ""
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
    const juce::Colour reverseCol  { 0xffc0679a };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yA = 50, yB = 112;
    constexpr int yTape = 176, tapeH = 262;
    constexpr int yC = yTape + tapeH + 12;
    constexpr int yLines = yC + 62, linesH = 172;
    constexpr int yPat = yLines + linesH, patH = 100;
    constexpr int editorW = 960, editorH = yPat + patH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }

    juce::String msText (double ms)
    {
        if (ms >= 1000.0) return comma (ms / 1000.0, 2) + " s";
        if (ms >= 10.0) return juce::String (juce::roundToInt (ms)) + " ms";
        return comma (ms, 1) + " ms";
    }

    juce::String speedText (const nastro::Speed& s)
    {
        return u8 (nastro::formatSpeed (s.value)) + (s.reverse ? "r" : "") + (s.glide ? "~" : "");
    }

    const juce::String timesReminder = u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  "
                                           "s tape stopped: silence for that step, e.g. 4s");
    const juce::String speedsReminder = u8 ("1 normal  ·  0.5 half, an octave down  ·  2 double, an octave up  ·  0 stopped  ·  "
                                            "values in between up to 4  ·  r reverse, e.g. 1r  ·  "
                                            "~ glides into it, e.g. 0~ brake, 1~ restart");

    // Modello di un passo, uguale a quello del motore, per disegnarlo.
    struct StepModel
    {
        bool rest = true;
        double len = 1.0;                  // in campioni
        double sFrom = 0.0, sTo = 0.0, G = 0.0, lag0 = 0.0;
        bool reverse = false, glide = false;
        int speedIdx = -1;

        double speedAt (double t) const { return G > 0.0 && t < G ? sFrom + (sTo - sFrom) * t / G : sTo; }
        double integral (double t) const
        {
            if (G > 0.0)
            {
                if (t <= G) return sFrom * t + (sTo - sFrom) * t * t / (2.0 * G);
                return sFrom * G + (sTo - sFrom) * G * 0.5 + sTo * (t - G);
            }
            return sTo * t;
        }
        double lagAt (double t) const { return lag0 + t - integral (t); }
    };

    struct CycleInfo
    {
        int nonRestPerCycle = 0;
        std::vector<int> nonRestBefore;
        int period = 1;   // cicli dei tempi dopo cui le due righe tornano insieme
    };

    CycleInfo cycleInfo (const nastro::TimeLine& t, const nastro::SpeedLine& s)
    {
        CycleInfo c;
        for (int i = 0; i < t.size; ++i)
        {
            c.nonRestBefore.push_back (c.nonRestPerCycle);
            if (! t.steps[(size_t) i].rest) ++c.nonRestPerCycle;
        }
        if (c.nonRestPerCycle > 0 && s.size > 0)
            c.period = s.size / std::gcd (c.nonRestPerCycle, s.size);
        return c;
    }

    // I passi del ciclo numero `cycle` dei tempi.
    std::vector<StepModel> modelCycle (const nastro::TimeLine& t, const nastro::SpeedLine& s, const CycleInfo& ci,
                                       long long cycle, const nastro::Params& p, double samplesPer16, double sr)
    {
        std::vector<StepModel> out;
        if (t.size == 0 || s.size == 0) return out;
        auto speedOf = [&] (long long nonRest) -> const nastro::Speed&
        {
            long long k = nonRest % s.size;
            if (k < 0) k += s.size;
            return s.steps[(size_t) k];
        };
        // velocita' alla fine del ciclo prima: quella dell'ultimo passo (0 se e' un passo fermo)
        double last = 0.0;
        if (! t.steps[(size_t) (t.size - 1)].rest)
        {
            const auto& sp = speedOf ((cycle - 1) * ci.nonRestPerCycle + ci.nonRestBefore[(size_t) (t.size - 1)]);
            last = sp.value * (sp.reverse ? -1.0 : 1.0);
        }
        for (int i = 0; i < t.size; ++i)
        {
            StepModel m;
            m.len = std::max (1.0, t.steps[(size_t) i].len16 * samplesPer16);
            if (t.steps[(size_t) i].rest) { m.rest = true; last = 0.0; out.push_back (m); continue; }
            m.rest = false;
            const long long nr = cycle * ci.nonRestPerCycle + ci.nonRestBefore[(size_t) i];
            long long k = nr % s.size; if (k < 0) k += s.size;
            m.speedIdx = (int) k;
            const auto& sp = s.steps[(size_t) k];
            m.reverse = sp.reverse; m.glide = sp.glide;
            m.sTo = sp.value * (sp.reverse ? -1.0 : 1.0);
            if (sp.glide && std::abs (last - m.sTo) > 1e-12)
            {
                m.sFrom = last;
                m.G = std::min (m.len, std::max (p.glide * m.len, p.glideMinMs * 0.001 * sr));
            }
            else { m.sFrom = m.sTo; m.G = 0.0; }
            auto f = [&] (double x) { return m.integral (x) - x; };
            double lag0 = std::max (0.0, f (m.len));
            if (m.G > 0.0)
            {
                lag0 = std::max (lag0, f (m.G));
                const double ds = m.sTo - m.sFrom;
                if (std::abs (ds) > 1e-12)
                {
                    const double ts = (1.0 - m.sFrom) / ds * m.G;
                    if (ts > 0.0 && ts < m.G) lag0 = std::max (lag0, f (ts));
                }
            }
            const double maxAbs = std::max (std::abs (m.sFrom), std::abs (m.sTo));
            if (p.antialias && maxAbs > 1.0 + 1e-9) lag0 += nastro::sincZeros * maxAbs + 2.0;
            m.lag0 = lag0;
            last = m.sTo;
            out.push_back (m);
        }
        return out;
    }
}

// ---------------------------------------------------------------- TapeView

TapeView::TapeView (NastroProcessor& p) : proc (p) { startTimerHz (30); }

void TapeView::timerCallback() { repaint(); }

void TapeView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto s = proc.getUiSpeeds();
    const double sr = proc.currentSampleRate();
    const double bpm = proc.currentBpm();
    const double samplesPer16 = sr * 60.0 / bpm / 4.0;
    const auto ci = cycleInfo (t, s);
    const bool running = eng.isRunning() && eng.viewStep() >= 0;
    const int curStep = running ? eng.viewStep() : -1;
    const float frac = eng.viewStepFrac();

    long long cycle = 0;
    if (running && ci.nonRestPerCycle > 0 && curStep < (int) ci.nonRestBefore.size())
    {
        const long long start = eng.viewNonRest() - ci.nonRestBefore[(size_t) curStep];
        cycle = (long long) std::floor ((double) start / ci.nonRestPerCycle + 1e-9);
    }
    const int rows = juce::jlimit (1, 3, ci.period);
    std::vector<std::vector<StepModel>> models;
    for (int r = 0; r < rows; ++r) models.push_back (modelCycle (t, s, ci, cycle + r, prm, samplesPer16, sr));

    // scala delle velocita'
    double top = 2.0, bottom = 0.0;
    for (auto& m : models) for (auto& st : m)
    {
        if (st.rest) continue;
        top = std::max ({ top, st.sFrom, st.sTo });
        bottom = std::min ({ bottom, st.sFrom, st.sTo });
    }
    if (bottom < 0.0) bottom = std::min (bottom, -1.0);
    {
        const double pad = 0.1 * (top - bottom);   // margine perche' la curva non tocchi i bordi
        top += pad;
        bottom -= bottom < 0.0 ? pad : 0.25 * pad;
    }

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto leftCol = inner.removeFromLeft (64.0f);
    const float lagH = 64.0f;
    auto lagBox = inner.removeFromBottom (lagH);
    inner.removeFromBottom (16.0f);
    const float rowGap = 6.0f;
    const float rowH = (inner.getHeight() - rowGap * (rows - 1)) / rows;

    const double total = std::max (1e-9, nastro::timesSum16 (t)) * samplesPer16;
    const float alpha = running ? 1.0f : 0.45f;

    g.setFont (juce::FontOptions (10.5f));
    for (int r = 0; r < rows; ++r)
    {
        auto box = juce::Rectangle<float> (inner.getX(), inner.getY() + r * (rowH + rowGap), inner.getWidth(), rowH);
        auto yOf = [&] (double v) { return box.getBottom() - (float) ((v - bottom) / (top - bottom)) * box.getHeight(); };
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (box);
        // righe di riferimento: 0 e 1
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawHorizontalLine ((int) yOf (0.0), box.getX(), box.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        for (double v : { 1.0, 2.0, -1.0 })
            if (v <= top && v >= bottom)
            {
                const float y = yOf (v);
                for (float x = box.getX(); x < box.getRight(); x += 8.0f) g.drawLine (x, y, std::min (x + 4.0f, box.getRight()), y, 1.0f);
            }
        g.setColour (dimText.withAlpha (0.9f));
        g.drawText (r == 0 ? (running ? u8 ("cycle now") : u8 ("cycle")) : u8 ("next"), leftCol.withY (box.getY()).withHeight (14.0f), juce::Justification::topLeft);
        g.setFont (juce::FontOptions (9.5f));
        for (double v : { -1.0, 0.0, 1.0, 2.0 })
            if (v <= top && v >= bottom && (rowH >= 70.0f || (v > -0.5 && v < 1.5)))
                g.drawText (u8 (nastro::formatSpeed (v)), juce::Rectangle<float> (box.getX() - 22.0f, yOf (v) - 6.0f, 18.0f, 12.0f), juce::Justification::centredRight);
        g.setFont (juce::FontOptions (10.5f));

        double acc = 0.0;
        for (size_t i = 0; i < models[(size_t) r].size(); ++i)
        {
            const auto& st = models[(size_t) r][i];
            const float x0 = box.getX() + box.getWidth() * (float) (acc / total);
            const float x1 = box.getX() + box.getWidth() * (float) ((acc + st.len) / total);
            acc += st.len;
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawVerticalLine ((int) x0, box.getY(), box.getBottom());
            if (st.rest)
            {
                g.setColour (dimText.withAlpha (0.35f * alpha));
                g.drawText (u8 ("stopped"), juce::Rectangle<float> (x0, box.getY(), x1 - x0, box.getHeight()), juce::Justification::centred);
                continue;
            }
            juce::Path curve, fill;
            const int n = std::max (2, (int) (x1 - x0));
            for (int k = 0; k <= n; ++k)
            {
                const double tt = st.len * k / n;
                const float x = x0 + (x1 - x0) * (float) k / (float) n;
                const float y = yOf (st.speedAt (tt));
                if (k == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0.0)); }
                else curve.lineTo (x, y);
                fill.lineTo (x, y);
            }
            fill.lineTo (x1, yOf (0.0));
            fill.closeSubPath();
            const auto col = st.reverse ? reverseCol : curveCol;
            const bool isCur = r == 0 && (int) i == curStep;
            g.setColour (col.withAlpha ((isCur ? 0.45f : 0.22f) * alpha));
            g.fillPath (fill);
            g.setColour ((isCur ? accent : col).withAlpha (alpha));
            g.strokePath (curve, juce::PathStrokeType (isCur ? 2.2f : 1.5f));
            g.setColour (textColour.withAlpha (0.75f * alpha));
            const auto& sp = s.steps[(size_t) st.speedIdx];
            g.drawText (speedText (sp), juce::Rectangle<float> (x0 + 3.0f, box.getY() + 1.0f, std::max (10.0f, x1 - x0 - 6.0f), 12.0f),
                        juce::Justification::topLeft, true);
        }
        // cursore del presente nel ciclo in corso
        if (r == 0 && running && curStep >= 0 && curStep < (int) models[0].size())
        {
            double before = 0.0;
            for (int i = 0; i < curStep; ++i) before += models[0][(size_t) i].len;
            const float x = box.getX() + box.getWidth() * (float) ((before + frac * models[0][(size_t) curStep].len) / total);
            g.setColour (accent.withAlpha (0.9f));
            g.drawVerticalLine ((int) x, box.getY(), box.getBottom());
            g.fillEllipse (x - 3.5f, yOf (eng.viewSpeed()) - 3.5f, 7.0f, 7.0f);
        }
    }

    // ---- ritardo della lettura rispetto al presente, ciclo in corso
    {
        auto box = lagBox;
        double maxLag = 1.0;
        for (auto& st : models[0])
        {
            if (st.rest) continue;
            const int n = 64;
            for (int k = 0; k <= n; ++k) maxLag = std::max (maxLag, st.lagAt (st.len * k / n));
        }
        const double maxMs = maxLag * 1000.0 / sr;
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (box);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawHorizontalLine ((int) box.getY(), box.getX(), box.getRight());
        g.setColour (dimText.withAlpha (0.9f));
        g.drawText (u8 ("read"), leftCol.withY (box.getY()).withHeight (14.0f), juce::Justification::topLeft);
        g.setFont (juce::FontOptions (9.5f));
        g.drawText (u8 ("present"), juce::Rectangle<float> (leftCol.getX(), box.getY() + 14.0f, 60.0f, 12.0f), juce::Justification::topLeft);
        g.drawText (msText (maxMs), juce::Rectangle<float> (leftCol.getX(), box.getBottom() - 12.0f, 60.0f, 12.0f), juce::Justification::bottomLeft);
        auto yOf = [&] (double lag) { return box.getY() + (float) (lag / maxLag) * box.getHeight(); };
        double acc = 0.0;
        for (size_t i = 0; i < models[0].size(); ++i)
        {
            const auto& st = models[0][i];
            const float x0 = box.getX() + box.getWidth() * (float) (acc / total);
            const float x1 = box.getX() + box.getWidth() * (float) ((acc + st.len) / total);
            acc += st.len;
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawVerticalLine ((int) x0, box.getY(), box.getBottom());
            if (st.rest) continue;
            juce::Path p;
            const int n = std::max (2, (int) (x1 - x0));
            for (int k = 0; k <= n; ++k)
            {
                const float x = x0 + (x1 - x0) * (float) k / (float) n;
                const float y = yOf (st.lagAt (st.len * k / n));
                if (k == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            const bool isCur = (int) i == curStep;
            g.setColour ((isCur ? accent : (st.reverse ? reverseCol : curveCol)).withAlpha (alpha));
            g.strokePath (p, juce::PathStrokeType (isCur ? 2.0f : 1.4f));
        }
        if (running && curStep >= 0 && curStep < (int) models[0].size())
        {
            double before = 0.0;
            for (int i = 0; i < curStep; ++i) before += models[0][(size_t) i].len;
            const float x = box.getX() + box.getWidth() * (float) ((before + frac * models[0][(size_t) curStep].len) / total);
            const double lagMs = std::max (0.0f, eng.viewLagMs());
            g.setColour (accent.withAlpha (0.9f));
            g.drawVerticalLine ((int) x, box.getY(), box.getBottom());
            g.fillEllipse (x - 3.5f, juce::jlimit (box.getY(), box.getBottom(), yOf (lagMs * sr / 1000.0)) - 3.5f, 7.0f, 7.0f);
        }
    }

    juce::String caption = u8 ("tape speed over time, one row per time cycle  ·  below, how far the read point is behind the present");
    if (running)
    {
        const float v = eng.viewSpeed();
        caption << u8 ("  ·  now ") << u8 (nastro::formatSpeed (std::abs (v))) << (v < 0 ? u8 (" reversed") : juce::String())
                << u8 (", behind by ") << msText (std::max (0.0f, eng.viewLagMs()));
    }
    else caption << (prm.run ? u8 ("  ·  waiting for start") : u8 ("  ·  Start off"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (NastroProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback()
{
    const auto& e = proc.getEngine();
    const int step = e.viewStep(), sp = e.viewSpeedStep();
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto s = proc.getUiSpeeds();
    juce::String sig;
    sig << t.size << "|" << s.size << "|" << (int) cp.run;
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < s.size; ++i) sig << "|" << speedText (s.steps[(size_t) i]);
    if (step != lastStep || sp != lastSpeed || sig != signature || e.isRunning() != lastRunning)
    { lastStep = step; lastSpeed = sp; signature = sig; lastRunning = e.isRunning(); repaint(); }
}

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto s = proc.getUiSpeeds();
    lastStep = proc.getEngine().viewStep();
    lastSpeed = proc.getEngine().viewSpeedStep();
    const float alpha = proc.getEngine().isRunning() ? 1.0f : 0.45f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto leftCol = plot.removeFromLeft (64.0f);
    auto timesBox = plot.removeFromTop (24.0f);
    plot.removeFromTop (8.0f);
    auto speedBox = plot.withHeight (std::min (plot.getHeight(), 28.0f));

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("times", leftCol.withY (timesBox.getY()).withHeight (timesBox.getHeight()), juce::Justification::centredLeft);
    g.drawText (u8 ("speeds"), leftCol.withY (speedBox.getY()).withHeight (speedBox.getHeight()), juce::Justification::centredLeft);

    if (t.size > 0)
    {
        const double total = nastro::timesSum16 (t);
        double acc = 0.0;
        g.setFont (juce::FontOptions (10.5f));
        for (int i = 0; i < t.size; ++i)
        {
            const auto& st = t.steps[(size_t) i];
            const float x0 = timesBox.getX() + timesBox.getWidth() * (float) (acc / total);
            const float x1 = timesBox.getX() + timesBox.getWidth() * (float) ((acc + st.len16) / total);
            acc += st.len16;
            auto cell = juce::Rectangle<float> (x0, timesBox.getY(), x1 - x0, timesBox.getHeight()).reduced (1.5f, 0.0f);
            if (st.rest) { g.setColour (dimText.withAlpha (0.4f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
            else { g.setColour (sliderCol.withAlpha (alpha)); g.fillRoundedRectangle (cell, 3.0f); }
            g.setColour (textColour.withAlpha (0.8f * alpha));
            g.drawFittedText (u8 (nastro::formatSixteenths (st.len16)) + (st.rest ? " s" : ""), cell.toNearestInt(), juce::Justification::centred, 1, 0.6f);
            if (i == lastStep) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    if (s.size > 0)
    {
        const float cw = speedBox.getWidth() / (float) s.size;
        g.setFont (juce::FontOptions (11.0f));
        for (int i = 0; i < s.size; ++i)
        {
            const auto& sp = s.steps[(size_t) i];
            auto cell = juce::Rectangle<float> (speedBox.getX() + cw * i, speedBox.getY(), cw, speedBox.getHeight()).reduced (1.5f, 0.0f);
            g.setColour ((sp.reverse ? reverseCol : curveCol).withAlpha (0.4f * alpha));
            g.fillRoundedRectangle (cell, 3.0f);
            if (sp.glide)
            {
                g.setColour (textColour.withAlpha (0.35f * alpha));
                g.drawLine (cell.getX() + 3.0f, cell.getBottom() - 4.0f, cell.getX() + std::min (24.0f, cell.getWidth() * 0.4f), cell.getBottom() - 4.0f, 1.5f);
            }
            g.setColour (textColour.withAlpha (0.9f * alpha));
            g.drawFittedText (speedText (sp), cell.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.5f);
            if (i == lastSpeed) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    juce::String caption;
    if (t.size > 0)
    {
        int rests = 0;
        for (int i = 0; i < t.size; ++i) if (t.steps[(size_t) i].rest) ++rests;
        caption << u8 ("time cycle ") << u8 (nastro::formatSixteenths (nastro::timesSum16 (t))) << "/16 in " << t.size << (t.size == 1 ? u8 (" step") : u8 (" steps"));
        if (rests > 0) caption << " (" << rests << (rests == 1 ? u8 (" stopped)") : u8 (" stopped)"));
    }
    caption << "  ·  " << s.size << (s.size == 1 ? u8 (" speeds") : u8 (" speeds"));
    const auto ci = cycleInfo (t, s);
    if (ci.period > 1) caption << u8 (", the two rows line up again every ") << ci.period << u8 (" time cycles");
    else caption << u8 (", the two rows go together");
    if (! proc.getEngine().isRunning()) caption << (cp.run ? u8 ("  ·  waiting for start") : u8 ("  ·  stopped (Start off)"));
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
        auto what = u8 (t.what);
        if (t.ok && what.length() <= 28) what = what.replaceCharacter (' ', (juce::juce_wchar) 0x00a0);
        a.append (what, t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- NastroEditor

NastroEditor::NastroEditor (NastroProcessor& p)
    : AudioProcessorEditor (&p), proc (p), tapeView (p), patternView (p)
{
    setupCombo (mix, "mix", "Mode");
    setupSlider (glide, "glide", "Glide");
    setupSlider (glideMin, "glideMin", "Min glide");
    setupSlider (fade, "fade", "Fade");
    setupCombo (antialias, "antialias", "Anti-aliasing");
    setupSlider (tape, "tape", "Tape level");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (timesRow, "Times", timesReminder);
    setupRow (speedsRow, u8 ("Speeds"), speedsReminder);

    for (auto* l : { &modeNote, &runNote })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setBorderSize ({ 0, 2, 0, 2 });
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (*l);
    }

    addAndMakeVisible (tapeView);
    addAndMakeVisible (patternView);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    nastropresets::fillPresetBox (presetBox);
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
    timerCallback();
    startTimerHz (10);
}

NastroEditor::~NastroEditor() = default;

void NastroEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void NastroEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void NastroEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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

void NastroEditor::applyRow (TextRow& r)
{
    const bool ok = &r == &timesRow ? proc.setTimesText (r.editor.getText()) : proc.setSpeedsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void NastroEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    speedsRow.editor.setText (proc.getSpeedsText(), false);
    for (auto* r : { &timesRow, &speedsRow }) r->editor.applyColourToAllText (textColour);
    seenTexts = proc.textsVersion();
    translateAll();
}

void NastroEditor::translateAll()
{
    auto tt = nastro::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        nastro::TimeLine tl;
        if (nastro::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + nastro::formatSixteenths (nastro::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));

    auto ts = nastro::describeSpeeds (speedsRow.editor.getText().toStdString());
    if (ts.empty()) ts.push_back ({ "", false, "empty row: write at least one speed, for example 1" });
    speedsRow.translation.setTokens (std::move (ts));
}

void NastroEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
}

void NastroEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    updatePreset();
    const auto cp = proc.currentParams();

    juce::String mn;
    if (cp.mix == nastro::Mix::insert)
        mn = u8 ("Insert: only the tape comes out. At every step the tape returns to the present: below 1 it falls behind, "
                 "above 1 it reads the past and reaches the present at the end of the step.");
    else
        mn = u8 ("Mix: the dry signal stays whole and the tape is added at its level. At every step the tape returns to the present.");
    if (mn != seenModeNote) { modeNote.setText (mn, juce::dontSendNotification); seenModeNote = mn; }

    juce::String rn;
    if (! cp.run) rn = u8 ("Start off: the dry signal passes clean, the tape fades out in 5 ms.");
    else rn = u8 ("The glide is the part of the step in which the speed changes, never below the min glide. "
                  "The fade softens step changes, at 0 the cut is hard.");
    if (rn != seenRunNote) { runNote.setText (rn, juce::dontSendNotification); seenRunNote = rn; }
}

void NastroEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Tape", 16, 10, 110, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " NASTRO_VERSION_LABEL " · built " NASTRO_BUILD_DATE), 106, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("latency 0 ms"), 350, 16, 120, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("tape",    16, yA + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("level",   16, yB + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("over time", 16, yC + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("rows",     16, yLines + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void NastroEditor::resized()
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

    place (mix.label, mix.box, 0, yA);
    place (glide.label, glide.slider, 1, yA);
    place (glideMin.label, glideMin.slider, 2, yA);
    place (fade.label, fade.slider, 3, yA);
    place (antialias.label, antialias.box, 4, yA);

    place (tape.label, tape.slider, 0, yB);
    modeNote.setBounds (colX (1), yB + 2, spanW (4), 58);

    tapeView.setBounds (16, yTape, getWidth() - 32, tapeH);

    place (run.label, run.box, 0, yC);
    place (startQuant.label, startQuant.box, 1, yC);
    place (reference.label, reference.box, 2, yC);
    runNote.setBounds (colX (3), yC + 2, spanW (2), 58);

    const int yRem = yLines + labelH + controlH + 3, yTr = yRem + 46;
    auto placeRow = [&] (TextRow& r, int col, int span)
    {
        place (r.label, r.editor, col, yLines, span);
        r.reminder.setBounds (colX (col), yRem, spanW (span), 44);
        r.translation.setBounds (colX (col) + 2, yTr, spanW (span) - 2, linesH - (yTr - yLines) - 4);
    };
    placeRow (timesRow, 0, 2);
    placeRow (speedsRow, 2, 3);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
}
