#include "PluginEditor.h"

#include <numeric>

#ifndef VOCALI_BUILD_DATE
 #define VOCALI_BUILD_DATE ""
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
    const juce::Colour restCol     { 0xff3a9e8f };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yA = 50, yB = 112;
    constexpr int yResp = 176, respH = 200;
    constexpr int yLines = yResp + respH + 12, linesH = 150;
    constexpr int yPat = yLines + linesH, patH = 126;
    constexpr int editorW = 960, editorH = yPat + patH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
    juce::String comma (double v, int dec) { return juce::String (v, dec); }
    juce::String minus (const juce::String& s) { return s.replace ("-", u8 ("−")); }

    juce::String hzText (double f)
    {
        if (f >= 1000.0) return comma (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz";
        return juce::String (juce::roundToInt (f)) + " Hz";
    }

    juce::String vowelText (int v) { return juce::String::charToString ((juce::juce_wchar) vocali::vowelName (v)); }

    const juce::String timesReminder = juce::String::fromUTF8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  s step without filter, dry sound, e.g. 4s");
    const juce::String vowelsReminder = juce::String::fromUTF8 ("a e i o u, separate or joined  ·  ~ before the vowel: glides in from the previous vowel, e.g. a o i ~u  ·  the s in the times use no vowels");

    // Quando le due righe tornano a combaciare.
    vocali::TokenInfo phaseInfo (const vocali::TimeLine& t, const vocali::VowelLine& v)
    {
        const int n = vocali::nonRestCount (t);
        if (n == 0) return { "", false, "all steps are s: the filter never plays" };
        const int l = std::lcm (n, v.size);
        const int cycles = l / n;
        const std::string sum = vocali::formatSixteenths (vocali::timesSum16 (t) * cycles);
        if (cycles == 1)
            return { "", true, v.size == n ? "one vowel per step, the rows line up every cycle of " + sum + "/16"
                                           : "the rows line up every cycle of " + sum + "/16" };
        return { "", true, std::to_string (v.size) + (v.size == 1 ? " vowel over " : " vowels over ") + std::to_string (n)
                           + (n == 1 ? " filtered step" : " filtered steps") + ": they line up again after "
                           + std::to_string (cycles) + " time cycles, " + sum + "/16" };
    }
}

// ---------------------------------------------------------------- ResponseView

ResponseView::ResponseView (VocaliProcessor& p) : proc (p) { startTimerHz (30); }

void ResponseView::timerCallback() { repaint(); }

void ResponseView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();
    const double sr = proc.sampleRateForView();
    const auto fs = eng.viewFormants();
    const int from = eng.viewFromVowel(), to = eng.viewToVowel();
    const double frac = eng.viewGlideFrac(), weight = eng.viewWeight(), compDb = juce::Decibels::gainToDecibels (eng.viewComp());
    const auto nominal = vocali::interpolate (vocali::vowelFormants (from, prm.voce, prm.nettezza, sr),
                                              vocali::vowelFormants (to, prm.voce, prm.nettezza, sr), frac);
    const double fLo = 50.0, fHi = 12000.0;

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    auto nameBox = inner.removeFromRight (170.0f);
    inner.removeFromRight (12.0f);
    auto respBox = inner.withTrimmedLeft (26.0f).withTrimmedTop (18.0f);

    auto xOf = [&] (double f) { return respBox.getX() + respBox.getWidth() * (float) (std::log (f / fLo) / std::log (fHi / fLo)); };
    const double dbTop = 6.0, dbBot = -48.0;
    auto yOf = [&] (double db) { return respBox.getY() + respBox.getHeight() * (float) ((dbTop - juce::jlimit (dbBot, dbTop, db)) / (dbTop - dbBot)); };

    g.setFont (juce::FontOptions (10.5f));
    for (double f : { 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xOf (f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawVerticalLine ((int) x, respBox.getY(), respBox.getBottom());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (f >= 1000.0 ? juce::String (juce::roundToInt (f / 1000.0)) + "k" : juce::String (juce::roundToInt (f)),
                    juce::Rectangle<float> (x - 20.0f, respBox.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred);
    }
    for (double db : { 0.0, -12.0, -24.0, -36.0 })
    {
        const float y = yOf (db);
        g.setColour (juce::Colours::white.withAlpha (std::abs (db) < 0.5 ? 0.14f : 0.07f));
        g.drawHorizontalLine ((int) y, respBox.getX(), respBox.getRight());
        g.setColour (dimText.withAlpha (0.8f));
        g.drawText (minus (juce::String (juce::roundToInt (db))), juce::Rectangle<float> (respBox.getX() - 28.0f, y - 6.0f, 24.0f, 12.0f),
                    juce::Justification::centredRight);
    }

    // ---- risposta del banco (senza compensazione: la prima formante sta a 0 dB)
    juce::Path path;
    const int N = 360;
    for (int i = 0; i <= N; ++i)
    {
        const double f = fLo * std::pow (fHi / fLo, (double) i / N);
        const double db = f < 0.5 * sr ? juce::Decibels::gainToDecibels (vocali::bankResponse (fs, f, sr), -100.0) : dbBot;
        const float x = xOf (f), y = yOf (db);
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    const float alpha = 0.35f + 0.65f * (float) weight;
    g.setColour (curveCol.withAlpha (alpha));
    g.strokePath (path, juce::PathStrokeType (2.0f));

    // ---- formanti: tacca sul picco e numero
    for (int i = 0; i < vocali::numFormants; ++i)
    {
        const double f = nominal.hz[(size_t) i];
        if (f >= fHi || f >= 0.5 * sr) continue;
        const float x = xOf (f);
        const float y = yOf (juce::Decibels::gainToDecibels (vocali::bankResponse (fs, f, sr), -100.0));
        g.setColour (accent.withAlpha (alpha));
        g.fillEllipse (x - 3.5f, y - 3.5f, 7.0f, 7.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawVerticalLine ((int) x, respBox.getY() - 14.0f, y - 4.0f);
        g.setColour (textColour.withAlpha (0.85f));
        g.setFont (juce::FontOptions (10.5f));
        const juce::String lab = i < 2 ? "F" + juce::String (i + 1) + " " + hzText (f) : juce::String (i + 1);
        const float w = i < 2 ? 76.0f : 14.0f;
        g.drawText (lab, juce::Rectangle<float> (x - w / 2.0f, respBox.getY() - 16.0f, w, 12.0f), juce::Justification::centred);
    }

    // ---- nome della vocale
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRoundedRectangle (nameBox, 6.0f);
    juce::String big, small;
    if (! eng.isRunning() || eng.viewStep() < 0) { big = vowelText (to); small = prm.run ? u8 ("waiting for start, dry sound") : u8 ("Start off, dry sound"); }
    else if (weight < 0.02) { big = "s"; small = u8 ("step without filter, dry sound"); }
    else if (from != to && frac < 1.0)
    {
        big = vowelText (from) + u8 (" → ") + vowelText (to);
        small = u8 ("gliding, ") + juce::String (juce::roundToInt (frac * 100.0)) + u8 (" % of the way");
    }
    else { big = vowelText (to); small = u8 ("current vowel"); }
    g.setColour (accent.withAlpha (alpha));
    g.setFont (juce::FontOptions (big.length() > 2 ? 46.0f : 72.0f, juce::Font::bold));
    g.drawText (big, nameBox.withTrimmedBottom (40.0f), juce::Justification::centred);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (11.5f));
    g.drawFittedText (small, nameBox.removeFromBottom (40.0f).reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centred, 2);

    juce::String caption = u8 ("current filter, five formants:");
    for (int i = 0; i < vocali::numFormants; ++i) caption << (i == 0 ? " " : u8 (" · ")) << juce::roundToInt (nominal.hz[(size_t) i]);
    caption << " Hz";
    caption << u8 ("  ·  compensation ") << (prm.compensate ? (compDb >= 0.0 ? "+" : "") + comma (compDb, 1) + " dB" : u8 ("off"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (VocaliProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback()
{
    const auto& e = proc.getEngine();
    const int step = e.viewStep(), vow = e.viewVowelStep(), base = e.viewCycleBase();
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto v = proc.getUiVowels();
    juce::String sig;
    sig << t.size << "|" << v.size << "|" << (int) cp.run << (int) e.isRunning();
    for (int i = 0; i < t.size; ++i) sig << "|" << t.steps[(size_t) i].len16 << (t.steps[(size_t) i].rest ? "s" : "");
    for (int i = 0; i < v.size; ++i) sig << "|" << v.steps[(size_t) i].vowel << (v.steps[(size_t) i].glide ? "~" : "");
    if (step != lastStep || vow != lastVowel || base != lastBase || sig != signature)
    { lastStep = step; lastVowel = vow; lastBase = base; signature = sig; repaint(); }
}

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto v = proc.getUiVowels();
    const auto& eng = proc.getEngine();
    lastStep = eng.viewStep();
    lastVowel = eng.viewVowelStep();
    lastBase = eng.viewCycleBase();
    const bool on = eng.isRunning() && lastStep >= 0;
    const float alpha = on ? 1.0f : 0.45f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f);
    auto leftCol = plot.removeFromLeft (66.0f);
    auto timesBox = plot.removeFromTop (40.0f);
    plot.removeFromTop (8.0f);
    auto vowBox = plot.removeFromTop (40.0f);

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("times", leftCol.withY (timesBox.getY()).withHeight (timesBox.getHeight()), juce::Justification::centredLeft);
    g.drawText ("vowels", leftCol.withY (vowBox.getY()).withHeight (vowBox.getHeight()), juce::Justification::centredLeft);

    // ---- tempi del ciclo, con la vocale che tocca a ogni passo in questo giro
    if (t.size > 0)
    {
        const double total = vocali::timesSum16 (t);
        double acc = 0.0;
        int nonRest = 0;
        for (int i = 0; i < t.size; ++i)
        {
            const auto& s = t.steps[(size_t) i];
            const float x0 = timesBox.getX() + timesBox.getWidth() * (float) (acc / total);
            const float x1 = timesBox.getX() + timesBox.getWidth() * (float) ((acc + s.len16) / total);
            acc += s.len16;
            auto cell = juce::Rectangle<float> (x0, timesBox.getY(), x1 - x0, timesBox.getHeight()).reduced (1.5f, 0.0f);
            if (s.rest) { g.setColour (restCol.withAlpha (0.5f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
            else { g.setColour (sliderCol.withAlpha (alpha)); g.fillRoundedRectangle (cell, 3.0f); }
            g.setFont (juce::FontOptions (10.5f));
            g.setColour (textColour.withAlpha (0.75f * alpha));
            g.drawText (u8 (vocali::formatSixteenths (s.len16)) + (s.rest ? " s" : ""), cell.withHeight (14.0f).translated (0.0f, 2.0f),
                        juce::Justification::centred);
            juce::String letter;
            if (s.rest) letter = u8 ("–");
            else if (v.size > 0)
            {
                const auto& vs = v.steps[(size_t) ((lastBase + nonRest) % v.size)];
                letter = (vs.glide ? "~" : "") + vowelText (vs.vowel);
            }
            if (! s.rest) ++nonRest;
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.setColour ((s.rest ? restCol : textColour).withAlpha (0.95f * alpha));
            g.drawText (letter, cell.withTrimmedTop (16.0f), juce::Justification::centred);
            if (i == lastStep) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    // ---- riga delle vocali
    if (v.size > 0)
    {
        const float cw = vowBox.getWidth() / (float) v.size;
        for (int i = 0; i < v.size; ++i)
        {
            const auto& s = v.steps[(size_t) i];
            auto cell = juce::Rectangle<float> (vowBox.getX() + cw * i, vowBox.getY(), cw, vowBox.getHeight()).reduced (1.5f, 0.0f);
            g.setColour (curveCol.withAlpha (0.35f * alpha));
            g.fillRoundedRectangle (cell, 3.0f);
            if (s.glide)
            {
                juce::Path p;
                p.startNewSubPath (cell.getX() + 3.0f, cell.getBottom() - 4.0f);
                p.lineTo (cell.getRight() - 3.0f, cell.getY() + 4.0f);
                g.setColour (curveCol.withAlpha (0.45f * alpha));
                g.strokePath (p, juce::PathStrokeType (1.2f));
            }
            g.setColour (textColour.withAlpha (0.95f * alpha));
            g.setFont (juce::FontOptions (cw > 30.0f ? 18.0f : 13.0f, juce::Font::bold));
            g.drawText ((s.glide ? "~" : "") + vowelText (s.vowel), cell, juce::Justification::centred);
            if (i == lastVowel) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    juce::String caption;
    if (t.size > 0)
        caption << u8 ("time cycle ") << u8 (vocali::formatSixteenths (vocali::timesSum16 (t))) << "/16 in " << t.size << (t.size == 1 ? u8 (" step") : u8 (" steps"));
    caption << "  ·  " << v.size << (v.size == 1 ? u8 (" vowel") : u8 (" vowels")) << u8 (", each row repeats on its own");
    if (! eng.isRunning()) caption << (cp.run ? u8 ("  ·  waiting for start") : u8 ("  ·  stopped (Start off)"));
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

// ---------------------------------------------------------------- VocaliEditor

VocaliEditor::VocaliEditor (VocaliProcessor& p)
    : AudioProcessorEditor (&p), proc (p), responseView (p), patternView (p)
{
    setupSlider (voce, "voce", "Voice");
    setupSlider (nettezza, "nettezza", "Sharpness");
    setupSlider (glide, "glide", "Glide");
    setupSlider (mix, "mix", "Mix");
    setupSlider (out, "out", "Volume");
    setupCombo (comp, "comp", "Compensation");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (timesRow, "Times", timesReminder);
    setupRow (vowelsRow, "Vowels", vowelsReminder);

    voiceNote.setColour (juce::Label::textColourId, dimText);
    voiceNote.setFont (juce::FontOptions (12.0f));
    voiceNote.setBorderSize ({ 0, 2, 0, 2 });
    voiceNote.setJustificationType (juce::Justification::topLeft);
    voiceNote.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (voiceNote);

    addAndMakeVisible (responseView);
    addAndMakeVisible (patternView);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    vocalipresets::fillPresetBox (presetBox);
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

VocaliEditor::~VocaliEditor() = default;

void VocaliEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void VocaliEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void VocaliEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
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

void VocaliEditor::applyRow (TextRow& r)
{
    const bool ok = &r == &timesRow ? proc.setTimesText (r.editor.getText()) : proc.setVowelsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
    translateAll();
}

void VocaliEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    vowelsRow.editor.setText (proc.getVowelsText(), false);
    for (auto* r : { &timesRow, &vowelsRow }) r->editor.applyColourToAllText (textColour);
    seenTexts = proc.textsVersion();
    translateAll();
}

void VocaliEditor::translateAll()
{
    auto tt = vocali::describeTimes (timesRow.editor.getText().toStdString());
    vocali::TimeLine tl;
    const bool timesOk = vocali::parseTimes (timesRow.editor.getText().toStdString(), tl);
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else if (timesOk) tt.push_back ({ "", true, "cycle " + vocali::formatSixteenths (vocali::timesSum16 (tl)) + "/16" });
    timesRow.translation.setTokens (std::move (tt));

    auto tv = vocali::describeVowels (vowelsRow.editor.getText().toStdString());
    vocali::VowelLine vl;
    const bool vowelsOk = vocali::parseVowels (vowelsRow.editor.getText().toStdString(), vl);
    if (tv.empty()) tv.push_back ({ "", false, "empty row: write at least one vowel, for example a" });
    else if (vowelsOk) tv.push_back (phaseInfo (timesOk ? tl : proc.getUiTimes(), vl));
    vowelsRow.translation.setTokens (std::move (tv));
}

void VocaliEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
}

void VocaliEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    updatePreset();
    const auto cp = proc.currentParams();
    const double f = vocali::voiceFactor (cp.voce);
    juce::String note = u8 ("Voice: formants times ") + comma (f, 2) + ". ";
    if (std::abs (cp.voce) < 5.0) note << u8 ("Adult man, like the table (tenor).");
    else if (cp.voce < -20.0) note << u8 ("Lower than any real voice.");
    else if (cp.voce < 0.0) note << u8 ("Towards a bass, around −10.");
    else if (cp.voce < 37.0) note << u8 ("Towards a woman, around +25.");
    else if (cp.voce < 65.0) note << u8 ("Towards a child, around +50.");
    else note << u8 ("Beyond the child: no real voice.");
    if (note != seenVoiceNote) { voiceNote.setText (note, juce::dontSendNotification); seenVoiceNote = note; }
}

void VocaliEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Vowels", 16, 10, 90, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " VOCALI_VERSION_LABEL " · built " VOCALI_BUILD_DATE), 94, 16, 240, 20, juce::Justification::centredLeft);
    g.drawText (u8 ("pattern formant filter  ·  latency 0 ms"), 340, 16, 300, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("sound",     16, yA + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("start",     16, yB + labelH + 5, 84, 16, juce::Justification::centredLeft);
    g.drawText ("rows",     16, yLines + labelH + 5, 84, 16, juce::Justification::centredLeft);
}

void VocaliEditor::resized()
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

    place (voce.label, voce.slider, 0, yA);
    place (nettezza.label, nettezza.slider, 1, yA);
    place (glide.label, glide.slider, 2, yA);
    place (mix.label, mix.slider, 3, yA);
    place (out.label, out.slider, 4, yA);

    place (run.label, run.box, 0, yB);
    place (startQuant.label, startQuant.box, 1, yB);
    place (reference.label, reference.box, 2, yB);
    place (comp.label, comp.box, 3, yB);
    voiceNote.setBounds (colX (4), yB + 2, colW, 58);

    responseView.setBounds (16, yResp, getWidth() - 32, respH);

    const int yRem = yLines + labelH + controlH + 3, yTr = yRem + 32;
    auto placeRow = [&] (TextRow& r, int col, int span)
    {
        place (r.label, r.editor, col, yLines, span);
        r.reminder.setBounds (colX (col), yRem, spanW (span), 30);
        r.translation.setBounds (colX (col) + 2, yTr, spanW (span) - 2, linesH - (yTr - yLines) - 4);
    };
    placeRow (timesRow, 0, 2);
    placeRow (vowelsRow, 2, 3);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
}
