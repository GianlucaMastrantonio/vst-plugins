#include "SoundTable.h"

namespace impulsi
{

namespace
{
    const char* rowParts[SoundTable::rows] = { "dur", "pitch", "chr", "level", "pan", "weight" };
    const char* rowNames[SoundTable::rows] = { "length", "pitch", "character", "level", "pan", "weight" };

    juce::String cellLabel (int row, int s)
    {
        const auto& sp = spec (s);
        auto withUnit = [] (const Range& r)
        {
            return juce::String (r.label) + (juce::String (r.unit).isEmpty() ? "" : " (" + juce::String (r.unit) + ")");
        };
        switch (row)
        {
            case 0:  return withUnit (sp.dur);
            case 1:  return withUnit (sp.pitch);
            case 2:  return withUnit (sp.chr);
            case 3:  return "level (dB)";
            case 4:  return "pan";
            default: return juce::String::fromUTF8 ("weight in randomness");
        }
    }
}

SoundTable::SoundTable (juce::AudioProcessorValueTreeState& apvts)
{
    for (int r = 0; r < rows; ++r)
    {
        rowLabels[r].setText (rowNames[r], juce::dontSendNotification);
        look::styleLabel (rowLabels[r], 13.0f);
        addAndMakeVisible (rowLabels[r]);

        for (int s = 0; s < numSounds; ++s)
        {
            auto c = std::make_unique<Cell>();
            c->label.setText (cellLabel (r, s), juce::dontSendNotification);
            look::styleLabel (c->label, 11.0f);
            addAndMakeVisible (c->label);
            look::styleSlider (c->slider);
            addAndMakeVisible (c->slider);
            c->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
                apvts, paramId (s, rowParts[r]), c->slider);
            cells.push_back (std::move (c));
        }
    }
}

void SoundTable::paint (juce::Graphics& g)
{
    const int colW = (getWidth() - labelW) / numSounds;
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    for (int s = 0; s < numSounds; ++s)
    {
        g.setColour (look::accent);
        g.drawText (displayName (s), labelW + s * colW + 4, 0, colW - 8, headerH, juce::Justification::centredLeft);
    }
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    for (int r = 0; r < rows; r += 2)
        g.fillRect (0, headerH + r * rowH, getWidth(), rowH);
}

void SoundTable::resized()
{
    const int colW = (getWidth() - labelW) / numSounds;
    for (int r = 0; r < rows; ++r)
    {
        const int y = headerH + r * rowH;
        rowLabels[r].setBounds (4, y + 10, labelW - 8, 20);
        for (int s = 0; s < numSounds; ++s)
        {
            auto& c = *cells[(size_t) (r * numSounds + s)];
            const int x = labelW + s * colW + 4;
            c.label.setBounds (x, y + 1, colW - 8, 14);
            c.slider.setBounds (x, y + 15, colW - 8, 22);
        }
    }
}

} // namespace impulsi
