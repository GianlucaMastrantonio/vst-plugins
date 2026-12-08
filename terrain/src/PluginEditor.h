#pragma once

#include "PluginProcessor.h"

// La mappa del terreno: l'altezza a colori (scuro le valli, chiaro le creste) nelle coordinate
// del suono, ruotata e spostata come la sente il plugin, con sopra la scia del punto che si
// muove mentre suoni e il cerchio della zona quasi pulita attorno al centro.
class MapView : public juce::Component, private juce::Timer
{
public:
    explicit MapView (TerrenoProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    void rebuildImage (const std::array<double, terreno::numTerrains>& w, const terreno::Params& prm);
    TerrenoProcessor& proc;
    juce::Image image;
    juce::String imageSignature;
    std::array<double, terreno::numTerrains> shownWeights {};
    int lastTrailPos = -1;
    juce::uint32 lastMove = 0;
};

// Le due righe del pattern, tempi e terreni, ognuna con il suo passo corrente evidenziato.
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (TerrenoProcessor& p);
    void paint (juce::Graphics& g) override;

private:
    void timerCallback() override;
    TerrenoProcessor& proc;
};

class TokenLine : public juce::Component
{
public:
    void setTokens (std::vector<terreno::TokenInfo> t) { tokens = std::move (t); repaint(); }
    void paint (juce::Graphics& g) override;

private:
    std::vector<terreno::TokenInfo> tokens;
};

class TerrenoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TerrenoEditor (TerrenoProcessor&);
    ~TerrenoEditor() override;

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

    TerrenoProcessor& proc;

    LabelledCombo terrain, ySource, stereo, quality, comp, pattern, run, startQuant, reference;
    LabelledSlider depth, walk, rotation, shiftX, shiftY, delay, spread, mix, out, fade;
    std::array<LabelledSlider, terreno::numTerrains> shapes;
    TextRow timesRow, terrainsRow;
    juce::Label patternNote, coordNote;
    MapView mapView;
    PatternView patternView;
    int seenTexts = -1;
    juce::String seenPatternNote, seenCoordNote;
    int seenLatency = -1;

    juce::Label presetLabel;
    juce::ComboBox presetBox;
    int shownPreset = -1;
    void updatePreset();   // aggiorna il menu dopo un preset o uno stato caricato

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TerrenoEditor)
};
