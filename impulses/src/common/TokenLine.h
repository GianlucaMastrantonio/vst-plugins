// Impulsi / Risposta: traduzione dal vivo di una sequenza (dalla 0.2), come negli altri
// plugin: cosa il plugin ha capito di ogni parola, con le parole non valide in rosso e
// il motivo. Sopra c'e' il promemoria fisso dei nomi.
#pragma once

#include "Look.h"
#include "../sounds/SoundEngine.h"

#include <vector>

namespace impulsi
{

inline juce::String sequenceReminder()
{
    return juce::String::fromUTF8 ("click ping sub noise digital burst, two letters are enough (cl pi su no di bu)  ·  . or s rest");
}

class TokenLine : public juce::Component
{
public:
    void setText (const juce::String& text)
    {
        tokens = describeSequence (text.toStdString());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (tokens.empty()) return;
        juce::AttributedString a;
        a.setWordWrap (juce::AttributedString::byWord);
        const juce::FontOptions font (12.5f);
        const juce::FontOptions bold = juce::FontOptions (12.5f).withStyle ("Bold");
        int step = 0;
        for (size_t i = 0; i < tokens.size(); ++i)
        {
            if (i > 0) a.append (juce::String::fromUTF8 ("  ·  "), juce::Font (font), look::dim.withAlpha (0.7f));
            const auto& t = tokens[i];
            juce::String what = juce::String::fromUTF8 (t.what.c_str());
            if (t.ok) what = juce::String (++step) + " " + what;
            a.append (what, t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? look::text.withAlpha (0.85f) : look::error);
        }
        juce::TextLayout layout;
        layout.createLayout (a, (float) getWidth());
        layout.draw (g, getLocalBounds().toFloat());
    }

private:
    std::vector<TokenInfo> tokens;
};

} // namespace impulsi
