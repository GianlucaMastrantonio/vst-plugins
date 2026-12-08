#pragma once

#include "PluginProcessor.h"

// A sinistra la risposta del filtro di adesso (frequenza in orizzontale, dB in
// verticale), a destra dove e' stato il picco negli ultimi due secondi.
class ResponseView : public juce::Component, private juce::Timer
{
public:
    explicit ResponseView (WahProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    WahProcessor& proc;
    static constexpr int historyLen = 90;     // 3 s a 30 Hz
    std::array<float, historyLen> history {};
    int historyPos = 0, historyFill = 0;
};

// Le tre righe del pattern: tempi, posizioni (o note) e accenti, ognuna con il suo
// passo corrente evidenziato. Si ripetono per conto loro.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (WahProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    WahProcessor& proc;
    int lastStep = -2, lastPos = -2, lastAcc = -2;
    juce::String signature;
};

// La curva che riparte a ogni attacco: punti trascinabili. Clic nel vuoto aggiunge
// un punto, doppio clic su un punto lo toglie; il primo e l'ultimo restano ai bordi.
class CurveEditor : public juce::Component, private juce::Timer
{
public:
    explicit CurveEditor (WahProcessor& p);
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

    WahProcessor& proc;
    wah::Curve curve;
    int dragIndex = -1;
    double lastPos = -2.0;
    float lastDepth = -1.0f, lastMs = -1.0f;
    bool lastOn = false;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<wah::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<wah::TokenInfo> tokens;
};

class WahEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WahEditor (WahProcessor&);
    ~WahEditor() override;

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
    void updateModeControls();

    WahProcessor& proc;

    LabelledCombo mode, motion, run, startQuant, reference, curveOn;
    LabelledSlider pedal, ratio, glide, accentAmt, closed, open, resonance, mix, out, curveMs, curveDepth, sens;
    TextRow timesRow, levelsRow, notesRow, accentsRow;
    juce::Label followNote, modeNote;
    juce::TextButton resetCurve;
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna il menu dopo un preset o uno stato caricato
    ResponseView responseView;
    PatternView patternView;
    CurveEditor curveEditor;
    int seenTexts = -1, seenMode = -1, seenMotion = -1;
    juce::String seenModeNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WahEditor)
};
