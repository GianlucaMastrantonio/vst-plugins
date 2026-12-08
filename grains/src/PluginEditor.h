#pragma once

#include "PluginProcessor.h"

// Il buffer degli ultimi 8 secondi come forma d'onda, con le posizioni da cui
// stanno leggendo i grani.
class BufferView : public juce::Component, private juce::Timer
{
public:
    explicit BufferView (GraniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override { repaint(); }
    GraniProcessor& proc;
};

// Nel modo Pattern: la sequenza dei grani nel tempo (altezza in verticale), con i
// grani al contrario e le pause segnati.
class SequenceView : public juce::Component, private juce::Timer
{
public:
    explicit SequenceView (GraniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    GraniProcessor& proc;
    grani::Lines lines;
    bool first = true;
};

// Traduzione dal vivo di una riga: cosa il plugin ha capito di ogni parola, con le
// parole non valide in rosso e il motivo.
class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<grani::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<grani::TokenInfo> tokens;
};

class GraniEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GraniEditor (GraniProcessor&);
    ~GraniEditor() override;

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

    struct LineEditor
    {
        juce::Label label, reminder;
        juce::TextEditor editor;
        TokenLine translation;
    };

    void timerCallback() override;
    void setupCombo (LabelledCombo&, const juce::String& paramId, const juce::String& text);
    void setupSlider (LabelledSlider&, const juce::String& paramId, const juce::String& text);
    void setupLine (int index, const juce::String& text);
    void applyLine (int index);
    void translateLine (int index);
    void updateVisibility();
    void updateInfo();

    GraniProcessor& proc;

    LabelledCombo mode, legato, shape, direction, freeze, run, startQuant, reference;
    LabelledSlider density, size, position, pitch, randomness, dry, wet;
    std::array<LineEditor, 3> lineEds;
    juce::Label patternHelp, cloudHelp, counter, runNote;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna menu e righe dopo un preset o uno stato caricato

    BufferView bufferView;
    SequenceView sequenceView;
    bool lastPattern = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GraniEditor)
};
