// Impulsi / Risposta: tabella dei sei suoni (colonne) e dei loro controlli (righe).
#pragma once

#include "Look.h"
#include "SoundParams.h"

#include <memory>
#include <vector>

namespace impulsi
{

class SoundTable : public juce::Component
{
public:
    explicit SoundTable (juce::AudioProcessorValueTreeState& apvts);
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int rows = 6;
    int preferredHeight() const { return headerH + rows * rowH; }

private:
    struct Cell
    {
        juce::Label label;
        juce::Slider slider;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    static constexpr int headerH = 24, rowH = 40, labelW = 84;
    std::vector<std::unique_ptr<Cell>> cells;   // riga * numSounds + suono
    juce::Label rowLabels[rows];
};

} // namespace impulsi
