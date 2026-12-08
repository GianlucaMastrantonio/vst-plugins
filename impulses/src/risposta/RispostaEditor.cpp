#include "RispostaEditor.h"

#ifndef IMPULSI_VERSION_LABEL
 #define IMPULSI_VERSION_LABEL "0.4"
#endif
#ifndef IMPULSI_BUILD_DATE
 #define IMPULSI_BUILD_DATE ""
#endif

using namespace impulsi;

namespace
{
    constexpr int yListen = 46, ySeq = 94, yOut = ySeq + 18 + 26 + 100, yStart = yOut + 54, yTable = yStart + 18 + 26 + 50;
}

juce::String RispostaEditor::noteName (double hz)
{
    if (hz <= 0.0) return "?";
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int note = (int) std::lround (69.0 + 12.0 * std::log2 (hz / 440.0));
    // Convenzione di Ableton: la nota 60 e' Do3.
    return juce::String (names[((note % 12) + 12) % 12]) + juce::String (note / 12 - 2);
}

RispostaEditor::RispostaEditor (RispostaProcessor& p)
    : AudioProcessorEditor (&p), proc (p), table (p.apvts)
{
    setupSlider (sensitivity, "sensitivity", juce::String::fromUTF8 ("Sensitivity (%)"));
    setupSlider (minDistance, "minDistance", "Min distance (ms)");
    setupSlider (strongDb, "strongDb", "Strong threshold (dB)");
    setupSlider (randomness, "randomness", juce::String::fromUTF8 ("Randomness (%)"));
    setupSlider (dry, "dry", "Dry (dB)");
    setupSlider (wet, "wet", "Electronic (dB)");
    setupSlider (saturation, "saturation", "Saturation (%)");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    presetLabel.setText ("Preset", juce::dontSendNotification);
    look::styleLabel (presetLabel);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.4)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    look::styleLabel (runNote, 12.0f);
    addAndMakeVisible (runNote);

    quantLabel.setText ("Quantization", juce::dontSendNotification);
    look::styleLabel (quantLabel);
    addAndMakeVisible (quantLabel);
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("quantize")))
        quantize.addItemList (c->choices, 1);
    addAndMakeVisible (quantize);
    quantAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "quantize", quantize);

    tune.setColour (juce::ToggleButton::textColourId, look::text);
    tune.setColour (juce::ToggleButton::tickColourId, look::accent);
    addAndMakeVisible (tune);
    tuneAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "tune", tune);

    setupSequence (weak, p.sequenceWeak, "Sequence, weak attacks");
    setupSequence (strong, p.sequenceStrong, "Sequence, strong attacks");

    help.setText (juce::String::fromUTF8 ("Every attack advances its sequence by one step: an attack is strong if its peak exceeds the strong threshold. "
                                          "Enter to apply. The dry signal comes out 60 ms late and Ableton compensates for the delay."),
                  juce::dontSendNotification);
    look::styleLabel (help, 12.0f);
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (help);
    look::styleLabel (status, 12.0f, look::text);
    addAndMakeVisible (status);

    addAndMakeVisible (table);
    setSize (940, yTable + table.preferredHeight() + 12);
    timerCallback();
    startTimerHz (15);
}

void RispostaEditor::setupSlider (LabelledSlider& s, const juce::String& id, const juce::String& text)
{
    s.label.setText (text, juce::dontSendNotification);
    look::styleLabel (s.label);
    addAndMakeVisible (s.label);
    look::styleSlider (s.slider);
    addAndMakeVisible (s.slider);
    s.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s.slider);
}

void RispostaEditor::setupCombo (LabelledCombo& c, const juce::String& id, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    look::styleLabel (c.label);
    addAndMakeVisible (c.label);
    if (auto* pc = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (pc->choices, 1);
    addAndMakeVisible (c.box);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

void RispostaEditor::setupSequence (SequenceField& f, SequenceSlot& slot, const juce::String& text)
{
    f.slot = &slot;
    f.label.setText (text, juce::dontSendNotification);
    look::styleLabel (f.label);
    addAndMakeVisible (f.label);
    look::styleEditor (f.editor);
    f.editor.setText (slot.getText(), false);
    f.editor.onReturnKey = [&f] { apply (f); };
    f.editor.onFocusLost = [&f] { apply (f); };
    f.editor.onTextChange = [&f] { f.translation.setText (f.editor.getText()); };
    addAndMakeVisible (f.editor);
    f.reminder.setText (sequenceReminder(), juce::dontSendNotification);
    look::styleLabel (f.reminder, 12.0f);
    f.reminder.setBorderSize ({ 0, 2, 0, 2 });
    f.reminder.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (f.reminder);
    addAndMakeVisible (f.translation);
    apply (f);
}

void RispostaEditor::apply (SequenceField& f)
{
    const bool ok = f.slot->setText (f.editor.getText());
    f.editor.applyColourToAllText (ok ? look::text : look::error);
    f.editor.setColour (juce::TextEditor::textColourId, ok ? look::text : look::error);
    f.translation.setText (f.editor.getText());
}

void RispostaEditor::timerCallback()
{
    const auto rn = startNote (proc.apvts.getRawParameterValue ("run")->load() > 0.5f,
                               (int) proc.apvts.getRawParameterValue ("startQuant")->load(),
                               proc.apvts.getRawParameterValue ("reference")->load() > 0.5f, "new attacks");
    if (runNote.getText() != rn)
        runNote.setText (rn, juce::dontSendNotification);

    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
        for (auto* f : { &weak, &strong })
            if (f->editor.getText() != f->slot->getText() && ! f->editor.hasKeyboardFocus (true))
            {
                f->editor.setText (f->slot->getText(), false);
                apply (*f);
            }
    }

    const bool running = proc.uiRunning.load(), pending = proc.uiPending.load();
    const int c = proc.lastCount.load();
    if (c == shownCount && running == shownRunning && pending == shownPending) return;
    shownCount = c;
    shownRunning = running;
    shownPending = pending;
    const juce::String gate = running ? juce::String() : juce::String::fromUTF8 (pending ? "waiting for start \u00b7 " : "Start off \u00b7 ");
    status.setColour (juce::Label::textColourId, running ? look::text : look::accent);
    if (c == 0) { status.setText (gate + "no attacks yet", juce::dontSendNotification); return; }
    const double f = proc.lastFreq.load();
    const int s = proc.lastSound.load();
    juce::String text = "last attack: " + juce::String (proc.lastStrong.load() ? "strong" : "weak")
                        + ", " + juce::String (proc.lastPeakDb.load(), 1) + " dB, "
                        + (f > 0.0 ? juce::String (f, 1) + " Hz (" + noteName (f) + ")" : juce::String::fromUTF8 ("pitch not recognised"));
    if (s >= -1) text += ", sound: " + juce::String (soundName (s));
    status.setText (gate + text, juce::dontSendNotification);
}

void RispostaEditor::paint (juce::Graphics& g)
{
    g.fillAll (look::background);
    g.setColour (look::accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (RISPOSTA_DISPLAY_NAME, 16, 10, 300, 28, juce::Justification::centredLeft);
    g.setColour (look::dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " IMPULSI_VERSION_LABEL " · built " IMPULSI_BUILD_DATE), 118, 16, 240, 20, juce::Justification::centredLeft);
    g.setColour (look::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("listening", 16, yListen + 18, 70, 16, juce::Justification::centredLeft);
    g.drawText ("sequences", 16, ySeq + 18, 70, 16, juce::Justification::centredLeft);
    g.drawText ("output", 16, yOut + 18, 70, 16, juce::Justification::centredLeft);
    g.drawText ("start", 16, yStart + 18, 70, 16, juce::Justification::centredLeft);
}

void RispostaEditor::resized()
{
    presetLabel.setBounds (getWidth() - 16 - 220 - 66, 12, 60, 24);
    presetBox.setBounds (getWidth() - 16 - 220, 12, 220, 24);

    const int left = 90, right = getWidth() - 16, gap = 12, lh = 18, ch = 26;
    const int colW = (right - left - 3 * gap) / 4;
    auto place = [&] (juce::Component& l, juce::Component& c, int col, int y, int span = 1)
    {
        const int x = left + col * (colW + gap);
        const int w = colW * span + gap * (span - 1);
        l.setBounds (x, y, w, lh);
        c.setBounds (x, y + lh, w, ch);
    };
    const int colW5 = (right - left - 4 * gap) / 5;
    auto place5 = [&] (juce::Component& l, juce::Component& c, int col, int y)
    {
        const int x = left + col * (colW5 + gap);
        l.setBounds (x, y, colW5, lh);
        c.setBounds (x, y + lh, colW5, ch);
    };

    place (sensitivity.label, sensitivity.slider, 0, yListen);
    place (minDistance.label, minDistance.slider, 1, yListen);
    place (quantLabel, quantize, 2, yListen);
    place (strongDb.label, strongDb.slider, 3, yListen);

    int col = 0;
    for (auto* f : { &weak, &strong })
    {
        place (f->label, f->editor, col, ySeq, 2);
        const int x = left + col * (colW + gap), w = 2 * colW + gap;
        f->reminder.setBounds (x, ySeq + lh + ch + 2, w, 15);
        f->translation.setBounds (x + 2, ySeq + lh + ch + 18, w - 2, 46);
        col += 2;
    }
    help.setBounds (left, ySeq + lh + ch + 66, right - left, 30);

    place5 (randomness.label, randomness.slider, 0, yOut);
    tune.setBounds (left + colW5 + gap, yOut + lh, colW5, ch);
    place5 (saturation.label, saturation.slider, 2, yOut);
    place5 (dry.label, dry.slider, 3, yOut);
    place5 (wet.label, wet.slider, 4, yOut);

    place (run.label, run.box, 0, yStart);
    place (startQuant.label, startQuant.box, 1, yStart);
    place (reference.label, reference.box, 2, yStart);
    runNote.setBounds (left, yStart + lh + ch + 4, right - left, 18);
    status.setBounds (left, yStart + lh + ch + 24, right - left, 18);

    table.setBounds (8, yTable, getWidth() - 16, table.preferredHeight());
}
