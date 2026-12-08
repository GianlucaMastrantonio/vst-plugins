#pragma once

#include "PluginProcessor.h"

class BandeEditor;

// Le bande sull'asse delle frequenze, ognuna alta quanto e' aperta adesso.
class BandView : public juce::Component, private juce::Timer
{
public:
    explicit BandView (BandeEditor& e);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    BandeEditor& ed;
};

// Corsie dei pattern: due battute per banda, il passo di adesso in evidenza.
class LaneView : public juce::Component, private juce::Timer
{
public:
    LaneView (BandeEditor& e, int rowH) : ed (e), rowHeight (rowH) { startTimerHz (30); }
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    BandeEditor& ed;
    int rowHeight;
};

// Testo tradotto, gli errori in rosso con la spiegazione.
class TokenLine : public juce::Component
{
public:
    void setTokens (juce::String heading, std::vector<bande::TokenInfo> t) { title = std::move (heading); tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    juce::String title;
    std::vector<bande::TokenInfo> tokens;
};

class CellEditor : public juce::TextEditor
{
public:
    CellEditor (BandeEditor& e, int r, int c) : row (r), col (c), ed (e) {}
    void focusGained (FocusChangeType t) override;
    const int row;
    const int col;   // 0..3 = Cell, 4 = frequenze a mano

private:
    BandeEditor& ed;
};

class BandeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BandeEditor (BandeProcessor&);
    ~BandeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void selectCell (int row, int col);
    bande::Layout currentLayout() const;
    int activeBands() const { return proc.currentParams().bands; }

    BandeProcessor& proc;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct LabelledCombo  { juce::Label label; juce::ComboBox box; std::unique_ptr<ComboAttachment> attachment; };
    struct LabelledSlider { juce::Label label; juce::Slider slider; std::unique_ptr<SliderAttachment> attachment; };

    void timerCallback() override;
    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void setupCell (CellEditor& c);
    void applyCell (CellEditor& c);
    void reloadTexts();
    void translate();
    void refreshRowLabels();
    CellEditor* cellFor (int row, int col);

    LabelledCombo bands, dist, run, startQuant, reference;
    LabelledSlider fmin, fmax, depth, mix, out;
    juce::Label freqsLabel, reminder, selTitle, extraNote;
    juce::Label presetLabel;
    juce::ComboBox presetBox;   // preset solo nel menu del plugin (dalla 0.3)
    int shownPreset = -1;
    std::array<juce::Label, 7> headers;
    std::array<juce::Label, bande::maxBands> rowLabels, sumLabels;
    std::vector<std::unique_ptr<CellEditor>> cells;   // 16 x 4, poi le frequenze a mano
    TokenLine translation;
    BandView bandView;
    LaneView lanes;

    int selRow = 0, selCol = 0;
    int seenTexts = -1;
    juce::String seenSig;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandeEditor)
};
