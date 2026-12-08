#include "PluginEditor.h"

#ifndef TERRENO_BUILD_DATE
 #define TERRENO_BUILD_DATE ""
#endif

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour errorColour { 0xffd9534f };
    const juce::Colour sliderCol   { 0xff2f5683 };
    const juce::Colour curveCol    { 0xff5b8fd0 };
    const juce::Colour valleyCol   { 0xff10141c };
    const juce::Colour midCol      { 0xff2c4a6e };
    const juce::Colour crestCol    { 0xffeadcbc };

    constexpr int labelH = 18, controlH = 26, rowStep = 46;
    constexpr int yTop = 50;
    constexpr int mapX = 16, mapSize = 380;
    constexpr int ctrlLabelX = mapX + mapSize + 16;
    constexpr int ctrlLeft = ctrlLabelX + 84;
    constexpr int editorW = 1000;
    constexpr int yLines = yTop + 8 * rowStep + 12, linesH = 132;
    constexpr int yPat = yLines + linesH + 4, patH = 104;
    constexpr int editorH = yPat + patH + 14;
    constexpr double mapRange = 2.5;   // la mappa va da -2,5 a 2,5 unita' del terreno

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    const juce::String timesReminder = u8 ("numbers = sixteenths  ·  1/2 fractions  ·  t triplet, e.g. 2t  ·  "
                                           "s rest: the terrain is silent and the dry sound passes, e.g. 4s");
    const juce::String terrainsReminder = u8 ("1 Waves  ·  2 Steps  ·  3 Ridges  ·  4 Spiral  ·  5 Noise  ·  6 Slope  ·  "
                                              "~ glides in from the previous terrain, e.g. 5~");

    juce::Colour heightColour (double v)
    {
        const float t = (float) juce::jlimit (0.0, 1.0, (v + 1.0) * 0.5);
        return t < 0.5f ? valleyCol.interpolatedWith (midCol, t * 2.0f) : midCol.interpolatedWith (crestCol, (t - 0.5f) * 2.0f);
    }

    juce::String terrainWord (int t) { return u8 (terreno::terrainName (t)); }
}

// ---------------------------------------------------------------- MapView

MapView::MapView (TerrenoProcessor& p) : proc (p) { startTimerHz (30); }

void MapView::timerCallback() { repaint(); }

void MapView::rebuildImage (const std::array<double, terreno::numTerrains>& w, const terreno::Params& prm)
{
    const int n = 128;
    if (! image.isValid()) image = juce::Image (juce::Image::RGB, n, n, false);
    const double theta = (prm.rotationDeg - 0.5 * prm.spreadDeg) * juce::MathConstants<double>::pi / 180.0;
    const double ct = std::cos (theta), sn = std::sin (theta);
    const double cx = juce::jlimit (-1.0, 1.0, prm.shiftX) * terreno::shiftScale;
    const double cy = juce::jlimit (-1.0, 1.0, prm.shiftY) * terreno::shiftScale;
    juce::Image::BitmapData bd (image, juce::Image::BitmapData::writeOnly);
    for (int j = 0; j < n; ++j)
    {
        const double v = mapRange * (1.0 - 2.0 * (j + 0.5) / n);
        for (int i = 0; i < n; ++i)
        {
            const double u = mapRange * (2.0 * (i + 0.5) / n - 1.0);
            const double a = ct * u - sn * v - cx, b = sn * u + ct * v - cy;
            double s = 0.0;
            for (int t = 0; t < terreno::numTerrains; ++t)
                if (w[(size_t) t] > 1e-4)
                    s += w[(size_t) t] * terreno::terrainHeight (t, a, b, prm.shape[(size_t) t]);
            bd.setPixelColour (i, j, heightColour (s));
        }
    }
}

void MapView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);

    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();

    // Pesi dei terreni: quelli del motore se l'audio scorre, altrimenti il terreno scelto.
    std::array<double, terreno::numTerrains> w {};
    double sum = 0.0;
    for (int t = 0; t < terreno::numTerrains; ++t) { w[(size_t) t] = eng.viewWeight (t); sum += w[(size_t) t]; }


    const int tp = eng.trailPosition();
    const auto nowMs = juce::Time::getMillisecondCounter();
    if (tp != lastTrailPos) { lastTrailPos = tp; lastMove = nowMs; }
    const bool audioAlive = nowMs - lastMove < 500;
    if (! audioAlive || sum < 0.5)
    {
        w.fill (0.0);
        w[(size_t) prm.terrain] = 1.0;
    }

    juce::String sig;
    for (auto v : w) sig << juce::roundToInt (v * 100.0) << ",";
    for (auto v : prm.shape) sig << juce::roundToInt (v * 1000.0) << ",";
    sig << juce::roundToInt (prm.rotationDeg * 10.0) << "," << juce::roundToInt (prm.spreadDeg * 10.0) << ","
        << juce::roundToInt (prm.shiftX * 1000.0) << "," << juce::roundToInt (prm.shiftY * 1000.0);
    if (sig != imageSignature || ! image.isValid())
    {
        rebuildImage (w, prm);
        imageSignature = sig;
        shownWeights = w;
    }

    auto mapArea = area.reduced (10.0f).withTrimmedTop (18.0f);
    const float side = std::min (mapArea.getWidth(), mapArea.getHeight());
    auto box = juce::Rectangle<float> (mapArea.getCentreX() - side * 0.5f, mapArea.getY(), side, side);
    g.drawImage (image, box, juce::RectanglePlacement::stretchToFit);

    auto toScreen = [&] (double u, double v)
    {
        return juce::Point<float> (box.getCentreX() + (float) (u / mapRange) * box.getWidth() * 0.5f,
                                   box.getCentreY() - (float) (v / mapRange) * box.getHeight() * 0.5f);
    };

    // assi e zona quasi pulita
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawHorizontalLine ((int) box.getCentreY(), box.getX(), box.getRight());
    g.drawVerticalLine ((int) box.getCentreX(), box.getY(), box.getBottom());
    {
        const float r = (float) (terreno::windowR0 / mapRange) * box.getWidth() * 0.5f;
        juce::Path c;
        c.addEllipse (box.getCentreX() - r, box.getCentreY() - r, 2 * r, 2 * r);
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (c, c, dashes, 2);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.fillPath (c);
    }
    g.setFont (juce::FontOptions (10.5f));
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    const bool coords = prm.stereo == terreno::StereoMode::coordinates;
    g.drawText (coords ? u8 ("x = left") : u8 ("x = signal"), juce::Rectangle<float> (box.getX() + 4.0f, box.getBottom() - 16.0f, box.getWidth() - 8.0f, 14.0f),
                juce::Justification::centredRight);
    g.drawText (coords ? u8 ("y = right") : (prm.ySource == terreno::YSource::envelope ? u8 ("y = envelope") : u8 ("y = delayed signal")),
                juce::Rectangle<float> (box.getX() + 4.0f, box.getY() + 2.0f, box.getWidth() - 8.0f, 14.0f), juce::Justification::centredLeft);

    // scia
    if (audioAlive)
    {
        std::array<float, 256> tu {}, tv {};
        const int np = eng.copyTrail (tu.data(), tv.data(), 256);
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        for (int i = 1; i < np; ++i)
        {
            const auto a = toScreen (tu[(size_t) i - 1], tv[(size_t) i - 1]);
            const auto b = toScreen (tu[(size_t) i], tv[(size_t) i]);
            const float alpha = (float) i / (float) np;
            g.setColour (accent.withAlpha (0.15f + 0.85f * alpha * alpha));
            g.drawLine (a.x, a.y, b.x, b.y, 1.0f + 1.2f * alpha);
        }
        if (np > 0)
        {
            const auto last = toScreen (tu[(size_t) np - 1], tv[(size_t) np - 1]);
            g.setColour (accent);
            g.fillEllipse (last.x - 3.5f, last.y - 3.5f, 7.0f, 7.0f);
        }
        g.restoreState();
    }

    // didascalia
    juce::String caption;
    int first = -1, second = -1;
    for (int t = 0; t < terreno::numTerrains; ++t)
        if (shownWeights[(size_t) t] > 0.005)
        {
            if (first < 0 || shownWeights[(size_t) t] > shownWeights[(size_t) first]) { second = first; first = t; }
            else if (second < 0 || shownWeights[(size_t) t] > shownWeights[(size_t) second]) second = t;
        }
    if (first >= 0 && second >= 0)
        caption << terrainWord (first) << " " << juce::roundToInt (shownWeights[(size_t) first] * 100.0) << u8 (" %  ·  ")
                << terrainWord (second) << " " << juce::roundToInt (shownWeights[(size_t) second] * 100.0) << " %";
    else if (first >= 0)
        caption << terrainWord (first);
    if (audioAlive && eng.viewGate() < 0.5f) caption << (prm.run ? u8 ("  ·  resting: the terrain is silent") : u8 ("  ·  Start off"));
    caption << u8 ("  ·  the circle is the almost-clean zone");
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- PatternView

PatternView::PatternView (TerrenoProcessor& p) : proc (p) { startTimerHz (30); }

void PatternView::timerCallback() { repaint(); }

void PatternView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    const auto cp = proc.currentParams();
    const auto t = proc.getUiTimes();
    const auto s = proc.getUiTerrains();
    const auto& eng = proc.getEngine();
    const int curStep = eng.viewStep(), curTer = eng.viewTerrainStep();
    const bool on = cp.pattern && eng.isRunning() && curStep >= 0;
    const float alpha = on ? 1.0f : 0.45f;

    auto plot = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f);
    auto leftCol = plot.removeFromLeft (64.0f);
    auto timesBox = plot.removeFromTop (28.0f);
    plot.removeFromTop (8.0f);
    auto terBox = plot.withHeight (std::min (plot.getHeight(), 30.0f));

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (dimText);
    g.drawText ("times", leftCol.withY (timesBox.getY()).withHeight (timesBox.getHeight()), juce::Justification::centredLeft);
    g.drawText ("terrains", leftCol.withY (terBox.getY()).withHeight (terBox.getHeight()), juce::Justification::centredLeft);

    if (t.size > 0)
    {
        const double total = terreno::timesSum16 (t);
        double acc = 0.0;
        g.setFont (juce::FontOptions (10.5f));
        for (int i = 0; i < t.size; ++i)
        {
            const auto& st = t.steps[(size_t) i];
            const float x0 = timesBox.getX() + timesBox.getWidth() * (float) (acc / total);
            const float x1 = timesBox.getX() + timesBox.getWidth() * (float) ((acc + st.len16) / total);
            acc += st.len16;
            auto cell = juce::Rectangle<float> (x0, timesBox.getY(), x1 - x0, timesBox.getHeight()).reduced (1.5f, 0.0f);
            if (st.rest) { g.setColour (dimText.withAlpha (0.4f * alpha)); g.drawRoundedRectangle (cell, 3.0f, 1.0f); }
            else { g.setColour (sliderCol.withAlpha (alpha)); g.fillRoundedRectangle (cell, 3.0f); }
            g.setColour (textColour.withAlpha (0.8f * alpha));
            g.drawFittedText (u8 (terreno::formatSixteenths (st.len16)) + (st.rest ? " s" : ""), cell.toNearestInt(), juce::Justification::centred, 1, 0.6f);
            if (on && i == curStep)
            {
                g.setColour (accent);
                g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f);
                const float x = cell.getX() + cell.getWidth() * eng.viewStepFrac();
                g.drawVerticalLine ((int) x, cell.getY(), cell.getBottom());
            }
        }
    }

    if (s.size > 0)
    {
        const float cw = terBox.getWidth() / (float) s.size;
        g.setFont (juce::FontOptions (11.0f));
        for (int i = 0; i < s.size; ++i)
        {
            const auto& st = s.steps[(size_t) i];
            auto cell = juce::Rectangle<float> (terBox.getX() + cw * i, terBox.getY(), cw, terBox.getHeight()).reduced (1.5f, 0.0f);
            const auto col = heightColour (-0.6 + 0.3 * st.terrain);
            if (st.glide)
            {
                // scivolata: una rampa dal colore del terreno di prima a quello del passo
                // (per il primo passo il terreno di prima e' l'ultimo della riga)
                const auto& prev = s.steps[(size_t) ((i + s.size - 1) % s.size)];
                juce::ColourGradient grad (heightColour (-0.6 + 0.3 * prev.terrain).withAlpha (alpha), cell.getX(), 0.0f,
                                           col.withAlpha (alpha), cell.getRight(), 0.0f, false);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (cell, 3.0f);
                juce::Path ramp;
                ramp.startNewSubPath (cell.getX() + 3.0f, cell.getBottom() - 3.0f);
                ramp.lineTo (cell.getRight() - 3.0f, cell.getY() + 3.0f);
                g.setColour (textColour.withAlpha (0.35f * alpha));
                g.strokePath (ramp, juce::PathStrokeType (1.2f));
            }
            else
            {
                g.setColour (col.withAlpha (alpha));
                g.fillRoundedRectangle (cell, 3.0f);
            }
            g.setColour ((st.terrain >= 4 ? background : textColour).withAlpha (0.95f * alpha));
            juce::String label = juce::String (st.terrain + 1) + (st.glide ? "~ " : " ") + terrainWord (st.terrain);
            g.drawFittedText (label, cell.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.5f);
            if (on && i == curTer) { g.setColour (accent); g.drawRoundedRectangle (cell.expanded (1.0f, 1.0f), 3.0f, 2.0f); }
        }
    }

    juce::String caption;
    if (t.size > 0)
    {
        int rests = 0;
        for (int i = 0; i < t.size; ++i) if (t.steps[(size_t) i].rest) ++rests;
        caption << u8 ("time cycle ") << u8 (terreno::formatSixteenths (terreno::timesSum16 (t))) << "/16 in " << t.size << (t.size == 1 ? u8 (" step") : u8 (" steps"));
        if (rests > 0) caption << " (" << rests << (rests == 1 ? u8 (" rest)") : u8 (" rests)"));
    }
    caption << u8 ("  ·  ") << s.size << (s.size == 1 ? u8 (" terrain") : u8 (" terrains"));
    if (! cp.pattern) caption << u8 ("  ·  Pattern off: only the terrain chosen in the menu plays");
    else if (! eng.isRunning()) caption << (cp.run ? u8 ("  ·  waiting for start") : u8 ("  ·  stopped (Start off)"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- TokenLine

void TokenLine::paint (juce::Graphics& g)
{
    if (tokens.empty()) return;
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    const juce::FontOptions font (12.5f);
    const juce::FontOptions bold = juce::FontOptions (12.5f).withStyle ("Bold");
    for (size_t i = 0; i < tokens.size(); ++i)
    {
        if (i > 0) a.append (u8 ("  ·  "), font, dimText.withAlpha (0.7f));
        const auto& t = tokens[i];
        auto what = u8 (t.what);
        if (t.ok && what.length() <= 28) what = what.replaceCharacter (' ', (juce::juce_wchar) 0x00a0);
        a.append (what, t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    juce::TextLayout layout;
    layout.createLayout (a, (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

// ---------------------------------------------------------------- TerrenoEditor

TerrenoEditor::TerrenoEditor (TerrenoProcessor& p)
    : AudioProcessorEditor (&p), proc (p), mapView (p), patternView (p)
{
    setupCombo (terrain, "terrain", "Terrain");
    setupSlider (depth, "depth", u8 ("Depth"));
    setupSlider (walk, "walk", "Path");
    const char* shapeIds[] = { "shapeWaves", "shapeSteps", "shapeRidges", "shapeSpiral", "shapeNoise", "shapeHill" };
    const char* shapeLabels[] = { "1 Waves: density", "2 Steps: number", "3 Ridges: sharpness",
                                  "4 Spiral: turns", "5 Noise: scale", "6 Slope: hill" };
    for (int i = 0; i < terreno::numTerrains; ++i) setupSlider (shapes[(size_t) i], shapeIds[i], u8 (shapeLabels[i]));
    setupSlider (rotation, "rotation", "Rotation");
    setupSlider (shiftX, "shiftX", "Shift x");
    setupSlider (shiftY, "shiftY", "Shift y");
    setupCombo (ySource, "ySource", "Y axis");
    setupSlider (delay, "delay", "Delay");
    setupCombo (stereo, "stereo", "Stereo");
    setupSlider (spread, "spread", "Widen");
    setupCombo (quality, "quality", u8 ("Quality"));
    setupSlider (mix, "mix", "Mix");
    setupCombo (comp, "comp", "Level compensation");
    setupSlider (out, "out", "Volume");
    setupCombo (pattern, "pattern", "Pattern");
    setupSlider (fade, "fade", "Fade");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");

    setupRow (timesRow, "Times", timesReminder);
    setupRow (terrainsRow, "Terrains", terrainsReminder);

    for (auto* l : { &patternNote, &coordNote })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setBorderSize ({ 0, 2, 0, 2 });
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (*l);
    }

    addAndMakeVisible (mapView);
    addAndMakeVisible (patternView);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    terrenopresets::fillPresetBox (presetBox);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (editorW, editorH);
    reloadTexts();
    timerCallback();
    startTimerHz (10);
}

TerrenoEditor::~TerrenoEditor() = default;

void TerrenoEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void TerrenoEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
{
    s.label.setText (text, juce::dontSendNotification);
    s.label.setColour (juce::Label::textColourId, dimText);
    s.label.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (s.label);
    s.slider.setSliderStyle (juce::Slider::LinearBar);
    s.slider.setColour (juce::Slider::trackColourId, sliderCol);
    s.slider.setColour (juce::Slider::textBoxTextColourId, textColour);
    s.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (s.slider);
    s.attachment = std::make_unique<SliderAttachment> (proc.apvts, paramId, s.slider);
}

void TerrenoEditor::setupRow (TextRow& r, const juce::String& label, const juce::String& reminder)
{
    r.label.setText (label, juce::dontSendNotification);
    r.label.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (r.label);
    r.editor.setColour (juce::TextEditor::backgroundColourId, panel);
    r.editor.setColour (juce::TextEditor::textColourId, textColour);
    r.editor.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    r.editor.setFont (juce::FontOptions (16.0f));
    r.editor.onReturnKey = [this, &r] { applyRow (r); };
    r.editor.onFocusLost = [this, &r] { applyRow (r); };
    r.editor.onTextChange = [this] { translateAll(); };
    addAndMakeVisible (r.editor);
    r.reminder.setText (reminder, juce::dontSendNotification);
    r.reminder.setColour (juce::Label::textColourId, dimText);
    r.reminder.setFont (juce::FontOptions (12.0f));
    r.reminder.setBorderSize ({ 0, 2, 0, 2 });
    r.reminder.setJustificationType (juce::Justification::topLeft);
    r.reminder.setMinimumHorizontalScale (1.0f);   // va a capo invece di stringersi
    addAndMakeVisible (r.reminder);
    addAndMakeVisible (r.translation);
}

void TerrenoEditor::applyRow (TextRow& r)
{
    const bool ok = &r == &timesRow ? proc.setTimesText (r.editor.getText()) : proc.setTerrainsText (r.editor.getText());
    r.editor.applyColourToAllText (ok ? textColour : errorColour);
}

void TerrenoEditor::reloadTexts()
{
    timesRow.editor.setText (proc.getTimesText(), false);
    terrainsRow.editor.setText (proc.getTerrainsText(), false);
    for (auto* r : { &timesRow, &terrainsRow }) r->editor.applyColourToAllText (textColour);
    seenTexts = proc.textsVersion();
    translateAll();
}

void TerrenoEditor::translateAll()
{
    auto tt = terreno::describeTimes (timesRow.editor.getText().toStdString());
    if (tt.empty()) tt.push_back ({ "", false, "empty row: write at least one step, for example 4" });
    else
    {
        terreno::TimeLine tl;
        if (terreno::parseTimes (timesRow.editor.getText().toStdString(), tl))
            tt.push_back ({ "", true, "cycle " + terreno::formatSixteenths (terreno::timesSum16 (tl)) + "/16" });
    }
    timesRow.translation.setTokens (std::move (tt));

    auto ts = terreno::describeTerrains (terrainsRow.editor.getText().toStdString());
    if (ts.empty()) ts.push_back ({ "", false, "empty row: write at least one terrain, for example 1" });
    terrainsRow.translation.setTokens (std::move (ts));
}

void TerrenoEditor::updatePreset()
{
    const int pc = proc.presetCounter.load();
    if (pc == shownPreset)
        return;
    shownPreset = pc;
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
}

void TerrenoEditor::timerCallback()
{
    if (proc.textsVersion() != seenTexts) reloadTexts();
    updatePreset();
    const auto cp = proc.currentParams();

    juce::String pn;
    if (! cp.run) pn = u8 ("Start off: the dry sound passes.");
    else if (! cp.pattern) pn = u8 ("Pattern off: the terrain chosen in the Terrain menu always plays.");
    else pn = u8 ("Pattern on: the terrain changes at every step. The fade softens the changes, at 0 the cut is hard.");
    if (pn != seenPatternNote) { patternNote.setText (pn, juce::dontSendNotification); seenPatternNote = pn; }

    juce::String cn;
    if (cp.stereo == terreno::StereoMode::coordinates) cn = u8 ("x from the left, y from the right: the delay does not count.");
    else if (cp.ySource == terreno::YSource::envelope) cn = u8 ("y from the envelope: the delay does not count.");
    if (cn != seenCoordNote) { coordNote.setText (cn, juce::dontSendNotification); seenCoordNote = cn; }

    const int lat = proc.getLatencySamples();
    if (lat != seenLatency) { seenLatency = lat; repaint (0, 0, getWidth(), 46); }
}

void TerrenoEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Terrain", 16, 10, 110, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " TERRENO_VERSION_LABEL " · built " TERRENO_BUILD_DATE), 120, 16, 240, 20, juce::Justification::centredLeft);
    const int lat = proc.getLatencySamples();
    const double ms = lat * 1000.0 / std::max (1.0, proc.currentSampleRate());
    g.drawText (u8 ("latency ") + juce::String (lat) + (lat == 1 ? u8 (" sample (") : u8 (" samples (")) + juce::String (ms, 2) + " ms)",
                362, 16, 220, 20, juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (12.0f));
    const char* sections[] = { "terrain", "shape", "", "position", "coordinates", "output", "pattern", "over time" };
    for (int r = 0; r < 8; ++r)
        g.drawText (u8 (sections[r]), ctrlLabelX, yTop + r * rowStep + labelH + 5, 80, 16, juce::Justification::centredLeft);
    g.drawText ("rows", 16, yLines + labelH + 5, 60, 16, juce::Justification::centredLeft);
}

void TerrenoEditor::resized()
{
    const int right = getWidth() - 16, gap = 10;
    const int colW = (right - ctrlLeft - 3 * gap) / 4;
    auto colX = [&] (int col) { return ctrlLeft + col * (colW + gap); };
    auto spanW = [&] (int span) { return colW * span + gap * (span - 1); };
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int row, int span = 1)
    {
        const int y = yTop + row * rowStep;
        label.setBounds (colX (col), y, spanW (span), labelH);
        control.setBounds (colX (col), y + labelH, spanW (span), controlH);
    };

    mapView.setBounds (mapX, yTop, mapSize, 8 * rowStep);

    place (terrain.label, terrain.box, 0, 0);
    place (depth.label, depth.slider, 1, 0);
    place (walk.label, walk.slider, 2, 0);
    for (int i = 0; i < 3; ++i) place (shapes[(size_t) i].label, shapes[(size_t) i].slider, i, 1);
    for (int i = 3; i < 6; ++i) place (shapes[(size_t) i].label, shapes[(size_t) i].slider, i - 3, 2);
    place (rotation.label, rotation.slider, 0, 3);
    place (shiftX.label, shiftX.slider, 1, 3);
    place (shiftY.label, shiftY.slider, 2, 3);
    place (ySource.label, ySource.box, 0, 4);
    place (delay.label, delay.slider, 1, 4);
    place (stereo.label, stereo.box, 2, 4);
    place (spread.label, spread.slider, 3, 4);
    place (quality.label, quality.box, 0, 5);
    place (mix.label, mix.slider, 1, 5);
    place (comp.label, comp.box, 2, 5);
    place (out.label, out.slider, 3, 5);
    place (pattern.label, pattern.box, 0, 6);
    place (fade.label, fade.slider, 1, 6);
    patternNote.setBounds (colX (2), yTop + 6 * rowStep + 2, spanW (2), rowStep - 2);
    place (run.label, run.box, 0, 7);
    place (startQuant.label, startQuant.box, 1, 7);
    place (reference.label, reference.box, 2, 7);
    coordNote.setBounds (colX (3), yTop + 3 * rowStep + 2, spanW (1), rowStep - 2);

    const int rowsLeft = 76, half = (right - rowsLeft - 16) / 2;
    const int yRem = yLines + labelH + controlH + 3, yTr = yRem + 32;
    auto placeRow = [&] (TextRow& r, int x, int w)
    {
        r.label.setBounds (x, yLines, w, labelH);
        r.editor.setBounds (x, yLines + labelH, w, controlH);
        r.reminder.setBounds (x, yRem, w, 30);
        r.translation.setBounds (x + 2, yTr, w - 2, linesH - (yTr - yLines) - 2);
    };
    placeRow (timesRow, rowsLeft, half);
    placeRow (terrainsRow, rowsLeft + half + 16, half);

    patternView.setBounds (16, yPat, getWidth() - 32, patH);

    presetLabel.setBounds (right - 250 - 60, 10, 56, 26);
    presetBox.setBounds (right - 250, 10, 250, 26);
}
