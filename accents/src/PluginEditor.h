#pragma once

#include "PluginProcessor.h"

// Gli ultimi 2 secondi: forma d'onda dell'ingresso e dell'uscita sovrapposte, con i colpi
// riconosciuti segnati con il loro accento. Sopra, gli accenti sui passi dei tempi, un ciclo
// per riga, cosi' si vede come le due righe scorrono una sull'altra.
class WaveView : public juce::Component, private juce::Timer
{
public:
    explicit WaveView (AccentiProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    AccentiProcessor& proc;
};

// Le due righe del pattern, tempi e accenti, ognuna con il suo passo corrente evidenziato.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (AccentiProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    AccentiProcessor& proc;
    int lastStep = -2, lastAccent = -2;
    bool lastRunning = false;
    juce::String signature;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<accenti::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<accenti::TokenInfo> tokens;
};

class AccentiEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AccentiEditor (AccentiProcessor&);
    ~AccentiEditor() override;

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

    AccentiProcessor& proc;

    std::array<LabelledSlider, 3> attack, tail, length;
    LabelledSlider attackTime, threshold, mix, volume;
    LabelledCombo precision, run, startQuant, reference;
    TextRow timesRow, accentsRow;
    juce::Label shapeNote, runNote;
    juce::Label presetLabel;
    juce::ComboBox presetBox;   // preset solo nel menu del plugin (dalla 0.3)
    int shownPreset = -1;
    WaveView waveView;
    PatternView patternView;
    int seenTexts = -1;
    juce::String seenRunNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AccentiEditor)
};
