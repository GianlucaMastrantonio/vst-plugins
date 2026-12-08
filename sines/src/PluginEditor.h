#pragma once

#include "PluginProcessor.h"

// I seni della nota (l'ultima suonata, o La3 se non ne hai suonate) come barre
// su un asse delle frequenze: sopra il canale sinistro, sotto il destro.
class PartialsView : public juce::Component, private juce::Timer
{
public:
    explicit PartialsView (SeniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    SeniProcessor& proc;
    int lastNote = -2;
    juce::String signature;
};

// La pulsazione nel tempo: un rettangolo per passo, alto quanto il suo accento,
// con il passo corrente evidenziato.
class PulseView : public juce::Component, private juce::Timer
{
public:
    explicit PulseView (SeniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    SeniProcessor& proc;
    int lastStep = -2, lastAccent = -2;
    juce::String signature;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<seni::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<seni::TokenInfo> tokens;
};

class SeniEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SeniEditor (SeniProcessor&);
    ~SeniEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct LabelledCombo  { juce::Label label; juce::ComboBox box; std::unique_ptr<ComboAttachment> attachment; };
    struct LabelledSlider { juce::Label label; juce::Slider slider; std::unique_ptr<SliderAttachment> attachment; };
    struct TextRow
    {
        juce::Label label, reminder;
        juce::TextEditor editor;
        TokenLine translation;
    };

    void timerCallback() override;
    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void setupRow (TextRow&, const juce::String& label, const juce::String& reminder);
    void translateAll();
    void applyRow (TextRow& r);
    void reloadTexts();

    SeniProcessor& proc;

    LabelledCombo mode, sub, voice, run, startQuant, reference;
    LabelledSlider inharm, width, quasi, click, attack, decay, sustain, release, tilt, subLevel, glide, vel, depth, fall, level;
    TextRow partialsRow, timesRow, accentsRow;
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    PartialsView partialsView;
    PulseView pulseView;
    int seenLines = -1, seenMode = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeniEditor)
};
