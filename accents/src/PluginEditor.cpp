#include "PluginEditor.h"

#include <numeric>

#ifndef ACCENTI_BUILD_DATE
 #define ACCENTI_BUILD_DATE ""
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
    const juce::Colour weakCol     { 0xff5b8fd0 };
    const juce::Colour inputCol    { 0xff59606b };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yS = 50, rowStep = 56;
    constexpr int yNote = yS + 3 * rowStep - 6;
    constexpr int yView = yNote + 40, viewH = 262;
    constexpr int yC = yView + viewH + 12;
    constexpr int yLines = yC + 62, linesH = 172;
    constexpr int yPat = yLines + linesH, patH = 100;
    constexpr int editorW = 960, editorH = yPat + patH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::Colour colourOf (int a)
    {
        switch (a)
        {
            case 0: return accent;
            case 1: return weakCol;
            case 2: return dimText;
            default: return errorColour;
        }
    }
    const char* wordOf (int a) { return a == 0 ? "strong" : a == 1 ? "weak" : "normal"; }

    const juce::String timesReminder = u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  "
                                           "s muted step: silence for that step, e.g. 4s");
    const juce::String accentsReminder = u8 ("> strong  ·  . weak  ·  - normal, the sound passes as it is  ·  "
                                             "one symbol per step, also joined: >.-.  ·  "
                                             "s steps use no accents");

    struct CycleInfo
    {
        int nonRestPerCycle = 0;
        std::vector<int> nonRestBefore;
        int period = 1;   // cicli dei tempi dopo cui le due righe tornano insieme
    };

    CycleInfo cycleInfo (const accenti::TimeLine& t, const accenti::AccentLine& a)
    {
        CycleInfo c;
        for (int i = 0; i < t.size; ++i)
        {
            c.nonRestBefore.push_back (c.nonRestPerCycle);
            if (! t.steps[(size_t) i].rest) ++c.nonRestPerCycle;
        }
        if (c.nonRestPerCycle > 0 && a.size > 0)
            c.period = a.size / std::gcd (c.nonRestPerCycle, a.size);
        return c;
    }

    // accento (0..2) del passo i nel ciclo numero `cycle`, 3 per un passo azzerato
    int accentAt (const accenti::TimeLine& t, const accenti::AccentLine& a, const CycleInfo& ci, long long cycle, int i)
    {
        if (t.steps[(size_t) i].rest || a.size == 0) return 3;
        long long k = (cycle * ci.nonRestPerCycle + ci.nonRestBefore[(size_t) i]) % a.size;
        if (k < 0) k += a.size;
        return (int) a.steps[(size_t) k];
    }
}

// ---------------------------------------------------------------- WaveView

WaveView::WaveView (AccentiProcessor& p) : proc (p) { startTimerHz (30); }

void WaveView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto a = proc.getUiAccents();
    const auto ci = cycleInfo (t, a);
    const bool running = eng.isRunning() && eng.viewStep() >= 0;
    const int curStep = running ? eng.viewStep() : -1;
    const float frac = eng.viewStepFrac();
    const float alpha = running ? 1.0f : 0.45f;

    long long cycle = 0;
    if (running && ci.nonRestPerCycle > 0 && curStep < (int) ci.nonRestBefore.size())
    {
        const long long start = eng.viewNonRest() - ci.nonRestBefore[(size_t) curStep];
        cycle = (long long) std::floor ((double) start / ci.nonRestPerCycle + 1e-9);
    }

    // ogni riga mostra almeno una battuta di 16/16: i cicli corti si ripetono sulla stessa riga
    const double cycle16 = std::max (1e-9, accenti::timesSum16 (t));
    const int perRow = juce::jlimit (1, 64, (int) std::ceil (16.0 / cycle16 - 1e-9));
    const int rowsNeeded = (ci.period + perRow - 1) / perRow;
    const int rows = juce::jlimit (1, 3, rowsNeeded);
    const long long firstCycle = (long long) std::floor ((double) cycle / perRow) * perRow;

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto leftCol = inner.removeFromLeft (64.0f);
    const float rowH = 20.0f, rowGap = 4.0f;
    auto seqBox = inner.removeFromTop (rows * rowH + (rows - 1) * rowGap);
    inner.removeFromTop (12.0f);
    auto waveBox = inner;

    // ---- accenti sui passi dei tempi
    const double total = cycle16 * perRow;
    for (int r = 0; r < rows && t.size > 0; ++r)
    {
        auto box = juce::Rectangle<float> (seqBox.getX(), seqBox.getY() + r * (rowH + rowGap), seqBox.getWidth(), rowH);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (dimText.withAlpha (0.9f));
        g.drawText (r == 0 ? (running ? u8 ("now") : u8 ("pattern")) : u8 ("next"), leftCol.withY (box.getY()).withHeight (rowH),
                    juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        double acc = 0.0;
        for (int c = 0; c < perRow; ++c)
        {
            const long long cyc = firstCycle + (long long) r * perRow + c;
            for (int i = 0; i < t.size; ++i)
            {
                const auto& st = t.steps[(size_t) i];
                const float x0 = box.getX() + box.getWidth() * (float) (acc / total);
                const float x1 = box.getX() + box.getWidth() * (float) ((acc + st.len16) / total);
                acc += st.len16;
                auto cell = juce::Rectangle<float> (x0, box.getY(), x1 - x0, box.getHeight()).reduced (1.0f, 0.0f);
                const int ac = accentAt (t, a, ci, cyc, i);
                const bool isCur = running && cyc == cycle && i == curStep;
                if (ac == 3) { g.setColour (errorColour.withAlpha (0.45f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
                else { g.setColour (colourOf (ac).withAlpha ((ac == 2 ? 0.28f : 0.55f) * alpha)); g.fillRoundedRectangle (cell, 3.0f); }
                g.setColour (textColour.withAlpha (0.9f * alpha));
                g.drawFittedText (ac == 3 ? u8 ("s") : u8 (accenti::symbolOf ((accenti::Accent) ac)), cell.toNearestInt(), juce::Justification::centred, 1, 0.5f);
                if (isCur)
                {
                    g.setColour (accent);
                    g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f);
                    const float x = cell.getX() + cell.getWidth() * frac;
                    g.drawVerticalLine ((int) x, box.getBottom() - 5.0f, box.getBottom());
                }
            }
            if (c > 0)
            {
                const float xc = box.getX() + box.getWidth() * (float) ((acc - cycle16) / total);
                g.setColour (juce::Colours::white.withAlpha (0.25f));
                g.drawVerticalLine ((int) xc, box.getY() - 2.0f, box.getBottom() + 2.0f);
            }
        }
    }

    // ---- forma d'onda degli ultimi 2 secondi
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.fillRect (waveBox);
    const int N = accenti::viewPoints;
    const int w0 = eng.viewWrite();
    float peak = 0.05f;
    for (int i = 0; i < N; ++i) peak = std::max ({ peak, eng.viewIn (i), eng.viewOut (i) });
    const float mid = waveBox.getCentreY(), half = waveBox.getHeight() * 0.5f - 14.0f;
    auto xOf = [&] (int i) { return waveBox.getX() + waveBox.getWidth() * (float) i / (float) (N - 1); };
    auto hOf = [&] (float v) { return std::min (1.0f, v / peak) * half; };
    juce::Path inPath, outTop, outBot;
    for (int i = 0; i < N; ++i)
    {
        const int idx = (w0 + i) % N;
        const float x = xOf (i);
        const float hi = hOf (eng.viewIn (idx)), ho = hOf (eng.viewOut (idx));
        if (i == 0) { inPath.startNewSubPath (x, mid - hi); outTop.startNewSubPath (x, mid - ho); outBot.startNewSubPath (x, mid + ho); }
        else { inPath.lineTo (x, mid - hi); outTop.lineTo (x, mid - ho); outBot.lineTo (x, mid + ho); }
    }
    for (int i = N - 1; i >= 0; --i) inPath.lineTo (xOf (i), mid + hOf (eng.viewIn ((w0 + i) % N)));
    inPath.closeSubPath();
    g.setColour (inputCol.withAlpha (0.75f));
    g.fillPath (inPath);
    g.setColour (accent.withAlpha (0.95f));
    g.strokePath (outTop, juce::PathStrokeType (1.4f));
    g.strokePath (outBot, juce::PathStrokeType (1.4f));
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawHorizontalLine ((int) mid, waveBox.getX(), waveBox.getRight());

    // colpi riconosciuti
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int i = 0; i < N; ++i)
    {
        const int m = eng.viewMark ((w0 + i) % N);
        if (m < 0) continue;
        const float x = xOf (i);
        g.setColour (colourOf (m).withAlpha (0.55f));
        g.drawVerticalLine ((int) x, waveBox.getY() + 13.0f, waveBox.getBottom());
        g.setColour (colourOf (m));
        g.drawText (m == 3 ? u8 ("s") : u8 (accenti::symbolOf ((accenti::Accent) m)),
                    juce::Rectangle<float> (x - 8.0f, waveBox.getY() + 1.0f, 16.0f, 12.0f), juce::Justification::centred);
    }

    g.setFont (juce::FontOptions (10.5f));
    g.setColour (dimText.withAlpha (0.9f));
    g.drawText (u8 ("sound"), leftCol.withY (waveBox.getY()).withHeight (14.0f), juce::Justification::topLeft);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText (u8 ("2 s ago"), juce::Rectangle<float> (leftCol.getX(), waveBox.getBottom() - 12.0f, 60.0f, 12.0f), juce::Justification::bottomLeft);
    g.setColour (inputCol.brighter (0.4f));
    g.drawText (u8 ("grey: input"), juce::Rectangle<float> (leftCol.getX(), waveBox.getY() + 18.0f, 64.0f, 12.0f), juce::Justification::topLeft);
    g.setColour (accent);
    g.drawText (u8 ("orange: output"), juce::Rectangle<float> (leftCol.getX(), waveBox.getY() + 30.0f, 64.0f, 12.0f), juce::Justification::topLeft);

    juce::String caption = u8 ("accents on the time steps, one bar per row (the vertical lines close the time cycles)  ·  "
                               "below, the last 2 seconds with the detected hits");
    if (! running) caption << (prm.run ? u8 ("  ·  waiting for start") : u8 ("  ·  Start off"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (AccentiProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback()
{
    const auto& e = proc.getEngine();
    const int step = e.viewStep(), ac = e.viewAccentStep();
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto a = proc.getUiAccents();
    juce::String sig;
    sig << t.size << "|" << a.size << "|" << (int) cp.run;
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < a.size; ++i) sig << accenti::symbolOf (a.steps[(size_t) i]);
    if (step != lastStep || ac != lastAccent || sig != signature || e.isRunning() != lastRunning)
    { lastStep = step; lastAccent = ac; signature = sig; lastRunning = e.isRunning(); repaint(); }
}

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto a = proc.getUiAccents();
    lastStep = proc.getEngine().viewStep();
    lastAccent = proc.getEngine().viewAccentStep();
    const float alpha = proc.getEngine().isRunning() ? 1.0f : 0.45f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto leftCol = plot.removeFromLeft (64.0f);
    auto timesBox = plot.removeFromTop (24.0f);
    plot.removeFromTop (8.0f);
    auto accBox = plot.withHeight (std::min (plot.getHeight(), 28.0f));

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("times", leftCol.withY (timesBox.getY()).withHeight (timesBox.getHeight()), juce::Justification::centredLeft);
    g.drawText ("accents", leftCol.withY (accBox.getY()).withHeight (accBox.getHeight()), juce::Justification::centredLeft);

    if (t.size > 0)
    {
        const double total = accenti::timesSum16 (t);
        double acc = 0.0;
        g.setFont (juce::FontOptions (10.5f));
        for (int i = 0; i < t.size; ++i)
        {
            const auto& st = t.steps[(size_t) i];
            const float x0 = timesBox.getX() + timesBox.getWidth() * (float) (acc / total);
            const float x1 = timesBox.getX() + timesBox.getWidth() * (float) ((acc + st.len16) / total);
            acc += st.len16;
            auto cell = juce::Rectangle<float> (x0, timesBox.getY(), x1 - x0, timesBox.getHeight()).reduced (1.5f, 0.0f);
            if (st.rest) { g.setColour (errorColour.withAlpha (0.45f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
            else { g.setColour (sliderCol.withAlpha (alpha)); g.fillRoundedRectangle (cell, 3.0f); }
            g.setColour (textColour.withAlpha (0.8f * alpha));
            g.drawFittedText (u8 (accenti::formatSixteenths (st.len16)) + (st.rest ? " s" : ""), cell.toNearestInt(), juce::Justification::centred, 1, 0.6f);
            if (i == lastStep) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    if (a.size > 0)
    {
        const float cw = accBox.getWidth() / (float) a.size;
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        for (int i = 0; i < a.size; ++i)
        {
            const int ac = (int) a.steps[(size_t) i];
            auto cell = juce::Rectangle<float> (accBox.getX() + cw * i, accBox.getY(), cw, accBox.getHeight()).reduced (1.5f, 0.0f);
            g.setColour (colourOf (ac).withAlpha ((ac == 2 ? 0.25f : 0.45f) * alpha));
            g.fillRoundedRectangle (cell, 3.0f);
            g.setColour (textColour.withAlpha (0.9f * alpha));
            g.drawFittedText (u8 (accenti::symbolOf ((accenti::Accent) ac)), cell.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.5f);
            if (i == lastAccent) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    juce::String caption;
    if (t.size > 0)
    {
        int rests = 0;
        for (int i = 0; i < t.size; ++i) if (t.steps[(size_t) i].rest) ++rests;
        caption << u8 ("time cycle ") << u8 (accenti::formatSixteenths (accenti::timesSum16 (t))) << "/16 in " << t.size << (t.size == 1 ? u8 (" step") : u8 (" steps"));
        if (rests > 0) caption << " (" << rests << (rests == 1 ? u8 (" muted)") : u8 (" muted)"));
    }
    caption << "  ·  " << a.size << (a.size == 1 ? u8 (" accent") : u8 (" accents"));
    const auto ci = cycleInfo (t, a);
    if (ci.nonRestPerCycle == 0) caption << u8 (", all steps are muted");
    else if (ci.period > 1) caption << u8 (", the two rows line up again every ") << ci.period << u8 (" time cycles");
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

// ---------------------------------------------------------------- AccentiEditor

AccentiEditor::AccentiEditor (AccentiProcessor& p)
    : AudioProcessorEditor (&p), proc (p), waveView (p), patternView (p)
{
    const char* ids[3] = { "strong", "weak", "normal" };
    for (int i = 0; i < 3; ++i)
    {
        const juce::String id (ids[i]);
        setupSlider (attack[(size_t) i], "attacco_" + id, "Attack");
        setupSlider (tail[(size_t) i], "coda_" + id, "Tail");
        setupSlider (length[(size_t) i], "lunghezza_" + id, "Length");
    }
    setupSlider (threshold, "soglia", "Threshold");
    setupSlider (attackTime, "durataAttacco", "Attack time");
    setupCombo (precision, "precisione", "Precision");
    setupSlider (mix, "mix", "Mix");
    setupSlider (volume, "volume", "Volume");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (timesRow, "Times", timesReminder);
    setupRow (accentsRow, "Accents", accentsReminder);

    for (auto* l : { &shapeNote, &runNote })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setBorderSize ({ 0, 2, 0, 2 });
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (*l);
    }
    shapeNote.setText (u8 ("Attack: gain of the start of the hit, for the attack time. Tail: gain of the rest. "
                           "Length: closes the hit after that time, free leaves it whole. "
                           "Threshold: how much the sound must rise to count as a hit. "
                           "Precision: 2 ms look-ahead, the attack is caught from the first sample."),
                       juce::dontSendNotification);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    accenti::fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.3)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    addAndMakeVisible (waveView);
    addAndMakeVisible (patternView);
    setSize (editorW, editorH);
    reloadTexts();
    timerCallback();
    startTimerHz (10);
}

AccentiEditor::~AccentiEditor() = default;

void AccentiEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void AccentiEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void AccentiEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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
    r.reminder.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (r.reminder);
    addAndMakeVisible (r.translation);
}

void AccentiEditor::applyRow (TextRow& r)
{
    const bool ok = &r == &timesRow ? proc.setTimesText (r.editor.getText()) : proc.setAccentsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void AccentiEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    accentsRow.editor.setText (proc.getAccentsText(), false);
    for (auto* r : { &timesRow, &accentsRow }) r->editor.applyColourToAllText (textColour);
    seenTexts = proc.textsVersion();
    translateAll();
}

void AccentiEditor::translateAll()
{
    auto tt = accenti::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        accenti::TimeLine tl;
        if (accenti::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + accenti::formatSixteenths (accenti::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));

    auto ta = accenti::describeAccents (accentsRow.editor.getText().toStdString());
    if (ta.empty()) ta.push_back ({ "", false, "empty row: write at least one accent, for example >" });
    accentsRow.translation.setTokens (std::move (ta));
}

void AccentiEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    }
    const auto cp = proc.currentParams();

    juce::String rn;
    if (! cp.run) rn = u8 ("Start off: the dry sound passes, with only the volume. The accents fade in 5 ms.");
    else rn = u8 ("Each hit takes the accent of the step it falls in. A hit up to 30 ms before a step counts for that step. "
                  "In s steps the sound is muted.");
    if (rn != seenRunNote) { runNote.setText (rn, juce::dontSendNotification); seenRunNote = rn; }
    repaint (getWidth() - 296, 10, 280, 30);
}

void AccentiEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Accents", 16, 10, 110, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " ACCENTI_VERSION_LABEL " · built " ACCENTI_BUILD_DATE), 112, 16, 240, 20, juce::Justification::centredLeft);
    const bool prec = proc.currentParams().precision;
    g.drawText (prec ? u8 ("latency 2 ms (precision on)") : u8 ("latency 0 ms"), getWidth() - 296, 16, 280, 20,
                juce::Justification::centredRight);

    for (int i = 0; i < 3; ++i)
    {
        const int y = yS + i * rowStep + labelH;
        g.setColour (colourOf (i));
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText (u8 (accenti::symbolOf ((accenti::Accent) i)), 16, y, 20, controlH, juce::Justification::centred);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (wordOf (i), 40, y, 56, controlH, juce::Justification::centredLeft);
    }
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("over time", 16, yView - 18, 84, 16, juce::Justification::centredLeft);
    g.drawText ("start",     16, yC + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("rows",     16, yLines + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void AccentiEditor::resized()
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

    for (int i = 0; i < 3; ++i)
    {
        const int y = yS + i * rowStep;
        place (attack[(size_t) i].label, attack[(size_t) i].slider, 0, y);
        place (tail[(size_t) i].label, tail[(size_t) i].slider, 1, y);
        place (length[(size_t) i].label, length[(size_t) i].slider, 2, y);
    }
    place (threshold.label, threshold.slider, 3, yS);
    place (attackTime.label, attackTime.slider, 4, yS);
    place (precision.label, precision.box, 3, yS + rowStep);
    place (mix.label, mix.slider, 4, yS + rowStep);
    place (volume.label, volume.slider, 3, yS + 2 * rowStep);
    shapeNote.setBounds (left, yNote + 2, right - left, 34);

    waveView.setBounds (16, yView, getWidth() - 32, viewH);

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
    placeRow (accentsRow, 2, 3);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    presetLabel.setBounds (362, 12, 60, 24);
    presetBox.setBounds (428, 12, 230, 24);
}
