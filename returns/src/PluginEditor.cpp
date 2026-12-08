#include "PluginEditor.h"

#include <cmath>

#ifndef RITORNI_BUILD_DATE
 #define RITORNI_BUILD_DATE ""
#endif

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour echoCol     { 0xff3d6fa8 };
    const juce::Colour reverseCol  { 0xffd9773a };
    const juce::Colour originalCol { 0xff8a919c };
    const juce::Colour okColour    { 0xff6bbf7a };
    const juce::Colour errorColour { 0xffd9534f };

    constexpr int labelH = 18, controlH = 26;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    // Sempre in sedicesimi, con il numero intero o misto: "8/16", "6½/16", "5⅓/16".
    juce::String sixteenths (double v)
    {
        return juce::String::fromUTF8 (ritorni::formatSixteenths (v).c_str()) + "/16";
    }
}

// ---------------------------------------------------------------- EchoView

EchoView::EchoView (RitorniProcessor& p) : proc (p)
{
    startTimerHz (15);
    timerCallback();
}

void EchoView::timerCallback()
{
    const auto pat = proc.getUiPattern();
    const auto par = proc.currentParams();
    bool changed = first || pat.size != pattern.size
                   || std::abs (par.decay - params.decay) > 1e-6 || std::abs (par.feedback - params.feedback) > 1e-6
                   || std::abs (par.darkness - params.darkness) > 1e-6 || std::abs (par.wetGain - params.wetGain) > 1e-6
                   || std::abs (par.dryGain - params.dryGain) > 1e-6;
    const auto& eng = proc.getEngine();
    const double dms = eng.viewDriftMs();
    const bool fr = eng.viewFrozen(), rn = eng.viewRunning();
    changed = changed || std::abs (dms - driftMs) > 0.05 || fr != frozen || rn != running
              || std::abs (par.driftMsPerBar - params.driftMsPerBar) > 1e-6;
    for (int i = 0; ! changed && i < pat.size; ++i)
        changed = std::abs (pat.steps[(size_t) i].len16 - pattern.steps[(size_t) i].len16) > 1e-12
                  || pat.steps[(size_t) i].reverse != pattern.steps[(size_t) i].reverse
                  || pat.steps[(size_t) i].rest != pattern.steps[(size_t) i].rest;
    if (changed)
    {
        pattern = pat;
        params = par;
        driftMs = dms;
        frozen = fr;
        running = rn;
        first = false;
        repaint();
    }
}

void EchoView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const double cycle16 = ritorni::patternSum16 (pattern);
    if (cycle16 <= 0.0) return;

    // Giri da mostrare: tutti quelli sopra -60 dB, al massimo 4.
    const int rounds = juce::jlimit (1, 4, ritorni::audibleRounds (params.feedback));
    const double total16 = cycle16 * rounds;

    auto plot = area.reduced (12.0f, 10.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
    const float x0 = plot.getX(), w = plot.getWidth(), yBase = plot.getBottom(), h = plot.getHeight();
    const double span16 = total16 * 1.02;   // un po' di margine per l'ultima barra
    auto xOf = [&] (double t16) { return x0 + w * (float) (t16 / span16); };
    auto heightOf = [&] (double gain)
    {
        if (gain <= 1e-6) return 0.0f;
        return (float) juce::jlimit (0.0, 1.0, (20.0 * std::log10 (gain) + 60.0) / 66.0) * h;
    };

    // Griglia dei sedicesimi (o dei quarti se troppo fitta) e fine di ogni giro.
    const double step16 = total16 > 96 ? 4.0 : 1.0;
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (double t = step16; t < total16; t += step16)
        g.drawVerticalLine ((int) xOf (t), plot.getY(), yBase);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    for (int r = 1; r < rounds; ++r)
        g.drawVerticalLine ((int) xOf (cycle16 * r), plot.getY() - 6.0f, yBase);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawHorizontalLine ((int) yBase, x0, x0 + w);

    const float barW = juce::jlimit (3.0f, 8.0f, w / (float) (pattern.size * rounds + 4) * 0.35f);

    // Deriva: le eco si spostano rispetto alla griglia; al giro r lo spostamento e' (r+1) volte.
    const double drift16 = proc.getEngine().viewDrift16();
    const bool showDrift = std::abs (drift16) > 1e-3;

    // Originale a 0.
    g.setColour (originalCol);
    const float hOrig = heightOf (params.dryGain);
    g.fillRect (juce::Rectangle<float> (xOf (0.0), yBase - hOrig, barW, hOrig));

    for (int r = 0; r < rounds; ++r)
    {
        const double roundGain = std::pow (params.feedback, (double) r);
        const float alpha = r == 0 ? 1.0f : juce::jmax (0.25f, 0.75f - 0.15f * (float) r);
        double t16 = cycle16 * r, gEcho = 1.0;
        for (int i = 0; i < pattern.size; ++i)
        {
            const auto& s = pattern.steps[(size_t) i];
            const double start16 = t16;
            t16 += s.len16;
            if (s.rest) continue;  // pausa: spazio vuoto

            const double level = params.wetGain * gEcho * roundGain;
            gEcho *= 1.0 - params.decay;
            const double shift16 = showDrift ? drift16 * (double) (r + 1) : 0.0;
            if (showDrift)
            {
                g.setColour (juce::Colours::white.withAlpha (0.35f * alpha));
                g.drawVerticalLine ((int) xOf (t16), yBase - 6.0f, yBase);   // posto sulla griglia
            }
            const float x = xOf (juce::jmax (0.0, t16 + shift16)), bh = heightOf (level);
            if (s.reverse)
            {
                // Pezzo rovesciato: un triangolo che cresce verso l'eco, largo quanto il pezzo.
                const float xs = juce::jmax (x0, xOf (t16 - s.len16 * 0.999));
                juce::Path tri;
                tri.addTriangle (xs, yBase, x, yBase - bh, x, yBase);
                g.setColour (reverseCol.withAlpha (0.25f * alpha));
                g.fillPath (tri);
                g.setColour (reverseCol.withAlpha (alpha));
                g.fillRect (juce::Rectangle<float> (x - barW, yBase - bh, barW, bh));
                g.setFont (juce::FontOptions (11.0f));
                g.drawText (u8 ("◀"), juce::Rectangle<float> (x - 16.0f, yBase - bh - 14.0f, 16.0f, 12.0f), juce::Justification::centredRight);
            }
            else
            {
                g.setColour (echoCol.withAlpha (alpha));
                g.fillRect (juce::Rectangle<float> (x - barW * 0.5f, yBase - bh, barW, bh));
            }
            juce::ignoreUnused (start16);
        }
    }

    if (frozen || ! running)
    {
        g.setColour (frozen ? accent : dimText);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (frozen ? u8 ("frozen: the loop runs on its own, the input does not enter") : u8 ("Start off: only the dry signal passes, the echoes die out"),
                    area.reduced (12.0f, 0.0f).withTrimmedTop (22.0f).withHeight (18.0f), juce::Justification::centredRight);
    }

    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("echoes over time, ") + juce::String (rounds) + (rounds == 1 ? " cycle" : " cycles")
                    + u8 (" · grey dry, blue echo, orange ◀ reversed")
                    + (showDrift ? u8 (", ticks: position without drift") : juce::String()),
                area.withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
    g.drawText ("0", juce::Rectangle<float> (x0, yBase + 1.0f, 40.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText (sixteenths (total16),
                juce::Rectangle<float> (xOf (total16) - 140.0f, yBase + 1.0f, 140.0f, 12.0f), juce::Justification::centredRight);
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

// ---------------------------------------------------------------- RitorniEditor

RitorniEditor::RitorniEditor (RitorniProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p)
{
    patternLabel.setText ("Pattern (/16)", juce::dontSendNotification);
    patternLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (patternLabel);

    // Promemoria fisso: solo i simboli validi qui.
    reminder.setText (u8 ("numbers = sixteenths between one echo and the next  ·  1/2 fractions  ·  t triplet  ·  r reverse  ·  s rest"),
                      juce::dontSendNotification);
    reminder.setColour (juce::Label::textColourId, dimText);
    reminder.setFont (juce::FontOptions (12.0f));
    reminder.setBorderSize ({ 0, 2, 0, 2 });
    addAndMakeVisible (reminder);
    addAndMakeVisible (translation);

    counter.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (counter);
    roundsInfo.setFont (juce::FontOptions (12.0f));
    roundsInfo.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (roundsInfo);
    driftInfo.setFont (juce::FontOptions (12.0f));
    driftInfo.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (driftInfo);

    patternEditor.setText (proc.getPatternText(), false);
    patternEditor.setColour (juce::TextEditor::backgroundColourId, panel);
    patternEditor.setColour (juce::TextEditor::textColourId, textColour);
    patternEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    patternEditor.setFont (juce::FontOptions (16.0f));
    patternEditor.onReturnKey = [this] { applyPattern(); };
    patternEditor.onFocusLost = [this] { applyPattern(); };
    patternEditor.onTextChange = [this] { translate(); };
    addAndMakeVisible (patternEditor);

    setupSlider (decay, "decay", "Decay");
    setupSlider (feedback, "feedback", "Feedback");
    setupSlider (darkness, "darkness", "Darkening");
    setupSlider (dry, "dry", "Dry");
    setupSlider (wet, "wet", "Echo");
    setupSlider (fade, "fade", "Fade (reverse)");
    setupSlider (drift, "drift", "Drift (ms per bar)");
    setupSlider (driftReturn, "driftReturn", "Return");
    setupCombo (freeze, "freeze", "Freeze input");
    setupSlider (wear, "wear", "Wear");
    setupSlider (randomness, "randomness", u8 ("Wear randomness"));
    setupCombo (wearNoise, "wearNoise", "Noise");
    setupCombo (wearHoles, "wearHoles", "Holes");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    addAndMakeVisible (view);
    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    ritornipresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (660, 650);
    translate();
    updateInfo();
    startTimerHz (10);
}

RitorniEditor::~RitorniEditor() = default;

void RitorniEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
{
    s.label.setText (text, juce::dontSendNotification);
    s.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (s.label);

    s.slider.setSliderStyle (juce::Slider::LinearBar);
    s.slider.setColour (juce::Slider::trackColourId, echoCol.darker (0.3f));
    s.slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    s.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s.slider);
    s.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, s.slider);
}

void RitorniEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void RitorniEditor::applyPattern()
{
    const bool ok = proc.setPatternText (patternEditor.getText());
    patternEditor.applyColourToAllText (ok ? textColour : errorColour);
    updateInfo();
}

void RitorniEditor::translate()
{
    auto t = ritorni::describePattern (patternEditor.getText().toStdString());
    if (t.empty())
        t.push_back ({ "", false, "empty pattern: write at least one value" });
    translation.setTokens (std::move (t));
}

void RitorniEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);

    // Il preset o lo stato caricato possono aver cambiato il pattern.
    patternEditor.setText (proc.getPatternText(), false);
    patternEditor.applyColourToAllText (textColour);
    translate();
}

void RitorniEditor::timerCallback()
{
    updatePreset();
    updateInfo();
}

void RitorniEditor::updateInfo()
{
    const auto pat = proc.getUiPattern();
    int echoes = 0, reversed = 0;
    for (int i = 0; i < pat.size; ++i)
    {
        if (pat.steps[(size_t) i].rest) continue;
        ++echoes;
        if (pat.steps[(size_t) i].reverse) ++reversed;
    }
    const auto sum = sixteenths (ritorni::patternSum16 (pat));
    const auto dot = u8 (" · ");
    juce::String text = "sum " + sum + dot + juce::String (echoes) + (echoes == 1 ? " echo" : " echoes");
    if (reversed > 0) text << " (" << reversed << " reversed)";
    text << dot << "the cycle restarts every " << sum;
    if (counter.getText() != text) counter.setText (text, juce::dontSendNotification);
    counter.setColour (juce::Label::textColourId, echoes > 0 ? okColour : errorColour);

    const auto par = proc.currentParams();
    juce::String r;
    if (par.freeze) r = u8 ("frozen: feedback held at 100%");
    else if (par.feedback <= 1e-6) r = "no feedback: a single cycle";
    else
    {
        const int n = ritorni::audibleRounds (par.feedback);
        r = u8 ("about ") + juce::String (n) + (n == 1 ? " cycle" : " cycles") + " above -60 dB";
    }
    if (roundsInfo.getText() != r)
        roundsInfo.setText (r, juce::dontSendNotification);

    const auto& eng = proc.getEngine();
    juce::String d;
    if (std::abs (par.driftMsPerBar) < 1e-6) d = "no drift";
    else
    {
        const double ms = eng.viewDriftMs();
        d = u8 ("drift now ") + (ms > 0 ? "+" : "") + juce::String (ms, 1) + " ms";
        const double toReturn = eng.viewBarsToReturn();
        if (toReturn >= 0.0) d << u8 (" · return in ") << juce::String (toReturn, 1) << " bars";
        else d << u8 (" · no return");
    }
    if (driftInfo.getText() != d)
        driftInfo.setText (d, juce::dontSendNotification);
}

namespace
{
    // Posizioni verticali delle righe.
    constexpr int yPattern = 46, yForma = 176, yLivelli = 240, yDeriva = 304, yConsumo = 368, yAvvio = 432, yView = 496;
}

void RitorniEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Returns", 16, 10, 120, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " RITORNI_VERSION_LABEL " · built " RITORNI_BUILD_DATE), 104, 16, 240, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("pattern", 16, yPattern + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("shape",   16, yForma + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("levels", 16, yLivelli + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("drift",  16, yDeriva + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("wear", 16, yConsumo + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("start",   16, yAvvio + labelH + 5, 80, 16, juce::Justification::centredLeft);
}

void RitorniEditor::resized()
{
    const int left = 96, right = getWidth() - 16, gap = 12;
    const int colW = (right - left - 2 * gap) / 3;

    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        const int x = left + col * (colW + gap);
        const int w = colW * span + gap * (span - 1);
        label.setBounds (x, y, w, labelH);
        control.setBounds (x, y + labelH, w, controlH);
    };

    place (patternLabel, patternEditor, 0, yPattern, 3);
    reminder.setBounds (left, yPattern + labelH + controlH + 2, right - left, 16);
    translation.setBounds (left + 2, yPattern + labelH + controlH + 18, right - left - 2, 30);
    counter.setBounds (left, yPattern + labelH + controlH + 50, right - left, 18);

    place (decay.label, decay.slider, 0, yForma);
    place (feedback.label, feedback.slider, 1, yForma);
    place (darkness.label, darkness.slider, 2, yForma);
    roundsInfo.setBounds (left + colW + gap, yForma + labelH + controlH + 2, colW + gap + colW, 16);

    place (dry.label, dry.slider, 0, yLivelli);
    place (wet.label, wet.slider, 1, yLivelli);
    place (fade.label, fade.slider, 2, yLivelli);

    place (drift.label, drift.slider, 0, yDeriva);
    place (driftReturn.label, driftReturn.slider, 1, yDeriva);
    place (freeze.label, freeze.box, 2, yDeriva);
    driftInfo.setBounds (left, yDeriva + labelH + controlH + 2, colW * 2 + gap, 16);

    place (wear.label, wear.slider, 0, yConsumo);
    place (randomness.label, randomness.slider, 1, yConsumo);
    {
        const int x = left + 2 * (colW + gap), half = (colW - gap / 2) / 2;
        wearNoise.label.setBounds (x, yConsumo, half, labelH);
        wearNoise.box.setBounds (x, yConsumo + labelH, half, controlH);
        wearHoles.label.setBounds (x + half + gap / 2, yConsumo, half, labelH);
        wearHoles.box.setBounds (x + half + gap / 2, yConsumo + labelH, half, controlH);
    }

    place (run.label, run.box, 0, yAvvio);
    place (startQuant.label, startQuant.box, 1, yAvvio);
    place (reference.label, reference.box, 2, yAvvio);

    view.setBounds (16, yView, getWidth() - 32, getHeight() - yView - 16);

    presetLabel.setBounds (right - 230 - 60, 10, 56, 26);
    presetBox.setBounds (right - 230, 10, 230, 26);
}
