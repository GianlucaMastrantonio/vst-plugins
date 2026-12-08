#pragma once

#include "PluginProcessor.h"

// Il nastro con la testina di registrazione e le tre testine di lettura alle loro
// distanze, quelle accese illuminate; a destra la retroazione da 0 a 120% con la zona
// dell'autooscillazione e il livello sul nastro.
class TapeView : public juce::Component, private juce::Timer
{
public:
    explicit TapeView (EcoProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    EcoProcessor& proc;
    double scroll = 0.0;
    double lastTick = 0.0;
};

// La riga delle testine nel tempo: tre corsie (testine 1, 2, 3) su tutto il ciclo
// comune delle due righe, con la posizione attuale.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (EcoProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    EcoProcessor& proc;
};

// Traduzione dal vivo di una riga: cosa il plugin ha capito di ogni parola, con le
// parole non valide in rosso e il motivo.
class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<eco::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<eco::TokenInfo> tokens;
};

class EcoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EcoEditor (EcoProcessor&);
    ~EcoEditor() override;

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
    void setupNote (juce::Label&);
    void translateAll();
    void applyRow (TextRow& r);
    void reloadTexts();

    EcoProcessor& proc;

    LabelledCombo mode, time16, head1, head2, head3, run, startQuant, reference;
    LabelledSlider timeMs, feedback, wow, randomness, saturation, tone, mix, out;
    TextRow timesRow, headsRow;
    juce::Label timeNote, runNote, counter;
    TapeView tapeView;
    PatternView patternView;
    int seenTexts = -1;
    juce::Label presetLabel;
    juce::ComboBox presetBox;   // preset solo nel menu del plugin (dalla 0.3)
    int shownPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EcoEditor)
};
