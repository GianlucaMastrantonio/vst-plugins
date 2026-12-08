#pragma once

#include "PluginProcessor.h"

class ArpeggioEditor;

// Due battute di anteprima: una corsia per riga, i colpi come barre lunghe quanto la durata.
class PreviewView : public juce::Component, private juce::Timer
{
public:
    explicit PreviewView (ArpeggioEditor& e);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    ArpeggioEditor& ed;
};

// Testo tradotto, gli errori in rosso con la spiegazione.
class TokenLine : public juce::Component
{
public:
    void setTokens (juce::String heading, std::vector<arpeggio::TokenInfo> t) { title = std::move (heading); tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;
    int heightFor (int width) const;

private:
    juce::AttributedString build() const;
    juce::String title;
    std::vector<arpeggio::TokenInfo> tokens;
};

// Nota della riga, dal vivo.
class NoteCell : public juce::Component
{
public:
    NoteCell (ArpeggioEditor& e, int r) : ed (e), row (r) {}
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    ArpeggioEditor& ed;
    int row;
};

class CellEditor : public juce::TextEditor
{
public:
    CellEditor (ArpeggioEditor& e, int r, Column c) : row (r), col (c), ed (e) {}
    void focusGained (FocusChangeType t) override;
    const int row;
    const Column col;

private:
    ArpeggioEditor& ed;
};

class ArpeggioEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ArpeggioEditor (ArpeggioProcessor&);
    ~ArpeggioEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void selectCell (int row, Column col);
    int selectedRow() const { return selRow; }
    bool orderMode() const { return proc.currentParams().mode == arpeggio::Mode::order; }

    ArpeggioProcessor& proc;

private:
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct LabelledCombo  { juce::Label label; juce::ComboBox box; std::unique_ptr<ComboAttachment> attachment; };
    struct LabelledSlider { juce::Label label; juce::Slider slider; std::unique_ptr<SliderAttachment> attachment; };

    void timerCallback() override;
    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupCell (CellEditor& c);
    void applyCell (CellEditor& c);
    void reloadTexts();
    void translate();
    void updateMode();
    void updateEnabled();
    juce::String statusLine() const;
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void layoutTranslation();
    CellEditor* cellFor (int row, Column c);

    LabelledCombo mode, numbering, reassign, latch, scaleOn, tonic, scaleType, run, startQuant, reference;
    LabelledCombo restart, restartUnit, swingGrid, velRestart;
    LabelledSlider maxNotes;
    LabelledSlider restartEvery, repetitions, transpSteps, transpDist, swing, randomness, velTime, velTarget;
    juce::Label runNote, reminder;
    std::array<juce::Label, 8> headers;
    std::array<juce::Label, arpeggio::maxRows> rowLabels;
    juce::Label orderRowLabel;
    std::vector<std::unique_ptr<NoteCell>> noteCells;           // 0..7 righe, 8 ordine
    std::vector<std::unique_ptr<CellEditor>> cells;             // 8 x 5 + 6
    std::array<TokenLine, numColumns> translation;              // indice = colonna
    juce::Label notesLine, selTitle;
    PreviewView preview;
    juce::Label presetLabel;
    juce::ComboBox presetBox;   // preset solo nel menu del plugin (dalla 0.4)
    int shownPreset = -1;

    int selRow = 0;
    Column selCol = Column::times;
    int seenTexts = -1;
    bool lastOrderMode = false;
    juce::String seenRunNote, seenSig;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ArpeggioEditor)
};
