#pragma once

#include "ImpulsiProcessor.h"
#include "../common/SoundTable.h"
#include "../common/TokenLine.h"

class ImpulsiEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ImpulsiEditor (ImpulsiProcessor&);
    ~ImpulsiEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applySequence();
    void updateHelp();

    struct LabelledCombo
    {
        juce::Label label;
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    void setupCombo (LabelledCombo&, const juce::String& id, const juce::String& text);

    ImpulsiProcessor& proc;
    juce::Label choiceLabel, sequenceLabel, randomLabel, outputLabel, saturationLabel, help, status, reminder, runNote, presetLabel;
    juce::ComboBox choice, presetBox;
    juce::TextEditor sequenceEditor;
    impulsi::TokenLine translation;
    juce::Slider randomness, output, saturation;
    juce::ToggleButton tune { "Tune" };
    LabelledCombo run, startQuant, reference;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> choiceAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> randomAtt, outputAtt, saturationAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tuneAtt;
    impulsi::SoundTable table;
    int shownSound = -3, shownPreset = -1;
    juce::String shownStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ImpulsiEditor)
};
