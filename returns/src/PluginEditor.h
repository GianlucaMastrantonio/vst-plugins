#pragma once

#include "PluginProcessor.h"

// Disegno delle eco nel tempo: barre alte quanto il livello, quelle rovesciate
// segnate, i giri di retroazione piu' tenui.
class EchoView : public juce::Component, private juce::Timer
{
public:
    explicit EchoView (RitorniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;

    RitorniProcessor& proc;
    ritorni::Pattern pattern;
    ritorni::Params params;
    double driftMs = 0.0;
    bool frozen = false, running = true;
    bool first = true;
};

// Traduzione dal vivo del pattern: cosa il plugin ha capito di ogni parola, con le
// parole non valide in rosso e il motivo.
class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<ritorni::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<ritorni::TokenInfo> tokens;
};

class RitorniEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RitorniEditor (RitorniProcessor&);
    ~RitorniEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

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
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void applyPattern();
    void translate();
    void updateInfo();

    RitorniProcessor& proc;

    juce::Label patternLabel, reminder, counter, roundsInfo, driftInfo;
    juce::TextEditor patternEditor;
    TokenLine translation;
    LabelledSlider decay, feedback, darkness, dry, wet, fade, drift, driftReturn, wear, randomness;
    LabelledCombo freeze, wearNoise, wearHoles, run, startQuant, reference;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna menu e pattern dopo un preset o uno stato caricato
    EchoView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RitorniEditor)
};
