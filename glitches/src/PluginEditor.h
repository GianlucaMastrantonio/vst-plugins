#pragma once

#include "PluginProcessor.h"

// La sequenza degli errori come fila di caselle, colorate per tipo, con il passo
// che sta suonando evidenziato.
class SequenceView : public juce::Component, private juce::Timer
{
public:
    explicit SequenceView (ErroriProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    ErroriProcessor& proc;
    int lastStep = -2, lastKind = -2, lastSize = -1;
    errori::Sequence seq;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<errori::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<errori::TokenInfo> tokens;
};

class ErroriEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ErroriEditor (ErroriProcessor&);
    ~ErroriEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct LabelledCombo  { juce::Label label; juce::ComboBox box; std::unique_ptr<ComboAttachment> attachment; };
    struct LabelledSlider { juce::Label label; juce::Slider slider; std::unique_ptr<SliderAttachment> attachment; };

    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void applySequence();
    void translate();
    void timerCallback() override;   // aggiorna menu e sequenza dopo un preset o uno stato caricato

    ErroriProcessor& proc;

    LabelledCombo grid, run, startQuant, reference;
    LabelledSlider randomness, fade, dry, wet;
    LabelledSlider wSkip, wLoop, wHole, wBits, wNone;
    LabelledSlider skipFrag, skipRep, loopFrag, loopLen, holeLen, bitLen, bitAmount;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;

    juce::Label seqLabel, reminder, help;
    juce::TextEditor seqEditor;
    TokenLine translation;
    SequenceView sequenceView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ErroriEditor)
};
