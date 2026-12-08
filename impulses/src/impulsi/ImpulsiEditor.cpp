#include "ImpulsiEditor.h"

#ifndef IMPULSI_VERSION_LABEL
 #define IMPULSI_VERSION_LABEL "0.4"
#endif
#ifndef IMPULSI_BUILD_DATE
 #define IMPULSI_BUILD_DATE ""
#endif

using namespace impulsi;

namespace
{
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    constexpr int lh = 18, ch = 26;
    constexpr int yRow = 48;                          // scelta, sequenza, casualita', intona, uscita
    constexpr int yReminder = yRow + lh + ch + 2;     // promemoria fisso
    constexpr int yTranslation = yReminder + 16;      // traduzione dal vivo
    constexpr int yHelp = yTranslation + 48;
    constexpr int yStart = yHelp + 34;                // avvio, quantizza, riferimento, saturazione
    constexpr int yNote = yStart + lh + ch + 4;
    constexpr int yTable = yNote + 24;
}

ImpulsiEditor::ImpulsiEditor (ImpulsiProcessor& p)
    : AudioProcessorEditor (&p), proc (p), table (p.apvts)
{
    auto label = [this] (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        look::styleLabel (l);
        addAndMakeVisible (l);
    };
    label (choiceLabel, "Sound choice");
    label (sequenceLabel, "Sequence (sound names)");
    label (randomLabel, u8 ("Randomness (%)"));
    label (outputLabel, "Output (dB)");
    label (saturationLabel, "Saturation (%)");
    label (help, "");
    help.setFont (juce::FontOptions (12.0f));
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    label (status, "");
    status.setFont (juce::FontOptions (12.0f));
    label (reminder, sequenceReminder());
    reminder.setFont (juce::FontOptions (12.0f));
    reminder.setBorderSize ({ 0, 2, 0, 2 });
    label (runNote, "");
    runNote.setFont (juce::FontOptions (12.0f));
    label (presetLabel, "Preset");
    presetLabel.setJustificationType (juce::Justification::centredRight);

    fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.4)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);

    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p.apvts.getParameter ("choice")))
        choice.addItemList (c->choices, 1);
    addAndMakeVisible (choice);
    choiceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "choice", choice);
    choice.onChange = [this] { updateHelp(); };

    look::styleEditor (sequenceEditor);
    sequenceEditor.setText (p.sequence.getText(), false);
    sequenceEditor.onReturnKey = [this] { applySequence(); };
    sequenceEditor.onFocusLost = [this] { applySequence(); };
    sequenceEditor.onTextChange = [this] { translation.setText (sequenceEditor.getText()); };
    addAndMakeVisible (sequenceEditor);
    addAndMakeVisible (translation);
    translation.setText (sequenceEditor.getText());

    look::styleSlider (randomness);
    addAndMakeVisible (randomness);
    randomAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "randomness", randomness);
    look::styleSlider (output);
    addAndMakeVisible (output);
    outputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "output", output);
    look::styleSlider (saturation);
    addAndMakeVisible (saturation);
    saturationAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "saturation", saturation);

    tune.setColour (juce::ToggleButton::textColourId, look::text);
    tune.setColour (juce::ToggleButton::tickColourId, look::accent);
    addAndMakeVisible (tune);
    tuneAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "tune", tune);

    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    addAndMakeVisible (table);
    setSize (940, yTable + table.preferredHeight() + 12);
    updateHelp();
    applySequence();
    timerCallback();
    startTimerHz (10);
}

void ImpulsiEditor::setupCombo (LabelledCombo& c, const juce::String& id, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    look::styleLabel (c.label);
    addAndMakeVisible (c.label);
    if (auto* pc = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (pc->choices, 1);
    addAndMakeVisible (c.box);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

void ImpulsiEditor::applySequence()
{
    const bool ok = proc.sequence.setText (sequenceEditor.getText());
    sequenceEditor.applyColourToAllText (ok ? look::text : look::error);
    sequenceEditor.setColour (juce::TextEditor::textColourId, ok ? look::text : look::error);
    translation.setText (sequenceEditor.getText());
}

void ImpulsiEditor::updateHelp()
{
    const bool keys = choice.getSelectedItemIndex() == 1;
    for (juce::Component* c : { (juce::Component*) &sequenceEditor, (juce::Component*) &translation, (juce::Component*) &reminder })
    {
        c->setEnabled (! keys);
        c->setAlpha (keys ? 0.4f : 1.0f);
    }
    help.setText (keys
        ? u8 ("White keys: C click, D ping, E sub, F noise, G digital, A burst (B and the black keys do not play). "
              "The octave shifts the pitch: C3 (note 60) does not shift it, every octave up doubles it.")
        : u8 ("Every note advances the sequence by one step: the rhythm comes from the notes of the clip. Enter to apply. "
              "With Tune on, ping and digital take the pitch of the note."),
        juce::dontSendNotification);
}

void ImpulsiEditor::timerCallback()
{
    const int s = proc.lastSound.load();
    const bool running = proc.uiRunning.load(), pending = proc.uiPending.load();
    juce::String st = s == -2 ? juce::String() : juce::String ("last event: ") + soundName (s);
    if (! running)
        st = pending ? u8 ("waiting for start") : u8 ("Start off");
    if (st != shownStatus || s != shownSound)
    {
        shownSound = s;
        shownStatus = st;
        status.setText (st, juce::dontSendNotification);
        status.setColour (juce::Label::textColourId, running ? look::text : look::accent);
    }

    const auto rn = startNote (proc.apvts.getRawParameterValue ("run")->load() > 0.5f,
                               (int) proc.apvts.getRawParameterValue ("startQuant")->load(),
                               proc.apvts.getRawParameterValue ("reference")->load() > 0.5f, "new notes");
    if (runNote.getText() != rn)
        runNote.setText (rn, juce::dontSendNotification);

    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
        if (sequenceEditor.getText() != proc.sequence.getText() && ! sequenceEditor.hasKeyboardFocus (true))
        {
            sequenceEditor.setText (proc.sequence.getText(), false);
            applySequence();
        }
    }
}

void ImpulsiEditor::paint (juce::Graphics& g)
{
    g.fillAll (look::background);
    g.setColour (look::accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (IMPULSI_DISPLAY_NAME, 16, 10, 300, 28, juce::Justification::centredLeft);
    g.setColour (look::dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " IMPULSI_VERSION_LABEL " · built " IMPULSI_BUILD_DATE), 104, 16, 240, 20, juce::Justification::centredLeft);
    g.setColour (look::dim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("start", 16, yStart + lh + 5, 150, 16, juce::Justification::centredLeft);
}

void ImpulsiEditor::resized()
{
    presetLabel.setBounds (getWidth() - 16 - 220 - 66, 12, 60, 24);
    presetBox.setBounds (getWidth() - 16 - 220, 12, 220, 24);

    choiceLabel.setBounds (16, yRow, 150, lh);
    choice.setBounds (16, yRow + lh, 150, ch);
    sequenceLabel.setBounds (180, yRow, 300, lh);
    sequenceEditor.setBounds (180, yRow + lh, 400, ch);
    randomLabel.setBounds (596, yRow, 150, lh);
    randomness.setBounds (596, yRow + lh, 150, ch);
    tune.setBounds (760, yRow + lh, 80, ch);
    outputLabel.setBounds (850, yRow, 74, lh);
    output.setBounds (850, yRow + lh, 74, ch);

    reminder.setBounds (180, yReminder, 744, 15);
    translation.setBounds (182, yTranslation, 742, 46);
    help.setBounds (180, yHelp, 744, 30);

    const int x0 = 180, w = 170, gap = 16;
    run.label.setBounds (x0, yStart, w, lh);
    run.box.setBounds (x0, yStart + lh, w, ch);
    startQuant.label.setBounds (x0 + (w + gap), yStart, w, lh);
    startQuant.box.setBounds (x0 + (w + gap), yStart + lh, w, ch);
    reference.label.setBounds (x0 + 2 * (w + gap), yStart, w, lh);
    reference.box.setBounds (x0 + 2 * (w + gap), yStart + lh, w, ch);
    saturationLabel.setBounds (x0 + 3 * (w + gap), yStart, 186, lh);
    saturation.setBounds (x0 + 3 * (w + gap), yStart + lh, 186, ch);

    runNote.setBounds (180, yNote, 560, 18);
    status.setBounds (750, yNote, 174, 18);
    table.setBounds (8, yTable, getWidth() - 16, table.preferredHeight());
}
