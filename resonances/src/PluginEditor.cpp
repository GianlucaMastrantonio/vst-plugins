#include "PluginEditor.h"

#ifndef RISONANZE_BUILD_DATE
 #define RISONANZE_BUILD_DATE ""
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

    constexpr int labelH = 18, controlH = 26;
    constexpr int yA = 50, yB = 112;
    constexpr int yNotes = 176, notesH = 186;
    constexpr int yC = yNotes + notesH + 12;
    constexpr int yLines = yC + 62, linesH = 172;
    constexpr int yPat = yLines + linesH, patH = 100;
    constexpr int editorW = 960, editorH = yPat + patH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }

    juce::String hzText (double f)
    {
        if (f >= 1000.0) return comma (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz";
        if (f >= 100.0) return juce::String (juce::roundToInt (f)) + " Hz";
        return comma (f, 1) + " Hz";
    }

    juce::String chordText (const riso::Chord& c)
    {
        juce::String s;
        if (c.glide) s << "~";
        for (int i = 0; i < c.size; ++i)
        {
            if (i) s << "+";
            s << u8 (riso::noteName (c.midi[(size_t) i], c.flat[(size_t) i]));
        }
        return s;
    }

    bool isBlack (int midi) { const int pc = ((midi % 12) + 12) % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }

    const juce::String timesReminder = u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  s silent step: no new excitation, what is ringing dies out on its own, e.g. 4s");
    const juce::String chordsReminder = u8 ("C D E F G A B (or Do Re Mi Fa Sol La Si)  ·  then # or b  ·  then the octave, A3 = 440 Hz  ·  "
                                            "+ chord up to 4 notes, e.g. C3+Eb3+G3  ·  ~ glides in from the previous note, e.g. ~E3");
}

// ---------------------------------------------------------------- NotesView

NotesView::NotesView (RisonanzeProcessor& p) : proc (p) { startTimerHz (30); }

void NotesView::timerCallback() { repaint(); }

void NotesView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();
    const auto chords = proc.getUiChords();

    struct Sounding { int midi; float level; bool current; float hz; };
    std::vector<Sounding> sounding;
    for (int i = 0; i < riso::maxSlots; ++i)
    {
        const auto v = eng.viewSlot (i);
        if (v.midi >= 0 && (v.current || v.level > 1e-5f)) sounding.push_back ({ v.midi, v.level, v.current, v.hz });
    }
    std::sort (sounding.begin(), sounding.end(), [] (const Sounding& a, const Sounding& b) { return a.current < b.current; });
    float maxLevel = 1e-4f;
    for (auto& s : sounding) maxLevel = std::max (maxLevel, s.level);
    auto strength = [&] (const Sounding& s)
    {
        const float db = 20.0f * std::log10 (std::max (1e-6f, s.level / maxLevel));
        return juce::jlimit (0.0f, 1.0f, 1.0f + db / 48.0f);
    };

    // ---- estensione della tastiera: tutte le note della riga, almeno tre ottave
    int lo = 127, hi = 0;
    for (int i = 0; i < chords.size; ++i)
        for (int k = 0; k < chords.steps[(size_t) i].size; ++k)
        { lo = std::min (lo, chords.steps[(size_t) i].midi[(size_t) k]); hi = std::max (hi, chords.steps[(size_t) i].midi[(size_t) k]); }
    for (auto& s : sounding) { lo = std::min (lo, s.midi); hi = std::max (hi, s.midi); }
    if (lo > hi) { lo = 48; hi = 72; }
    lo = (lo / 12) * 12;
    hi = (hi / 12 + 1) * 12;
    for (bool down = true; hi - lo < 36; down = ! down)
    {
        if ((down && lo >= 12) || hi >= 132) lo -= 12;
        else hi += 12;
    }
    if (hi > 132) hi = 132;

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto freqBox = inner.removeFromTop (44.0f);
    inner.removeFromTop (28.0f);
    auto kbBox = inner.withTrimmedBottom (2.0f);

    // ---- parziali su un asse delle frequenze (20 Hz - 20 kHz)
    const double fLo = 20.0, fHi = 20000.0;
    auto xOf = [&] (double f) { return freqBox.getX() + freqBox.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    g.setFont (juce::FontOptions (10.5f));
    for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xOf (f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, freqBox.getY(), freqBox.getBottom());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (f >= 1000.0 ? juce::String (juce::roundToInt (f / 1000.0)) + "k" : juce::String (juce::roundToInt (f)),
                    juce::Rectangle<float> (x - 20.0f, freqBox.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine ((int) freqBox.getBottom(), freqBox.getX(), freqBox.getRight());
    for (auto& s : sounding)
    {
        const float st = strength (s);
        if (st <= 0.0f || s.hz <= 0.0f) continue;
        const auto col = (s.current ? accent : curveCol).withAlpha (0.25f + 0.75f * st);
        g.setColour (col);
        if (prm.kind == riso::Kind::string)
        {
            for (int h = 1; h <= 64; ++h)
            {
                const double f = s.hz * h;
                if (f >= fHi) break;
                const double w = std::pow ((double) h, -(1.3 - prm.brightness));
                const float hgt = freqBox.getHeight() * (float) juce::jlimit (0.06, 1.0, w) * st;
                const float x = xOf (std::max (fLo, f));
                g.drawLine (x, freqBox.getBottom(), x, freqBox.getBottom() - hgt, h == 1 ? 2.0f : 1.2f);
            }
        }
        else
        {
            double wMax = 1e-9;
            for (int k = 0; k < riso::numBellModes; ++k) wMax = std::max (wMax, riso::bellWeight (k, prm.brightness));
            for (int k = 0; k < riso::numBellModes; ++k)
            {
                const double f = s.hz * riso::bellModes()[(size_t) k].ratio;
                if (f >= fHi || f < fLo) continue;
                const float hgt = freqBox.getHeight() * (float) juce::jlimit (0.06, 1.0, riso::bellWeight (k, prm.brightness) / wMax) * st;
                const float x = xOf (f);
                g.drawLine (x, freqBox.getBottom(), x, freqBox.getBottom() - hgt, k == 1 ? 2.0f : 1.2f);
            }
        }
    }

    // ---- tastiera
    int nWhite = 0;
    for (int m = lo; m < hi; ++m) if (! isBlack (m)) ++nWhite;
    const float ww = kbBox.getWidth() / (float) std::max (1, nWhite);
    std::vector<float> keyX ((size_t) (hi - lo + 1));
    {
        int wi = 0;
        for (int m = lo; m <= hi; ++m)
        {
            if (! isBlack (m)) { keyX[(size_t) (m - lo)] = kbBox.getX() + ww * wi; ++wi; }
            else keyX[(size_t) (m - lo)] = kbBox.getX() + ww * wi - ww * 0.32f;
        }
    }
    auto fillFor = [&] (int m) -> juce::Colour
    {
        juce::Colour c;
        bool any = false;
        for (auto& s : sounding)
            if (s.midi == m)
            {
                const float st = strength (s);
                const auto k = (s.current ? accent : curveCol).withAlpha (0.2f + 0.8f * st);
                if (! any || s.current) c = k;
                any = true;
            }
        return any ? c : juce::Colours::transparentBlack;
    };
    for (int m = lo; m < hi; ++m)
    {
        if (isBlack (m)) continue;
        auto r = juce::Rectangle<float> (keyX[(size_t) (m - lo)], kbBox.getY(), ww, kbBox.getHeight()).reduced (0.5f, 0.0f);
        g.setColour (juce::Colour (0xffc9ccd1));
        g.fillRect (r);
        const auto c = fillFor (m);
        if (! c.isTransparent()) { g.setColour (c); g.fillRect (r); }
        if (m % 12 == 0)
        {
            g.setColour (juce::Colour (0xff4a4f57));
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (u8 (riso::noteName (m)), r.withTop (r.getBottom() - 14.0f), juce::Justification::centred);
        }
    }
    for (int m = lo; m < hi; ++m)
    {
        if (! isBlack (m)) continue;
        auto r = juce::Rectangle<float> (keyX[(size_t) (m - lo)], kbBox.getY(), ww * 0.64f, kbBox.getHeight() * 0.6f);
        g.setColour (juce::Colour (0xff15171a));
        g.fillRect (r);
        const auto c = fillFor (m);
        if (! c.isTransparent()) { g.setColour (c); g.fillRect (r.reduced (1.0f)); }
    }
    // dove sta davvero la frequenza (durante le scivolate e' fra due tasti)
    for (auto& s : sounding)
    {
        if (s.hz <= 0.0f || strength (s) <= 0.0f) continue;
        const double mf = 69.0 + 12.0 * std::log2 (s.hz / 440.0);
        if (mf < lo || mf > hi) continue;
        const int m0 = (int) std::floor (mf);
        auto centreOf = [&] (int m)
        {
            if (m < lo) m = lo;
            if (m >= hi) m = hi - 1;
            return keyX[(size_t) (m - lo)] + (isBlack (m) ? ww * 0.32f : ww * 0.5f);
        };
        const float x = centreOf (m0) + (centreOf (m0 + 1) - centreOf (m0)) * (float) (mf - m0);
        g.setColour ((s.current ? accent : curveCol).withAlpha (0.4f + 0.6f * strength (s)));
        g.fillEllipse (x - 4.0f, kbBox.getY() - 10.0f, 8.0f, 8.0f);
    }

    juce::String caption = u8 ("current notes: in yellow those of the step, in blue those still ringing  ·  above, their partials");
    juce::String now;
    for (auto& s : sounding)
        if (s.current)
        {
            bool flat = false;
            const int ci = eng.viewChordStep();
            if (ci >= 0 && ci < chords.size)
                for (int k = 0; k < chords.steps[(size_t) ci].size; ++k)
                    if (chords.steps[(size_t) ci].midi[(size_t) k] == s.midi) flat = chords.steps[(size_t) ci].flat[(size_t) k];
            if (now.isNotEmpty()) now << ", ";
            now << u8 (riso::noteName (s.midi, flat)) << " " << hzText (s.hz);
        }
    if (now.isNotEmpty()) caption << "  ·  " << now;
    else if (! eng.isRunning()) caption << (prm.run ? u8 ("  ·  waiting for start") : u8 ("  ·  Start off"));
    else caption << u8 ("  ·  silent step");
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (RisonanzeProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback()
{
    const auto& e = proc.getEngine();
    const int step = e.viewStep(), chord = e.viewChordStep();
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto c = proc.getUiChords();
    juce::String sig;
    sig << t.size << "|" << c.size << "|" << (int) cp.run;
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < c.size; ++i) sig << "|" << chordText (c.steps[(size_t) i]);
    if (step != lastStep || chord != lastChord || sig != signature || e.isRunning() != lastRunning)
    { lastStep = step; lastChord = chord; signature = sig; lastRunning = e.isRunning(); repaint(); }
}

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto c = proc.getUiChords();
    lastStep = proc.getEngine().viewStep();
    lastChord = proc.getEngine().viewChordStep();
    const float alpha = proc.getEngine().isRunning() ? 1.0f : 0.45f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto leftCol = plot.removeFromLeft (52.0f);
    auto timesBox = plot.removeFromTop (24.0f);
    plot.removeFromTop (8.0f);
    auto chordBox = plot.withHeight (std::min (plot.getHeight(), 32.0f));

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("times", leftCol.withY (timesBox.getY()).withHeight (timesBox.getHeight()), juce::Justification::centredLeft);
    g.drawText ("notes", leftCol.withY (chordBox.getY()).withHeight (chordBox.getHeight()), juce::Justification::centredLeft);

    if (t.size > 0)
    {
        const double total = riso::timesSum16 (t);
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
            g.drawFittedText (u8 (riso::formatSixteenths (s.len16)) + (s.rest ? " s" : ""), cell.toNearestInt(), juce::Justification::centred, 1, 0.6f);
            if (i == lastStep) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    if (c.size > 0)
    {
        const float cw = chordBox.getWidth() / (float) c.size;
        g.setFont (juce::FontOptions (11.0f));
        for (int i = 0; i < c.size; ++i)
        {
            const auto& ch = c.steps[(size_t) i];
            auto cell = juce::Rectangle<float> (chordBox.getX() + cw * i, chordBox.getY(), cw, chordBox.getHeight()).reduced (1.5f, 0.0f);
            g.setColour (curveCol.withAlpha ((ch.size > 1 ? 0.55f : 0.35f) * alpha));
            g.fillRoundedRectangle (cell, 3.0f);
            if (ch.glide)
            {
                g.setColour (textColour.withAlpha (0.35f * alpha));
                g.drawLine (cell.getX() + 3.0f, cell.getBottom() - 4.0f, cell.getX() + std::min (24.0f, cell.getWidth() * 0.4f), cell.getBottom() - 4.0f, 1.5f);
            }
            g.setColour (textColour.withAlpha (0.9f * alpha));
            g.drawFittedText (chordText (ch), cell.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 2, 0.5f);
            if (i == lastChord) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    juce::String caption;
    if (t.size > 0)
    {
        int notes = 0, rests = 0;
        for (int i = 0; i < t.size; ++i) (t.steps[(size_t) i].rest ? rests : notes)++;
        caption << u8 ("time cycle ") << u8 (riso::formatSixteenths (riso::timesSum16 (t))) << "/16 in " << t.size << (t.size == 1 ? u8 (" step") : u8 (" steps"));
        if (rests > 0) caption << " (" << rests << (rests == 1 ? u8 (" silent)") : u8 (" silent)"));
    }
    caption << "  ·  " << c.size << (c.size == 1 ? u8 (" note or chord") : u8 (" notes or chords")) << u8 (", each row repeats on its own");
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
        // le traduzioni corte non vanno a capo nel mezzo ("passo 4/16")
        auto what = u8 (t.what);
        if (t.ok && what.length() <= 28) what = what.replaceCharacter (' ', (juce::juce_wchar) 0x00a0);
        a.append (what, t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- RisonanzeEditor

RisonanzeEditor::RisonanzeEditor (RisonanzeProcessor& p)
    : AudioProcessorEditor (&p), proc (p), notesView (p), patternView (p)
{
    setupCombo (kind, "kind", "Type");
    setupSlider (decay, "decay", "Decay");
    setupSlider (bright, "bright", "Brightness");
    setupCombo (onChange, "onChange", "On note change");
    setupSlider (glide, "glide", "Glide");
    setupSlider (input, "input", "Input");
    setupSlider (dry, "dry", "Dry");
    setupSlider (wet, "wet", "Resonance");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (timesRow, "Times", timesReminder);
    setupRow (chordsRow, "Notes", chordsReminder);

    for (auto* l : { &kindNote, &runNote })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setBorderSize ({ 0, 2, 0, 2 });
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (*l);
    }

    addAndMakeVisible (notesView);
    addAndMakeVisible (patternView);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    risonanzepresets::fillPresetBox (presetBox);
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

RisonanzeEditor::~RisonanzeEditor() = default;

void RisonanzeEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void RisonanzeEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void RisonanzeEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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

void RisonanzeEditor::applyRow (TextRow& r)
{
    const bool ok = &r == &timesRow ? proc.setTimesText (r.editor.getText()) : proc.setChordsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void RisonanzeEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    chordsRow.editor.setText (proc.getChordsText(), false);
    for (auto* r : { &timesRow, &chordsRow }) r->editor.applyColourToAllText (textColour);
    seenTexts = proc.textsVersion();
    translateAll();
}

void RisonanzeEditor::translateAll()
{
    auto tt = riso::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        riso::TimeLine tl;
        if (riso::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + riso::formatSixteenths (riso::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));

    auto tc = riso::describeChords (chordsRow.editor.getText().toStdString());
    if (tc.empty()) tc.push_back ({ "", false, "empty row: write at least one note, for example A2" });
    chordsRow.translation.setTokens (std::move (tc));
}

void RisonanzeEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
}

void RisonanzeEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    updatePreset();
    const auto cp = proc.currentParams();

    juce::String kn;
    if (cp.kind == riso::Kind::string)
        kn = u8 ("String: whole harmonics, like a plucked string. Brightness decides how long the high harmonics last "
                 "compared with the note and how much treble passes from the input.");
    else
        kn = u8 ("Bell: ten inharmonic modes. The written note is the prime, with the hum an octave below, the minor third, "
                 "the fifth and the nominal. Brightness raises the high modes.");
    if (kn != seenKindNote) { kindNote.setText (kn, juce::dontSendNotification); seenKindNote = kn; }

    juce::String rn;
    if (! cp.run) rn = u8 ("Start off: only the dry signal passes, any ringing resonance dies out on its own.");
    else rn = u8 ("The decay is the time it takes the note to drop by 60 dB. With Let ring the old notes continue, with Damp they stop in 15\u00a0ms.");
    if (rn != seenRunNote) { runNote.setText (rn, juce::dontSendNotification); seenRunNote = rn; }
}

void RisonanzeEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Resonances", 16, 10, 130, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " RISONANZE_VERSION_LABEL " · built " RISONANZE_BUILD_DATE), 132, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("latency 0 ms"), 376, 16, 120, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("resonance", 16, yA + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("levels",   16, yB + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("over time", 16, yC + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("rows",     16, yLines + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void RisonanzeEditor::resized()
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

    place (kind.label, kind.box, 0, yA);
    place (decay.label, decay.slider, 1, yA);
    place (bright.label, bright.slider, 2, yA);
    place (onChange.label, onChange.box, 3, yA);
    place (glide.label, glide.slider, 4, yA);

    place (input.label, input.slider, 0, yB);
    place (dry.label, dry.slider, 1, yB);
    place (wet.label, wet.slider, 2, yB);
    kindNote.setBounds (colX (3), yB + 2, spanW (2), 58);

    notesView.setBounds (16, yNotes, getWidth() - 32, notesH);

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
    placeRow (chordsRow, 2, 3);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
}
