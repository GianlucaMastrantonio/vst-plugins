#pragma once

#include "RispostaProcessor.h"
#include "../common/SoundTable.h"
#include "../common/TokenLine.h"

class RispostaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RispostaEditor (RispostaProcessor&);
    ~RispostaEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

    static juce::String noteName (double hz);

private:
    void timerCallback() override;

    struct LabelledSlider
    {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct SequenceField
    {
        juce::Label label, reminder;
        juce::TextEditor editor;
        impulsi::TokenLine translation;
        impulsi::SequenceSlot* slot = nullptr;
    };
    struct LabelledCombo
    {
        juce::Label label;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    void setupCombo (LabelledCombo&, const juce::String& id, const juce::String& text);

    void setupSlider (LabelledSlider&, const juce::String& id, const juce::String& text);
    void setupSequence (SequenceField&, impulsi::SequenceSlot&, const juce::String& text);
    static void apply (SequenceField&);

    RispostaProcessor& proc;
    LabelledSlider sensitivity, minDistance, strongDb, randomness, dry, wet, saturation;
    LabelledCombo run, startQuant, reference;
    juce::Label quantLabel, help, status, runNote, presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    bool shownRunning = true, shownPending = false;
    juce::ComboBox quantize;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> quantAtt;
    juce::ToggleButton tune { "Tune" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tuneAtt;
    SequenceField weak, strong;
    impulsi::SoundTable table;
    int shownCount = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RispostaEditor)
};
