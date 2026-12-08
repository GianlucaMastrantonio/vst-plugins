#pragma once

#include "PluginProcessor.h"

// La risposta del filtro di adesso (frequenza in orizzontale, dB in verticale), con le
// cinque formanti segnate e il nome della vocale.
class ResponseView : public juce::Component, private juce::Timer
{
public:
    explicit ResponseView (VocaliProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    VocaliProcessor& proc;
};

// Le due righe del pattern: i tempi del ciclo con la vocale che tocca a ogni passo in
// questo giro, e la riga delle vocali con quella di adesso evidenziata.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (VocaliProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    VocaliProcessor& proc;
    int lastStep = -2, lastVowel = -2, lastBase = -2;
    juce::String signature;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<vocali::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<vocali::TokenInfo> tokens;
};

class VocaliEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocaliEditor (VocaliProcessor&);
    ~VocaliEditor() override;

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

    VocaliProcessor& proc;

    LabelledCombo comp, run, startQuant, reference;
    LabelledSlider voce, nettezza, glide, mix, out;
    TextRow timesRow, vowelsRow;
    juce::Label voiceNote;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna il menu dopo un preset o uno stato caricato
    ResponseView responseView;
    PatternView patternView;
    int seenTexts = -1;
    juce::String seenVoiceNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocaliEditor)
};
