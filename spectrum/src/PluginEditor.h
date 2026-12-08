#pragma once

#include "PluginProcessor.h"

// Spettro dal vivo, fotografia tenuta e note dell'accordo, su una scala logaritmica.
class SpectrumView : public juce::Component, private juce::Timer
{
public:
    explicit SpectrumView (SpettroProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    SpettroProcessor& proc;
    std::array<float, spettro::viewPoints> live {}, hold {};
};

// La griglia delle fotografie: un riquadro per passo, il passo corrente evidenziato.
class PhotoGridView : public juce::Component, private juce::Timer
{
public:
    explicit PhotoGridView (SpettroProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    SpettroProcessor& proc;
    int lastStep = -2, lastSize = -1;
    double lastSum = -1.0;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<spettro::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<spettro::TokenInfo> tokens;
};

class SpettroEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SpettroEditor (SpettroProcessor&);
    ~SpettroEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct LabelledCombo  { juce::Label label; juce::ComboBox box; std::unique_ptr<ComboAttachment> attachment; };
    struct LabelledSlider { juce::Label label; juce::Slider slider; std::unique_ptr<SliderAttachment> attachment; };
    struct Toggle         { juce::ToggleButton button; std::unique_ptr<ButtonAttachment> attachment; };

    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void setupToggle (Toggle&, const juce::String& paramId, const juce::String& text);
    void setupText (juce::TextEditor&, juce::Label& label, juce::Label& reminder, const juce::String& title, const juce::String& hint);

    SpettroProcessor& proc;

    Toggle photoOn, strongOn, chordOn, stretchOn;
    LabelledSlider photoMix, photoGlide, strongN, chordAmount, stretch, dry, wet;
    LabelledCombo quality, run, startQuant, reference;

    juce::Label timesLabel, timesReminder, chordLabel, chordReminder;
    juce::TextEditor timesEditor, chordEditor;
    TokenLine timesTranslation, chordTranslation;

    SpectrumView spectrum;
    PhotoGridView grid;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void timerCallback() override;
    void updatePreset();   // aggiorna menu e righe dopo un preset o uno stato caricato

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpettroEditor)
};
