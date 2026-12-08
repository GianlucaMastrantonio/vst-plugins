#include "PluginEditor.h"

#include <cmath>

#ifndef ECO_BUILD_DATE
 #define ECO_BUILD_DATE ""
#endif

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour okColour    { 0xff6bbf7a };
    const juce::Colour errorColour { 0xffd9534f };
    const juce::Colour sliderCol   { 0xff2f5683 };
    const juce::Colour tapeCol     { 0xff4a3f31 };
    const juce::Colour headOff     { 0xff3a3f47 };
    const juce::Colour recordCol   { 0xffb8554f };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yA = 50, yB = 112;
    constexpr int yTape = 174, tapeH = 150;
    constexpr int yC = yTape + tapeH + 12;
    constexpr int yD = yC + 62;
    constexpr int yLines = yD + 84, linesH = 196;
    constexpr int yPat = yLines + linesH, patH = 118;
    constexpr int editorW = 900, editorH = yPat + patH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }
    juce::String sixteenths (double v) { return u8 (eco::formatSixteenths (v)) + "/16"; }

    juce::String msText (double ms)
    {
        if (ms >= 10.0) return juce::String (juce::roundToInt (ms)) + " ms";
        return comma (ms, 1) + " ms";
    }

    // Tempo della testina 1 in ms con i parametri attuali e il tempo dell'host.
    double head1Ms (const eco::Params& p, double bpm)
    {
        if (p.mode == eco::TimeMode::ms) return p.timeMs;
        return p.time16 * 60000.0 / std::max (1.0, bpm) / 4.0;
    }

    int switchMask (const eco::Params& p)
    {
        int m = 0;
        for (int k = 0; k < eco::numHeads; ++k) if (p.heads[k]) m |= 1 << k;
        return m;
    }

    // Testine accese adesso: dalla riga se e' in funzione, altrimenti dagli interruttori.
    int maskNow (const EcoProcessor& proc, const eco::Params& p)
    {
        const auto& e = proc.getEngine();
        if (proc.getUiTimes().size > 0 && e.viewStep() >= 0) return e.viewMask();
        return switchMask (p);
    }

    struct Seg { double start16, len16; int mask; bool rest; };

    // I passi del ciclo comune delle due righe (al massimo 64/16 e 256 passi).
    std::vector<Seg> combinedSegments (const eco::TimeLine& t, const eco::HeadsLine& h, int switches, double& total16, double& shown16)
    {
        std::vector<Seg> out;
        total16 = eco::combinedCycle16 (t, h);
        shown16 = 0.0;
        if (t.size <= 0) return out;
        double pos = 0.0;
        long long nonRest = 0;
        while (pos < total16 - 1e-9 && pos < 64.0 - 1e-9 && out.size() < 256)
        {
            for (int i = 0; i < t.size && pos < 64.0 - 1e-9 && out.size() < 256; ++i)
            {
                const auto& st = t.steps[(size_t) i];
                int m = 0;
                if (! st.rest) m = h.size > 0 ? h.masks[(size_t) (nonRest % h.size)] : switches;
                out.push_back ({ pos, st.len16, m, st.rest });
                if (! st.rest) ++nonRest;
                pos += st.len16;
            }
        }
        shown16 = pos;
        return out;
    }
}

// ---------------------------------------------------------------- TapeView

TapeView::TapeView (EcoProcessor& p) : proc (p)
{
    lastTick = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

void TapeView::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const double dt = juce::jlimit (0.0, 200.0, now - lastTick);
    lastTick = now;
    // Le tacche del nastro vanno dalla registrazione alla testina 1 in un Tempo.
    const auto p = proc.currentParams();
    const double t1 = std::max (5.0, head1Ms (p, proc.hostBpm()));
    scroll += dt / t1;
    scroll -= std::floor (scroll);
    repaint();
}

void TapeView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto p = proc.currentParams();
    const auto& eng = proc.getEngine();
    const double bpm = proc.hostBpm();
    const double t1 = head1Ms (p, bpm);
    const int mask = maskNow (proc, p);
    const bool fromLine = proc.getUiTimes().size > 0 && eng.viewStep() >= 0;

    // ---- nastro e testine (a sinistra)
    auto left = area.withWidth (area.getWidth() * 0.62f).reduced (14.0f, 10.0f);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("the tape runs to the right · R records · 1, 2, 3 read · on in orange")
                    + (fromLine ? u8 (" (from the row)") : u8 (" (from the switches)")),
                left.withHeight (16.0f), juce::Justification::centredLeft);

    const float xR = left.getX() + 18.0f;
    const float unit = (left.getRight() - 24.0f - xR) / 3.0f;
    const float tapeY = left.getY() + 58.0f, tapeHh = 16.0f;
    g.setColour (tapeCol);
    g.fillRect (juce::Rectangle<float> (left.getX(), tapeY, left.getWidth(), tapeHh));
    g.setColour (tapeCol.brighter (0.35f));
    g.drawHorizontalLine ((int) tapeY, left.getX(), left.getRight());
    g.drawHorizontalLine ((int) (tapeY + tapeHh), left.getX(), left.getRight());
    // tacche che scorrono alla velocita' del nastro (una tacca ogni mezzo Tempo)
    g.setColour (tapeCol.brighter (0.6f).withAlpha (0.6f));
    for (int i = -2; i < 12; ++i)
    {
        const float x = xR + unit * 0.5f * ((float) i + (float) scroll * 2.0f - 2.0f * std::floor ((float) scroll));
        if (x > left.getX() && x < left.getRight())
            g.drawVerticalLine ((int) x, tapeY + 3.0f, tapeY + tapeHh - 3.0f);
    }

    auto drawHead = [&] (float x, const juce::String& name, juce::Colour fill, bool lit)
    {
        const juce::Rectangle<float> r (x - 15.0f, tapeY + tapeHh, 30.0f, 32.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (lit ? accent.brighter (0.4f) : dimText.withAlpha (0.6f));
        g.drawRoundedRectangle (r, 4.0f, 1.0f);
        g.setColour (lit ? juce::Colours::black : textColour);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (name, r, juce::Justification::centred);
        if (lit)
        {
            g.setColour (accent.withAlpha (0.25f));
            g.fillEllipse (r.expanded (8.0f, 6.0f).translated (0.0f, -6.0f));
        }
    };

    drawHead (xR, "R", recordCol, false);
    for (int k = 0; k < eco::numHeads; ++k)
    {
        const float x = xR + unit * (float) eco::headRatio (k);
        const bool lit = (mask >> k) & 1;
        drawHead (x, juce::String (k + 1), lit ? accent : headOff, lit);
        const double ms = t1 * eco::headRatio (k);
        g.setColour (lit ? textColour : dimText);
        g.setFont (juce::FontOptions (12.5f, lit ? juce::Font::bold : juce::Font::plain));
        const auto top = p.mode == eco::TimeMode::sixteenths ? sixteenths (p.time16 * eco::headRatio (k)) : u8 ("× ") + juce::String (k + 1);
        g.drawText (top, juce::Rectangle<float> (x - 60.0f, tapeY - 34.0f, 120.0f, 16.0f), juce::Justification::centred);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (msText (ms), juce::Rectangle<float> (x - 60.0f, tapeY - 18.0f, 120.0f, 16.0f), juce::Justification::centred);
    }
    // distanze
    g.setColour (dimText.withAlpha (0.5f));
    const float yd = tapeY + tapeHh + 44.0f;
    for (int k = 0; k < eco::numHeads; ++k)
    {
        const float xa = xR + unit * (float) k, xb = xR + unit * (float) (k + 1);
        g.drawHorizontalLine ((int) yd, xa + 4.0f, xb - 4.0f);
        g.drawVerticalLine ((int) xa + 4, yd - 3.0f, yd + 3.0f);
        g.drawVerticalLine ((int) xb - 4, yd - 3.0f, yd + 3.0f);
    }
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("equal spacing: the heads read after 1, 2 and 3 times the Time"),
                juce::Rectangle<float> (left.getX(), yd + 4.0f, left.getWidth(), 16.0f), juce::Justification::centred);

    // ---- retroazione e livello (a destra)
    auto right = area.withTrimmedLeft (area.getWidth() * 0.62f).reduced (14.0f, 10.0f);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("feedback", right.withHeight (16.0f), juce::Justification::centredLeft);
    const float fb = (float) p.feedback;
    auto bar = juce::Rectangle<float> (right.getX(), right.getY() + 20.0f, right.getWidth(), 16.0f);
    auto xOf = [&] (float v) { return bar.getX() + bar.getWidth() * v / (float) eco::maxFeedback; };
    g.setColour (headOff);
    g.fillRect (bar);
    g.setColour (errorColour.withAlpha (0.22f));
    g.fillRect (juce::Rectangle<float> (xOf (1.0f), bar.getY(), bar.getRight() - xOf (1.0f), bar.getHeight()));
    g.setColour (fb > 1.0f ? errorColour : sliderCol.brighter (0.3f));
    g.fillRect (bar.withWidth (xOf (fb) - bar.getX()));
    g.setColour (textColour);
    g.drawVerticalLine ((int) xOf (1.0f), bar.getY() - 3.0f, bar.getBottom() + 3.0f);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("0", juce::Rectangle<float> (bar.getX(), bar.getBottom() + 2.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("100%", juce::Rectangle<float> (xOf (1.0f) - 20.0f, bar.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred);
    g.setColour (errorColour.withAlpha (0.9f));
    g.drawText (u8 ("above 100%: self-oscillation"), juce::Rectangle<float> (bar.getX(), bar.getY() - 15.0f, bar.getWidth(), 12.0f),
                juce::Justification::centredRight);

    // livello sul nastro, da -60 a 0 dB
    const float lev = eng.viewLevel();
    const float levDb = lev > 1e-6f ? 20.0f * std::log10 (lev) : -100.0f;
    auto meter = bar.translated (0.0f, 52.0f).withHeight (10.0f);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("level on tape ") + (levDb > -99.0f ? comma (levDb, 1) + " dB" : u8 ("-∞")),
                meter.translated (0.0f, -16.0f).withHeight (14.0f), juce::Justification::centredLeft);
    g.setColour (headOff);
    g.fillRect (meter);
    const float frac = juce::jlimit (0.0f, 1.0f, (levDb + 60.0f) / 60.0f);
    g.setColour (levDb > -1.5f ? errorColour : okColour.withAlpha (0.8f));
    g.fillRect (meter.withWidth (meter.getWidth() * frac));

    // stato a parole
    juce::String s;
    juce::Colour sc = dimText;
    const bool oscillating = fb > 1.0f && levDb > -30.0f;
    if (! p.run)
        s = u8 ("Start off: the input is closed, the feedback drops to at most 90% and the repeats die out.");
    else if (oscillating)
    {
        s = u8 ("Self-oscillating: the sound circulates on its own, held by the tape saturation and limiter. Below 100% it calms down.");
        sc = errorColour;
    }
    else if (fb > 1.0f)
    {
        s = u8 ("Above 100%: every pass is louder than the previous one, up to the tape saturation and limiter.");
        sc = accent;
    }
    else if (fb <= 0.001f)
        s = u8 ("Feedback 0: one repeat per active head (with a single head it is slapback).");
    else
    {
        const int n = fb >= 0.9999f ? 999 : (int) std::ceil (std::log (1e-3) / std::log ((double) fb));
        s = u8 ("Every pass loses ") + comma (-20.0 * std::log10 ((double) fb), 1) + u8 (" dB: about ") + juce::String (n)
            + u8 (" passes above -60 dB, fewer with a dark tone.");
    }
    g.setColour (sc);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (s, meter.translated (0.0f, 18.0f).withHeight (48.0f).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (EcoProcessor& p) : proc (p) { startTimerHz (15); }

void PatternView::timerCallback() { repaint(); }

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto p = proc.currentParams();
    const auto times = proc.getUiTimes();
    const auto heads = proc.getUiHeads();
    const int sw = switchMask (p);

    auto inner = area.reduced (12.0f, 8.0f);
    g.setFont (juce::FontOptions (12.0f));
    if (times.size <= 0)
    {
        g.setColour (dimText);
        g.drawText (u8 ("heads row over time"), inner.withHeight (16.0f), juce::Justification::centredLeft);
        g.setColour (textColour.withAlpha (0.8f));
        g.drawText (u8 ("times row empty: the switches apply, ") + u8 (eco::headsName (sw)),
                    inner, juce::Justification::centred);
        return;
    }

    double total16 = 0.0, shown16 = 0.0;
    const auto segs = combinedSegments (times, heads, sw, total16, shown16);
    if (segs.empty() || shown16 <= 0.0) return;

    g.setColour (dimText);
    juce::String cap = u8 ("heads row over time · the two rows restart together every ") + sixteenths (total16);
    if (shown16 < total16 - 1e-9) cap << u8 (" (here the first ") << sixteenths (shown16) << ")";
    g.drawText (cap, inner.withHeight (16.0f), juce::Justification::centredLeft);

    auto plot = inner.withTrimmedTop (20.0f).withTrimmedBottom (14.0f).withTrimmedLeft (22.0f);
    const float laneH = plot.getHeight() / 3.0f;
    auto xOf = [&] (double t16) { return plot.getX() + plot.getWidth() * (float) (t16 / shown16); };

    // corsie e nomi
    for (int k = 0; k < eco::numHeads; ++k)
    {
        g.setColour (dimText);
        g.drawText (juce::String (k + 1), juce::Rectangle<float> (inner.getX(), plot.getY() + laneH * k, 18.0f, laneH), juce::Justification::centred);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (juce::Rectangle<float> (plot.getX(), plot.getY() + laneH * k + 1.0f, plot.getWidth(), laneH - 2.0f));
    }
    // griglia dei sedicesimi
    if (shown16 <= 64.0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (double t = 1.0; t < shown16; t += 1.0) g.drawVerticalLine ((int) xOf (t), plot.getY(), plot.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        for (double t = 4.0; t < shown16; t += 4.0) g.drawVerticalLine ((int) xOf (t), plot.getY(), plot.getBottom());
    }
    for (const auto& s : segs)
    {
        const float x0 = xOf (s.start16), x1 = xOf (s.start16 + s.len16);
        if (s.rest || s.mask == 0)
        {
            g.setColour (dimText.withAlpha (0.35f));
            g.drawText ("s", juce::Rectangle<float> (x0, plot.getY(), x1 - x0, plot.getHeight()), juce::Justification::centred);
        }
        for (int k = 0; k < eco::numHeads; ++k)
            if ((s.mask >> k) & 1)
            {
                g.setColour (accent.withAlpha (0.85f));
                g.fillRoundedRectangle (juce::Rectangle<float> (x0 + 1.0f, plot.getY() + laneH * k + 3.0f, juce::jmax (1.0f, x1 - x0 - 2.0f), laneH - 6.0f), 2.0f);
            }
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawVerticalLine ((int) x0, plot.getY(), plot.getBottom());
    }

    // posizione attuale
    const auto& e = proc.getEngine();
    const int step = e.viewStep();
    if (step >= 0 && step < times.size)
    {
        int nonRest = 0;
        std::vector<int> before ((size_t) times.size + 1, 0);
        std::vector<double> offs ((size_t) times.size + 1, 0.0);
        for (int i = 0; i < times.size; ++i)
        {
            before[(size_t) i] = nonRest;
            offs[(size_t) i + 1] = offs[(size_t) i] + times.steps[(size_t) i].len16;
            if (! times.steps[(size_t) i].rest) ++nonRest;
        }
        const double sum = offs[(size_t) times.size];
        const long long nCycles = std::max (1LL, (long long) std::llround (total16 / std::max (1e-9, sum)));
        long long cyc = nonRest > 0 ? (e.viewNonRest() - before[(size_t) step]) / nonRest : 0;
        cyc %= nCycles;
        if (cyc < 0) cyc += nCycles;
        const double pos = (double) cyc * sum + offs[(size_t) step] + e.viewStepFrac() * times.steps[(size_t) step].len16;
        if (pos <= shown16)
        {
            g.setColour (textColour);
            const float x = xOf (pos);
            g.drawVerticalLine ((int) x, plot.getY() - 2.0f, plot.getBottom() + 2.0f);
        }
    }

    g.setColour (dimText);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("0", juce::Rectangle<float> (plot.getX(), plot.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText (sixteenths (shown16), juce::Rectangle<float> (plot.getRight() - 120.0f, plot.getBottom() + 1.0f, 120.0f, 12.0f),
                juce::Justification::centredRight);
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

// ---------------------------------------------------------------- EcoEditor

EcoEditor::EcoEditor (EcoProcessor& p)
    : AudioProcessorEditor (&p), proc (p), tapeView (p), patternView (p)
{
    setupCombo (mode, "timeMode", "Time in");
    setupSlider (timeMs, "timeMs", "Time in ms");
    setupCombo (time16, "time16", "Time in sixteenths");
    setupCombo (head1, "head1", "Head 1");
    setupCombo (head2, "head2", "Head 2");
    setupCombo (head3, "head3", "Head 3");
    setupSlider (feedback, "feedback", "Feedback");
    setupSlider (wow, "wow", "Wow and flutter");
    setupSlider (randomness, "randomness", u8 ("Randomness"));
    setupSlider (saturation, "saturation", "Saturation");
    setupSlider (tone, "tone", "Tone");
    setupSlider (mix, "mix", "Mix (dry / echo)");
    setupSlider (out, "out", "Volume");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (timesRow, "Times (/16)", u8 ("numbers = sixteenths of each step  ·  1/2 fractions  ·  t triplet  ·  s no head for that step"));
    setupRow (headsRow, "Heads", u8 ("1, 2, 3 heads on in the step  ·  1+3 several heads together  ·  s no head  ·  empty rows: the switches apply"));

    for (auto* l : { &timeNote, &runNote, &counter }) setupNote (*l);
    counter.setFont (juce::FontOptions (12.5f));

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    ecopresets::fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.3)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    addAndMakeVisible (tapeView);
    addAndMakeVisible (patternView);
    setSize (editorW, editorH);
    reloadTexts();
    timerCallback();
    startTimerHz (10);
}

EcoEditor::~EcoEditor() = default;

void EcoEditor::setupNote (juce::Label& l)
{
    l.setColour (juce::Label::textColourId, dimText);
    l.setFont (juce::FontOptions (12.0f));
    l.setBorderSize ({ 0, 2, 0, 2 });
    l.setJustificationType (juce::Justification::topLeft);
    l.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (l);
}

void EcoEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void EcoEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void EcoEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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

void EcoEditor::applyRow (TextRow& r)
{
    const bool ok = &r == &timesRow ? proc.setTimesText (r.editor.getText()) : proc.setHeadsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
    translateAll();
}

void EcoEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    headsRow.editor.setText (proc.getHeadsText(), false);
    for (auto* r : { &timesRow, &headsRow }) r->editor.applyColourToAllText (textColour);
    seenTexts = proc.textsVersion();
    translateAll();
}

void EcoEditor::translateAll()
{
    const auto timesText = timesRow.editor.getText().toStdString();
    const auto headsText = headsRow.editor.getText().toStdString();
    eco::TimeLine tl;
    eco::HeadsLine hl;
    const bool tOk = eco::parseTimes (timesText, tl);
    const bool hOk = eco::parseHeads (headsText, hl);

    auto tt = eco::describeTimes (timesText);
    if (tt.empty()) tt.push_back ({ "", true, "empty row: the head switches apply" });
    else if (tOk && tl.size > 0) tt.push_back ({ "", true, "cycle " + eco::formatSixteenths (eco::timesSum16 (tl)) + "/16" });
    timesRow.translation.setTokens (std::move (tt));

    auto th = eco::describeHeads (headsText);
    if (th.empty()) th.push_back ({ "", true, "empty row: the switches apply at every step" });
    headsRow.translation.setTokens (std::move (th));

    // Riassunto delle due righe, come le capisce il plugin adesso.
    const auto ut = proc.getUiTimes();
    const auto uh = proc.getUiHeads();
    juce::String c;
    juce::Colour col = okColour;
    if (ut.size <= 0 && uh.size <= 0)
    {
        c = u8 ("empty rows: the switches apply");
        col = dimText;
    }
    else if (ut.size <= 0)
    {
        c = u8 ("the heads row is not used without the times row: the switches apply");
        col = accent;
    }
    else
    {
        int nonRest = 0;
        for (int i = 0; i < ut.size; ++i) if (! ut.steps[(size_t) i].rest) ++nonRest;
        const auto dot = u8 (" · ");
        c = u8 ("time cycle ") + sixteenths (eco::timesSum16 (ut)) + dot + juce::String (ut.size)
            + (ut.size == 1 ? u8 (" step") : u8 (" steps")) + " (" + juce::String (nonRest) + u8 (" with heads)");
        if (uh.size <= 0) c << dot << u8 ("heads row empty: the switches apply in the steps");
        else
            c << dot << juce::String (uh.size) << (uh.size == 1 ? u8 (" head entry") : u8 (" head entries")) << dot
              << u8 ("the two rows restart together every ") << sixteenths (eco::combinedCycle16 (ut, uh));
    }
    if (! tOk || ! hOk)
    {
        c = u8 ("row with nothing valid: the previous one stays · ") + c;
        col = errorColour;
    }
    counter.setText (c, juce::dontSendNotification);
    counter.setColour (juce::Label::textColourId, col);
}

void EcoEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    }
    const auto p = proc.currentParams();
    const bool ms = p.mode == eco::TimeMode::ms;
    timeMs.slider.setEnabled (ms);
    timeMs.slider.setAlpha (ms ? 1.0f : 0.45f);
    time16.box.setEnabled (! ms);
    time16.box.setAlpha (ms ? 0.45f : 1.0f);

    const double bpm = proc.hostBpm();
    const double t1 = head1Ms (p, bpm);
    juce::String tn;
    if (ms)
        tn = u8 ("Heads at ") + msText (t1) + ", " + msText (2.0 * t1) + " and " + msText (3.0 * t1)
             + u8 (" (1 : 2 : 3). Slapback: one head, feedback 0, from 80 to 150 ms.");
    else
        tn = u8 ("Heads at ") + sixteenths (p.time16) + ", " + sixteenths (2.0 * p.time16) + " and " + sixteenths (3.0 * p.time16)
             + u8 (": at ") + comma (bpm, std::abs (bpm - std::round (bpm)) < 1e-6 ? 0 : 1) + u8 (" BPM they are ") + msText (t1) + ", " + msText (2.0 * t1)
             + " and " + msText (3.0 * t1) + ".";
    if (timeNote.getText() != tn) timeNote.setText (tn, juce::dontSendNotification);

    juce::String rn;
    if (! p.run)
        rn = u8 ("Start off: the input no longer goes onto the tape, the repeats die out on their own (feedback at most 90%) and the dry signal passes whole.");
    else
    {
        const juce::String q = p.startQuant == eco::StartQuant::none ? u8 ("immediately")
                             : p.startQuant == eco::StartQuant::sixteenth ? u8 ("from the next sixteenth") : u8 ("from the next bar");
        rn = u8 ("Start on: when you switch it on the input goes onto the tape ") + q + u8 (". The heads row follows ")
             + (p.refStart ? u8 ("the moment of the start.") : u8 ("the song's grid."));
    }
    if (runNote.getText() != rn) runNote.setText (rn, juce::dontSendNotification);
}

void EcoEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Echo", 16, 10, 60, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " ECO_VERSION_LABEL " · built " ECO_BUILD_DATE), 64, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("tape echo · latency 0 ms"), getWidth() - 266, 16, 250, 20, juce::Justification::centredRight);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("time",   16, yA + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("heads", 16, yB + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("tape",  16, yC + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("output",  16, yD + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("rows",   16, yLines + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void EcoEditor::resized()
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
    place (timeMs.label, timeMs.slider, 1, yA);
    place (time16.label, time16.box, 2, yA);
    timeNote.setBounds (colX (3), yA + 4, spanW (2), 44);

    place (head1.label, head1.box, 0, yB);
    place (head2.label, head2.box, 1, yB);
    place (head3.label, head3.box, 2, yB);
    place (feedback.label, feedback.slider, 3, yB, 2);

    tapeView.setBounds (16, yTape, getWidth() - 32, tapeH);

    place (wow.label, wow.slider, 0, yC);
    place (randomness.label, randomness.slider, 1, yC);
    place (saturation.label, saturation.slider, 2, yC);
    place (tone.label, tone.slider, 3, yC, 2);

    place (mix.label, mix.slider, 0, yD);
    place (out.label, out.slider, 1, yD);
    place (run.label, run.box, 2, yD);
    place (startQuant.label, startQuant.box, 3, yD);
    place (reference.label, reference.box, 4, yD);
    runNote.setBounds (colX (0), yD + labelH + controlH + 4, spanW (5), 32);

    const int yRem = yLines + labelH + controlH + 3, yTr = yRem + 32;
    auto placeRow = [&] (TextRow& r, int col, int span)
    {
        place (r.label, r.editor, col, yLines, span);
        r.reminder.setBounds (colX (col), yRem, spanW (span), 30);
        r.translation.setBounds (colX (col) + 2, yTr, spanW (span) - 2, linesH - (yTr - yLines) - 24);
    };
    placeRow (timesRow, 0, 2);
    placeRow (headsRow, 2, 3);
    counter.setBounds (colX (0), yLines + linesH - 20, spanW (5), 18);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    presetLabel.setBounds (330, 12, 54, 24);
    presetBox.setBounds (388, 12, 240, 24);
}
