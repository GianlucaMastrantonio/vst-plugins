#pragma once

#include "PluginProcessor.h"

// Disegno della raffica: lunghezza totale divisa in fette, con la griglia dei
// sedicesimi e, durante la riproduzione, la fetta che suona e il cursore.
class ScheduleView : public juce::Component, private juce::Timer
{
public:
    explicit ScheduleView (RafficaProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    RafficaProcessor& proc;
    std::vector<double> startsQ;
    std::vector<char> reversed;
    std::vector<char> silent;
    int nSlices = 0;
    double totalQ = 2.0;
    raffica::MixMode mix = raffica::MixMode::insert;
};

// Traduzione dal vivo del pattern: cosa il plugin ha capito di ogni parola, con le
// parole non valide in rosso e il motivo.
class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<raffica::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<raffica::TokenInfo> tokens;
};

class RafficaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RafficaEditor (RafficaProcessor&);
    ~RafficaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct LabelledCombo
    {
        juce::Label label;
        juce::ComboBox box;
        std::unique_ptr<ComboAttachment> attachment;
    };

    struct LabelledSlider
    {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<SliderAttachment> attachment;
    };

    void timerCallback() override;
    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void applyPattern();
    void updateVisibility();
    void updateInfo();
    void translatePattern();

    RafficaProcessor& proc;

    LabelledCombo interval, mode, patternEnd, shape, mix, run, startQuant, reference;
    LabelledSlider offset, totalLength, curveStart, curveEnd, fade;

    juce::Label infoLine;
    juce::Label patternLabel, patternCounter, patternWarning, patternHelp, runNote;
    juce::TextEditor patternEditor;
    TokenLine translation;

    ScheduleView schedule;
    juce::ToggleButton showPlayback { juce::String::fromUTF8 ("show playback") };

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna menu e pattern dopo un preset o uno stato caricato

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RafficaEditor)
};
