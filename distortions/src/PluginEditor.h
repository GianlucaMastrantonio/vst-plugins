#pragma once

#include "PluginProcessor.h"

// La curva di trasferimento del tipo scelto (ingresso in orizzontale, uscita in
// verticale) con la quantità di adesso, e accanto l'onda che esce in questo momento.
class TransferView : public juce::Component, private juce::Timer
{
public:
    explicit TransferView (DistorsioniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    DistorsioniProcessor& proc;
    std::array<float, dist::Engine::scopeSize> wave {};
};

// Il pattern della quantità: un rettangolo per passo, alto quanto la sua quantità,
// con il passo corrente evidenziato.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (DistorsioniProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    DistorsioniProcessor& proc;
    int lastStep = -2, lastAmount = -2;
    juce::String signature;
};

// La curva che riparte a ogni attacco: punti trascinabili. Clic nel vuoto aggiunge
// un punto, doppio clic su un punto lo toglie; il primo e l'ultimo restano ai bordi.
class CurveEditor : public juce::Component, private juce::Timer
{
public:
    explicit CurveEditor (DistorsioniProcessor& p);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void reload() { curve = proc.getUiCurve(); repaint(); }

private:
    void timerCallback() override;
    juce::Rectangle<float> plotArea() const;
    juce::Point<float> toScreen (double x, double y) const;
    int hitPoint (juce::Point<float> p) const;
    void commit();

    DistorsioniProcessor& proc;
    dist::Curve curve;
    int dragIndex = -1;
    double lastPos = -2.0;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<dist::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<dist::TokenInfo> tokens;
};

class DistorsioniEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DistorsioniEditor (DistorsioniProcessor&);
    ~DistorsioniEditor() override;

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
    void updateTypeControls();

    DistorsioniProcessor& proc;

    LabelledCombo type, amountMode, follow, comp, run, startQuant, reference;
    LabelledSlider amount, threshold, folds, symmetry, colour, curveMs, sens, tone, mix, out;
    TextRow harmonicsRow, timesRow, amountsRow;
    juce::Label typeNote;
    juce::Label presetLabel;
    juce::ComboBox presetBox;   // preset solo nel menu del plugin (dalla 0.3)
    int shownPreset = -1;
    juce::TextButton resetCurve;
    TransferView transferView;
    PatternView patternView;
    CurveEditor curveEditor;
    int seenTexts = -1, seenType = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DistorsioniEditor)
};
