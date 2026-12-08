#pragma once

#include "PluginProcessor.h"

// Le note che suonano adesso: in alto le parziali su un asse delle frequenze, sotto la
// tastiera. In giallo le note del passo corrente, in blu quelle che stanno ancora suonando.
class NotesView : public juce::Component, private juce::Timer
{
public:
    explicit NotesView (RisonanzeProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    RisonanzeProcessor& proc;
};

// Le due righe del pattern, tempi e note, ognuna con il suo passo corrente evidenziato.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (RisonanzeProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    RisonanzeProcessor& proc;
    int lastStep = -2, lastChord = -2;
    bool lastRunning = false;
    juce::String signature;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<riso::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<riso::TokenInfo> tokens;
};

class RisonanzeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RisonanzeEditor (RisonanzeProcessor&);
    ~RisonanzeEditor() override;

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

    RisonanzeProcessor& proc;

    LabelledCombo kind, onChange, run, startQuant, reference;
    LabelledSlider decay, bright, glide, input, dry, wet;
    TextRow timesRow, chordsRow;
    juce::Label kindNote, runNote;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna il menu dopo un preset o uno stato caricato
    NotesView notesView;
    PatternView patternView;
    int seenTexts = -1;
    juce::String seenKindNote, seenRunNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RisonanzeEditor)
};
