// Impulsi / Risposta: colori e piccoli aiuti per le interfacce (stile di Raffica).
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace impulsi::look
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour text        { 0xffd8dbe0 };
    const juce::Colour dim         { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour track       { 0xff2f5683 };
    const juce::Colour ok          { 0xff4caf6a };
    const juce::Colour error       { 0xffd9534f };

    inline void styleSlider (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::LinearBar);
        s.setColour (juce::Slider::trackColourId, track);
        s.setColour (juce::Slider::textBoxTextColourId, text);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    inline void styleLabel (juce::Label& l, float size = 13.0f, juce::Colour c = dim)
    {
        l.setColour (juce::Label::textColourId, c);
        l.setFont (juce::FontOptions (size));
    }

    inline void styleEditor (juce::TextEditor& e)
    {
        e.setColour (juce::TextEditor::backgroundColourId, panel);
        e.setColour (juce::TextEditor::textColourId, text);
        e.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        e.setFont (juce::FontOptions (15.0f));
    }
}
