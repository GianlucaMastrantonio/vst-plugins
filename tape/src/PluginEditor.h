#pragma once

#include "PluginProcessor.h"

// La velocita' del nastro nel tempo: una riga per ciclo dei tempi, a partire da quello in corso,
// cosi' si vede come le velocita' scorrono sui passi. Sotto, quanto la lettura e' indietro
// rispetto al presente nel ciclo in corso.
class TapeView : public juce::Component, private juce::Timer
{
public:
    explicit TapeView (NastroProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    NastroProcessor& proc;
};

// Le due righe del pattern, tempi e velocita', ognuna con il suo passo corrente evidenziato.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (NastroProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    NastroProcessor& proc;
    int lastStep = -2, lastSpeed = -2;
    bool lastRunning = false;
    juce::String signature;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<nastro::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<nastro::TokenInfo> tokens;
};

class NastroEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NastroEditor (NastroProcessor&);
    ~NastroEditor() override;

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

    NastroProcessor& proc;

    LabelledCombo mix, antialias, run, startQuant, reference;
    LabelledSlider glide, glideMin, fade, tape;
    TextRow timesRow, speedsRow;
    juce::Label modeNote, runNote;
    TapeView tapeView;
    PatternView patternView;
    int seenTexts = -1;
    juce::String seenModeNote, seenRunNote;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna il menu dopo un preset o uno stato caricato

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NastroEditor)
};
