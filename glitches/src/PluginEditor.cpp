#include "PluginEditor.h"

#ifndef ERRORI_BUILD_DATE
 #define ERRORI_BUILD_DATE ""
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

    // Un colore per tipo: salto, loop, buco, bit.
    const juce::Colour kindColours[errori::numKinds] = {
        juce::Colour (0xff3d6fa8), juce::Colour (0xff3a9e8f), juce::Colour (0xff6b717c), juce::Colour (0xffd9773a) };

    constexpr int labelH = 18, controlH = 26;
    constexpr int yRow0 = 46, yRow1 = 110, yRow2 = 174, ySeq = 240;
    constexpr int yGrid = ySeq + 114, yHelp = yGrid + 78, yTable = yHelp + 24, tableRow = 54;
    constexpr int editorH = yTable + 5 * tableRow + 12;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
}

// ---------------------------------------------------------------- SequenceView

SequenceView::SequenceView (ErroriProcessor& p) : proc (p) { startTimerHz (30); timerCallback(); }

void SequenceView::timerCallback()
{
    const auto s = proc.getUiSequence();
    const int step = proc.getEngine().viewStep();
    const int kind = proc.getEngine().viewKind();
    bool changed = s.size != lastSize || step != lastStep || kind != lastKind;
    for (int i = 0; ! changed && i < s.size; ++i) changed = s.steps[(size_t) i] != seq.steps[(size_t) i];
    if (changed)
    {
        seq = s; lastSize = s.size; lastStep = step; lastKind = kind;
        repaint();
    }
}

void SequenceView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    if (seq.size <= 0) return;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (16.0f);
    const int perRow = seq.size > 32 ? 32 : seq.size;
    const int rows = (seq.size + perRow - 1) / perRow;
    const float cw = plot.getWidth() / (float) perRow;
    const float rh = juce::jmin (34.0f, plot.getHeight() / (float) rows);

    for (int i = 0; i < seq.size; ++i)
    {
        const int r = i / perRow, c = i % perRow;
        auto cell = juce::Rectangle<float> (plot.getX() + c * cw, plot.getY() + r * rh, cw, rh).reduced (1.5f, 2.0f);
        const auto k = seq.steps[(size_t) i];
        if (k == errori::Kind::none)
        {
            g.setColour (dimText.withAlpha (0.35f));
            g.drawRoundedRectangle (cell, 3.0f, 1.0f);
        }
        else
        {
            g.setColour (kindColours[(int) k]);
            g.fillRoundedRectangle (cell, 3.0f);
            if (cell.getWidth() > 18.0f)
            {
                static const char* shortNames[] = { "sk", "lo", "ho", "bi" };
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.setFont (juce::FontOptions (11.0f));
                g.drawText (shortNames[(int) k], cell, juce::Justification::centred);
            }
        }
        if (i == lastStep)
        {
            g.setColour (accent);
            g.drawRoundedRectangle (cell.expanded (1.0f), 3.0f, 2.0f);
        }
    }

    juce::String caption = u8 ("sequence: ") + juce::String (seq.size) + u8 (" steps, then starts again");
    if (lastStep < 0) caption << u8 (" · stopped (Start off)");
    else if (lastKind >= 0) caption << u8 (" · playing: ") << errori::kindName ((errori::Kind) lastKind);
    else caption << u8 (" · no glitch playing");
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

// ---------------------------------------------------------------- ErroriEditor

ErroriEditor::ErroriEditor (ErroriProcessor& p)
    : AudioProcessorEditor (&p), proc (p), sequenceView (p)
{
    setupCombo (grid, "grid", "Grid step");
    setupSlider (randomness, "randomness", u8 ("Randomness"));
    setupSlider (fade, "fade", "Fade (0 = hard cuts)");
    setupSlider (dry, "dry", "Dry");
    setupSlider (wet, "wet", "Glitches");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupSlider (wSkip, "wSkip", "Weight");
    setupSlider (wLoop, "wLoop", "Weight");
    setupSlider (wHole, "wHole", "Weight");
    setupSlider (wBits, "wBits", "Weight");
    setupSlider (wNone, "wNone", "Weight");
    setupSlider (skipFrag, "skipFrag", "Fragment");
    setupSlider (skipRep, "skipRepeats", "Jumps");
    setupSlider (loopFrag, "loopFrag", "Fragment");
    setupSlider (loopLen, "loopLen", "Length");
    setupSlider (holeLen, "holeLen", "Length");
    setupSlider (bitLen, "bitLen", "Length");
    setupSlider (bitAmount, "bitAmount", u8 ("Amount"));

    seqLabel.setText ("Sequence (one glitch per step)", juce::dontSendNotification);
    seqLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (seqLabel);

    seqEditor.setText (proc.getSequenceText(), false);
    seqEditor.setColour (juce::TextEditor::backgroundColourId, panel);
    seqEditor.setColour (juce::TextEditor::textColourId, textColour);
    seqEditor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    seqEditor.setFont (juce::FontOptions (16.0f));
    seqEditor.onReturnKey = [this] { applySequence(); };
    seqEditor.onFocusLost = [this] { applySequence(); };
    seqEditor.onTextChange = [this] { translate(); };
    addAndMakeVisible (seqEditor);

    reminder.setText (u8 ("skip  ·  loop  ·  hole  ·  bit  ·  - no glitch  ·  two letters are enough: sk, lo, ho, bi  ·  Enter to apply"),
                      juce::dontSendNotification);
    reminder.setColour (juce::Label::textColourId, dimText);
    reminder.setFont (juce::FontOptions (12.0f));
    reminder.setBorderSize ({ 0, 2, 0, 2 });
    addAndMakeVisible (reminder);
    addAndMakeVisible (translation);

    help.setText (u8 ("With randomness a step can be replaced by a choice made according to the weights, "
                      "including \"none\". Skip: jumps × fragment. Lengths are in grid steps."),
                  juce::dontSendNotification);
    help.setColour (juce::Label::textColourId, dimText);
    help.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (help);

    addAndMakeVisible (sequenceView);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    erroripresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (760, editorH);
    translate();
    startTimerHz (10);
}

void ErroriEditor::timerCallback()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    if (! seqEditor.hasKeyboardFocus (true))
    {
        seqEditor.setText (proc.getSequenceText(), false);
        seqEditor.applyColourToAllText (textColour);
        translate();
    }
}

ErroriEditor::~ErroriEditor() = default;

void ErroriEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void ErroriEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void ErroriEditor::translate()
{
    auto t = errori::describeSequence (seqEditor.getText().toStdString());
    if (t.empty()) t.push_back ({ "", false, "empty sequence: write at least one step (skip, loop, hole, bit or -)" });
    translation.setTokens (std::move (t));
}

void ErroriEditor::applySequence()
{
    const bool ok = proc.setSequenceText (seqEditor.getText());
    seqEditor.applyColourToAllText (ok ? textColour : errorColour);
}

void ErroriEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Glitches", 16, 10, 100, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " ERRORI_VERSION_LABEL " · built " ERRORI_BUILD_DATE), 92, 16, 240, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("grid",  16, yRow0 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("output",   16, yRow1 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("start",    16, yRow2 + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("sequence", 16, ySeq + labelH + 5, 80, 16, juce::Justification::centredLeft);

    static const char* names[] = { "skip", "loop", "hole", "bit", "none" };
    for (int i = 0; i < 5; ++i)
    {
        const int y = yTable + i * tableRow + labelH + 5;
        if (i < errori::numKinds)
        {
            g.setColour (kindColours[i]);
            g.fillRoundedRectangle (16.0f, (float) y + 2.0f, 10.0f, 10.0f, 2.0f);
        }
        else
        {
            g.setColour (dimText.withAlpha (0.5f));
            g.drawRoundedRectangle (16.0f, (float) y + 2.0f, 10.0f, 10.0f, 2.0f, 1.0f);
        }
        g.setColour (textColour);
        g.drawText (names[i], 32, y, 64, 16, juce::Justification::centredLeft);
    }
}

void ErroriEditor::resized()
{
    const int left = 100, right = getWidth() - 16, gap = 12;
    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
    const int colW = (right - left - 3 * gap) / 4;
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        const int x = left + col * (colW + gap);
        const int w = colW * span + gap * (span - 1);
        label.setBounds (x, y, w, labelH);
        control.setBounds (x, y + labelH, w, controlH);
    };

    place (grid.label, grid.box, 0, yRow0);
    place (randomness.label, randomness.slider, 1, yRow0);
    place (fade.label, fade.slider, 2, yRow0, 2);
    place (dry.label, dry.slider, 0, yRow1);
    place (wet.label, wet.slider, 1, yRow1);
    place (run.label, run.box, 0, yRow2);
    place (startQuant.label, startQuant.box, 1, yRow2);
    place (reference.label, reference.box, 2, yRow2);

    place (seqLabel, seqEditor, 0, ySeq, 4);
    reminder.setBounds (left, ySeq + labelH + controlH + 2, right - left, 15);
    translation.setBounds (left + 2, ySeq + labelH + controlH + 18, right - left - 2, 48);
    sequenceView.setBounds (16, yGrid, getWidth() - 32, 70);
    help.setBounds (16, yHelp, getWidth() - 32, 18);

    const int y0 = yTable, y1 = yTable + tableRow, y2 = y1 + tableRow, y3 = y2 + tableRow, y4 = y3 + tableRow;
    place (wSkip.label, wSkip.slider, 0, y0);  place (skipFrag.label, skipFrag.slider, 1, y0);  place (skipRep.label, skipRep.slider, 2, y0);
    place (wLoop.label, wLoop.slider, 0, y1);  place (loopFrag.label, loopFrag.slider, 1, y1);  place (loopLen.label, loopLen.slider, 2, y1);
    place (wHole.label, wHole.slider, 0, y2);  place (holeLen.label, holeLen.slider, 2, y2);
    place (wBits.label, wBits.slider, 0, y3);  place (bitAmount.label, bitAmount.slider, 1, y3); place (bitLen.label, bitLen.slider, 2, y3);
    place (wNone.label, wNone.slider, 0, y4);
}
