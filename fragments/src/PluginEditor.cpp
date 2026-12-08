#include "PluginEditor.h"

#ifndef FRAMMENTI_BUILD_DATE
 #define FRAMMENTI_BUILD_DATE ""
#endif

using namespace frammenti;

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour errorColour { 0xffd9534f };
    const juce::Colour sliceCol    { 0xff6f68c9 };
    const juce::Colour loopCol     { 0xff1d9e75 };
    const juce::Colour waveCol     { 0xff5b8fd0 };
    const juce::Colour rowSel      { 0xff33404f };

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    enum Col { cNum = 1, cKey, cStart, cEnd, cDir, cSemis, cVoice, cLStart, cLEnd, cLMode, cLDur, cLFade, cRetrig, cGain, cAtt, cRel, cFine };

    juce::String ms1 (double v) { return juce::String (v, 1); }
    juce::String num (double v, int dec)
    {
        auto s = juce::String (v, dec);
        if (s.containsChar ('.')) { s = s.trimCharactersAtEnd ("0"); if (s.endsWithChar ('.')) s = s.dropLastCharacters (1); }
        return s;
    }


    // ----------------------------------------------------------- celle

    class CellLabel : public juce::Label
    {
    public:
        explicit CellLabel (FrammentiEditor& e) : ed (e)
        {
            setEditable (false, true, false);
            setFont (juce::FontOptions (13.0f));
            setColour (juce::Label::textWhenEditingColourId, textColour);
            setColour (juce::Label::backgroundWhenEditingColourId, panel);
            setColour (juce::Label::outlineWhenEditingColourId, accent);
            onTextChange = [this] { ed.commitCell (row, col, getText()); };
        }
        void update (int r, int c)
        {
            row = r; col = c;
            juce::String typed;
            const bool err = ed.cellError (row, col, typed);
            setText (err ? typed : ed.cellText (row, col), juce::dontSendNotification);
            setColour (juce::Label::textColourId, err ? errorColour : textColour);
            setJustificationType (col == cKey ? juce::Justification::centredLeft : juce::Justification::centredRight);
        }
        void mouseDown (const juce::MouseEvent& m) override
        {
            ed.selectRow (row, m.mods.isCommandDown() || m.mods.isCtrlDown() || m.mods.isShiftDown());
            juce::Label::mouseDown (m);
        }
        int row = 0, col = 0;
    private:
        FrammentiEditor& ed;
    };

    class CellCombo : public juce::ComboBox
    {
    public:
        explicit CellCombo (FrammentiEditor& e) : ed (e)
        {
            setColour (juce::ComboBox::backgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            setColour (juce::ComboBox::textColourId, textColour);
            setColour (juce::ComboBox::arrowColourId, dimText);
            onChange = [this] { if (! updating) ed.setChoice (row, col, getSelectedItemIndex()); };
        }
        void update (int r, int c)
        {
            row = r; col = c;
            updating = true;
            clear (juce::dontSendNotification);
            if (col == cDir) addItemList ({ "forward", "backward" }, 1);
            else if (col == cLMode) addItemList ({ "none", "forward", "backward", "ping-pong" }, 1);
            else if (col == cFine) addItemList ({ "one-shot", "with the note" }, 1);
            else addItemList ({ "cut", "overlap" }, 1);
            const auto& d = ed.proc.getDefs()[(size_t) row];
            const int idx = col == cDir ? (d.reverse ? 1 : 0) : col == cLMode ? (int) d.loopMode
                          : col == cFine ? (d.endMode == EndMode::followNote ? 1 : 0)
                          : (d.retrigger == Retrigger::cut ? 0 : 1);
            setSelectedItemIndex (idx, juce::dontSendNotification);
            updating = false;
        }
        int row = 0, col = 0;
    private:
        FrammentiEditor& ed;
        bool updating = false;
    };

    class CellToggle : public juce::ToggleButton
    {
    public:
        explicit CellToggle (FrammentiEditor& e) : ed (e)
        {
            setColour (juce::ToggleButton::textColourId, textColour);
            setColour (juce::ToggleButton::tickColourId, accent);
            onClick = [this] { ed.setChoice (row, cVoice, getToggleState() ? 1 : 0); };
        }
        void update (int r) { row = r; setToggleState (ed.proc.getDefs()[(size_t) row].keepVoice, juce::dontSendNotification); }
        int row = 0;
    private:
        FrammentiEditor& ed;
    };
}

// ============================================================ aspetto

struct FrammentiLook : juce::LookAndFeel_V4
{
    FrammentiLook()
    {
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, textColour);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, rowSel);
        setColour (juce::PopupMenu::highlightedTextColourId, textColour);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.0f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (13.0f); }
};


// ================================================================= WaveView

WaveView::WaveView (FrammentiEditor& e) : ed (e) { startTimerHz (30); }

void WaveView::resetView()
{
    const auto s = ed.proc.getSample();
    viewStartMs = 0.0;
    viewEndMs = s != nullptr ? juce::jmax (1.0, s->lengthMs()) : 1000.0;
    peaksValid = false;
    repaint();
}

void WaveView::showRow (int row)
{
    const auto& defs = ed.proc.getDefs();
    if (row < 0 || row >= (int) defs.size()) return;
    const auto& d = defs[(size_t) row];
    if (d.endMs < viewStartMs || d.startMs > viewEndMs)
    {
        const double w = viewEndMs - viewStartMs;
        const auto s = ed.proc.getSample();
        const double len = s != nullptr ? s->lengthMs() : w;
        viewStartMs = juce::jlimit (0.0, juce::jmax (0.0, len - w), d.startMs - 0.1 * w);
        viewEndMs = viewStartMs + w;
        peaksValid = false;
    }
    repaint();
}

juce::Rectangle<float> WaveView::waveArea() const
{
    auto r = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
    r.removeFromTop ((float) numLanes * 16.0f + 4.0f);
    r.removeFromBottom (16.0f);
    return r;
}

double WaveView::xToMs (float x) const
{
    const auto a = waveArea();
    return viewStartMs + (viewEndMs - viewStartMs) * (double) ((x - a.getX()) / a.getWidth());
}

float WaveView::msToX (double ms) const
{
    const auto a = waveArea();
    return a.getX() + a.getWidth() * (float) ((ms - viewStartMs) / (viewEndMs - viewStartMs));
}

void WaveView::layoutLanes()
{
    const auto& defs = ed.proc.getDefs();
    lane.assign (defs.size(), 0);
    std::vector<int> order (defs.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = (int) i;
    std::sort (order.begin(), order.end(), [&] (int a, int b) { return defs[(size_t) a].startMs < defs[(size_t) b].startMs; });
    std::vector<double> laneEnd;
    for (int i : order)
    {
        const auto& d = defs[(size_t) i];
        double s = d.startMs, e = d.endMs;
        if (i == dragRow) { if (dragEdge < 0) s = dragMs; else e = dragMs; }
        int l = 0;
        while (l < (int) laneEnd.size() && laneEnd[(size_t) l] > s) ++l;
        if (l == (int) laneEnd.size()) laneEnd.push_back (e); else laneEnd[(size_t) l] = e;
        lane[(size_t) i] = l;
    }
    numLanes = juce::jlimit (1, 8, (int) laneEnd.size());
}

juce::Rectangle<float> WaveView::barRect (int row) const
{
    const auto& d = ed.proc.getDefs()[(size_t) row];
    double s = d.startMs, e = d.endMs;
    if (row == dragRow) { if (dragEdge < 0) s = dragMs; else e = dragMs; }
    const float x0 = msToX (s), x1 = msToX (e);
    const int l = juce::jmin (lane[(size_t) row], numLanes - 1);
    return { x0, 6.0f + (float) l * 16.0f, juce::jmax (2.0f, x1 - x0), 13.0f };
}

int WaveView::hitBar (juce::Point<float> p, int& edge) const
{
    const auto& defs = ed.proc.getDefs();
    for (int i = (int) defs.size() - 1; i >= 0; --i)
    {
        if (i >= (int) lane.size()) continue;
        const auto r = barRect (i);
        if (r.expanded (5.0f, 2.0f).contains (p))
        {
            edge = std::abs (p.x - r.getX()) <= 5.0f ? -1 : std::abs (p.x - r.getRight()) <= 5.0f ? 1 : 0;
            return i;
        }
    }
    // anche sulla forma d'onda: i bordi dello slice selezionato
    const auto sel = ed.selectedUids();
    if (waveArea().contains (p))
        for (int i = 0; i < (int) defs.size(); ++i)
            if (sel.count (defs[(size_t) i].uid) && i < (int) lane.size())
            {
                const auto r = barRect (i);
                if (std::abs (p.x - r.getX()) <= 5.0f) { edge = -1; return i; }
                if (std::abs (p.x - r.getRight()) <= 5.0f) { edge = 1; return i; }
            }
    return -1;
}

void WaveView::paint (juce::Graphics& g)
{
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    layoutLanes();
    const auto a = waveArea();
    const auto s = ed.proc.getSample();
    if (s == nullptr)
    {
        g.setColour (dimText);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (u8 ("drag a sound here (wav, aiff, flac, mp3) or use \"load\""), getLocalBounds(), juce::Justification::centred);
        return;
    }
    // forma d'onda
    const int W = juce::jmax (1, (int) a.getWidth());
    if (! peaksValid || ! juce::exactlyEqual (peaksStart, viewStartMs) || ! juce::exactlyEqual (peaksEnd, viewEndMs) || peaksSample != s.get() || (int) peaks.size() != W)
    {
        peaks.assign ((size_t) W, { 0.0f, 0.0f });
        const double sr = s->sampleRate;
        const int64_t len = s->length();
        for (int x = 0; x < W; ++x)
        {
            const int64_t f0 = (int64_t) ((viewStartMs + (viewEndMs - viewStartMs) * x / W) * sr / 1000.0);
            const int64_t f1 = juce::jmax (f0 + 1, (int64_t) ((viewStartMs + (viewEndMs - viewStartMs) * (x + 1) / W) * sr / 1000.0));
            const int64_t stride = juce::jmax<int64_t> (1, (f1 - f0) / 64);
            float lo = 0.0f, hi = 0.0f;
            for (int64_t f = juce::jmax<int64_t> (0, f0); f < juce::jmin (len, f1); f += stride)
            {
                float v = 0.0f;
                for (const auto& c : s->ch) v += c[(size_t) f];
                v /= (float) s->channels();
                lo = juce::jmin (lo, v); hi = juce::jmax (hi, v);
            }
            peaks[(size_t) x] = { lo, hi };
        }
        peaksValid = true; peaksStart = viewStartMs; peaksEnd = viewEndMs; peaksSample = s.get();
    }
    const auto& defs = ed.proc.getDefs();
    const auto sel = ed.selectedUids();
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<float> (a.getX(), 0.0f, a.getWidth(), (float) getHeight()).getSmallestIntegerContainer());
    // zone degli slice selezionati sulla forma d'onda
    for (int i = 0; i < (int) defs.size(); ++i)
        if (sel.count (defs[(size_t) i].uid))
        {
            const auto r = barRect (i);
            g.setColour (sliceCol.withAlpha (0.16f));
            g.fillRect (juce::Rectangle<float> (r.getX(), a.getY(), r.getWidth(), a.getHeight()));
            if (defs[(size_t) i].loopMode != LoopMode::none)
            {
                const float lx0 = msToX (defs[(size_t) i].loopStartMs), lx1 = msToX (defs[(size_t) i].loopEndMs);
                g.setColour (loopCol.withAlpha (0.18f));
                g.fillRect (juce::Rectangle<float> (lx0, a.getY(), juce::jmax (1.0f, lx1 - lx0), a.getHeight()));
            }
        }
    const float mid = a.getCentreY(), half = a.getHeight() * 0.5f;
    g.setColour (waveCol.withAlpha (0.85f));
    for (int x = 0; x < W; ++x)
    {
        const auto& p = peaks[(size_t) x];
        g.drawVerticalLine ((int) a.getX() + x, mid - p.second * half, mid - p.first * half + 1.0f);
    }
    // barre degli slice
    for (int i = 0; i < (int) defs.size(); ++i)
    {
        const auto& d = defs[(size_t) i];
        const auto r = barRect (i);
        if (r.getRight() < a.getX() || r.getX() > a.getRight()) continue;
        const bool isSel = sel.count (d.uid) > 0;
        g.setColour (isSel ? accent : sliceCol);
        g.fillRoundedRectangle (r, 3.0f);
        if (d.loopMode != LoopMode::none)
        {
            const float lx0 = msToX (d.loopStartMs), lx1 = msToX (d.loopEndMs);
            g.setColour (loopCol);
            g.fillRect (juce::Rectangle<float> (lx0, r.getBottom() - 3.0f, juce::jmax (1.0f, lx1 - lx0), 3.0f));
        }
        g.setColour (isSel ? juce::Colour (0xff1c1f24) : juce::Colours::white);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        float tx = juce::jmax (r.getX(), a.getX()) + 3.0f;   // l'etichetta resta visibile se lo slice inizia prima della vista
        if (d.reverse)
        {
            juce::Path tri;   // triangolo verso sinistra: slice al contrario
            tri.addTriangle (tx, r.getCentreY(), tx + 6.0f, r.getY() + 2.5f, tx + 6.0f, r.getBottom() - 2.5f);
            g.fillPath (tri);
            tx += 9.0f;
        }
        if (r.getRight() - tx > 24.0f)
            g.drawText (juce::String (i + 1) + " " + juce::String (keyName (d.key)), juce::Rectangle<float> (tx, r.getY(), r.getRight() - tx - 2.0f, r.getHeight()),
                        juce::Justification::centredLeft, true);
    }
    // testine che suonano
    const double sr = s->sampleRate;
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    for (const auto& c : ed.proc.getEngine().cursors())
    {
        const int row = c.slice.load();
        if (row < 0) continue;
        const float x = msToX (1000.0 * c.pos.load() / sr);
        if (x >= a.getX() && x <= a.getRight()) g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
    }
    g.restoreState();
    // righello
    g.setColour (dimText);
    g.setFont (juce::FontOptions (10.5f));
    const double span = (viewEndMs - viewStartMs) / 1000.0;
    double step = 0.001;
    for (double st : { 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0, 60.0 })
    { step = st; if (span / st * 80.0 <= a.getWidth()) break; }
    for (double t = std::ceil (viewStartMs / 1000.0 / step) * step; t <= viewEndMs / 1000.0; t += step)
    {
        const float x = msToX (t * 1000.0);
        g.drawVerticalLine ((int) x, a.getBottom(), a.getBottom() + 4.0f);
        g.drawText (num (t, step < 0.01 ? 3 : step < 0.1 ? 2 : step < 1 ? 1 : 0) + " s", juce::Rectangle<float> (x + 2, a.getBottom() + 1, 60, 14), juce::Justification::centredLeft);
    }
}

void WaveView::timerCallback()
{
    juce::String sig;
    for (const auto& c : ed.proc.getEngine().cursors()) { const int r = c.slice.load(); if (r >= 0) sig << r << ":" << (int) c.pos.load() << " "; }
    if (sig != cursorSig) { cursorSig = sig; repaint(); }
}

void WaveView::mouseDown (const juce::MouseEvent& m)
{
    int edge = 0;
    const int row = hitBar (m.position, edge);
    if (row >= 0)
    {
        ed.selectRow (row, m.mods.isCommandDown() || m.mods.isCtrlDown() || m.mods.isShiftDown());
        if (edge != 0) { dragRow = row; dragEdge = edge; dragMs = edge < 0 ? ed.proc.getDefs()[(size_t) row].startMs : ed.proc.getDefs()[(size_t) row].endMs; }
    }
}

void WaveView::mouseMove (const juce::MouseEvent& m)
{
    int edge = 0;
    const int row = hitBar (m.position, edge);
    setMouseCursor (row >= 0 && edge != 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void WaveView::mouseDrag (const juce::MouseEvent& m)
{
    if (dragRow < 0) return;
    const auto s = ed.proc.getSample();
    const double len = s != nullptr ? s->lengthMs() : 0.0;
    dragMs = juce::jlimit (0.0, len, xToMs (m.position.x));
    repaint();
}

void WaveView::mouseUp (const juce::MouseEvent&)
{
    if (dragRow >= 0)
    {
        const int row = dragRow, edge = dragEdge;
        dragRow = -1;
        ed.setEdge (row, edge, dragMs);
    }
}

void WaveView::mouseDoubleClick (const juce::MouseEvent& m)
{
    int edge = 0;
    if (hitBar (m.position, edge) >= 0 || ! waveArea().contains (m.position) || ed.proc.getSample() == nullptr) return;
    ed.addSliceAt (xToMs (m.position.x));
}

void WaveView::mouseWheelMove (const juce::MouseEvent& m, const juce::MouseWheelDetails& w)
{
    const auto s = ed.proc.getSample();
    if (s == nullptr) return;
    const double len = juce::jmax (1.0, s->lengthMs());
    const double span = viewEndMs - viewStartMs;
    if (m.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const double d = -(std::abs (w.deltaX) > 0 ? w.deltaX : w.deltaY) * span * 0.5;
        viewStartMs = juce::jlimit (0.0, len - span, viewStartMs + d);
        viewEndMs = viewStartMs + span;
    }
    else
    {
        const double at = xToMs (m.position.x);
        const double k = std::pow (0.5, w.deltaY * 2.0);
        const double ns = juce::jlimit (2.0, len, span * k);
        const double frac = (at - viewStartMs) / span;
        viewStartMs = juce::jlimit (0.0, len - ns, at - frac * ns);
        viewEndMs = viewStartMs + ns;
    }
    peaksValid = false;
    repaint();
}

// ============================================================ FrammentiEditor

FrammentiEditor::FrammentiEditor (FrammentiProcessor& p)
    : AudioProcessorEditor (&p), lookFeel (std::make_unique<FrammentiLook>()), proc (p), wave (*this)
{
    setLookAndFeel (lookFeel.get());
    for (auto* b : { &loadButton, &proposeButton, &addButton, &deleteButton, &undoButton })
    {
        b->setColour (juce::TextButton::buttonColourId, panel);
        b->setColour (juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible (*b);
    }
    loadButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> (u8 ("Choose a sound"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.caf");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadChosen (fc.getResult()); });
    };
    proposeButton.onClick = [this]
    {
        if (! proc.hasSample()) { status (u8 ("load a sound first"), true); return; }
        proc.propose (sensitivity.getValue() / 100.0);
        errors.clear();
        refreshAll();
        status (u8 ("proposed ") + juce::String ((int) proc.getDefs().size()) + u8 (" slices, one per key from C3 up (undo to go back to the previous table)"), false);
    };
    addButton.onClick = [this]
    {
        if (! proc.hasSample()) { status (u8 ("load a sound first"), true); return; }
        double at = 0.0;
        const auto& d = proc.getDefs();
        const auto sel = selectedUids();
        for (const auto& x : d) if (sel.count (x.uid)) at = juce::jmax (at, x.endMs);
        addSliceAt (at);
    };
    deleteButton.onClick = [this] { deleteSelected(); };
    undoButton.onClick = [this]
    {
        const auto before = proc.getSample();
        proc.undo();
        if (proc.getSample() != before) wave.resetView();
        shownPreset = proc.presetCounter.load();
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
        errors.clear();
        refreshAll();
        status (u8 ("previous table restored"), false);
    };

    sensitivity.setSliderStyle (juce::Slider::LinearBar);
    sensitivity.setRange (0.0, 100.0, 1.0);
    sensitivity.setValue (50.0, juce::dontSendNotification);
    sensitivity.setTextValueSuffix (" %");
    sensitivity.setColour (juce::Slider::trackColourId, juce::Colour (0xff2f5683));
    sensitivity.setColour (juce::Slider::textBoxTextColourId, textColour);
    sensitivity.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (sensitivity);
    sensLabel.setText (u8 ("sensitivity"), juce::dontSendNotification);
    sensLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (sensLabel);

    volume.setSliderStyle (juce::Slider::LinearBar);
    volume.setColour (juce::Slider::trackColourId, juce::Colour (0xff2f5683));
    volume.setColour (juce::Slider::textBoxTextColourId, textColour);
    volume.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (volume);
    volumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "volume", volume);
    volume.setTextValueSuffix (" dB");
    volumeLabel.setText ("volume", juce::dontSendNotification);
    volumeLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (volumeLabel);

    // preset: solo nel menu del plugin (vedi Presets.h)
    presetLabel.setText ("preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    addAndMakeVisible (presetLabel);
    frammentipresets::fillPresetBox (presetBox);
    presetBox.setColour (juce::ComboBox::backgroundColourId, panel);
    presetBox.setColour (juce::ComboBox::textColourId, textColour);
    presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    shownPreset = proc.presetCounter.load();
    presetBox.onChange = [this] { choosePreset (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    addAndMakeVisible (wave);

    auto& h = table.getHeader();
    struct C { int id; const char* name; int w; };
    const C cols[] = { { cNum, "#", 28 }, { cKey, "key", 52 }, { cStart, "start ms", 72 }, { cEnd, "end ms", 72 },
                       { cDir, "direction", 80 }, { cSemis, "transp. st", 62 }, { cVoice, "voce", 44 },
                       { cLStart, "loop start", 82 }, { cLEnd, "loop end", 76 }, { cLMode, "repeats", 112 },
                       { cLDur, "length", 62 }, { cLFade, "x-fade ms", 58 }, { cFine, "end", 92 }, { cRetrig, "retrigger", 90 },
                       { cGain, "vol dB", 54 }, { cAtt, "att. ms", 54 }, { cRel, "rel. ms", 54 } };
    for (const auto& c : cols) h.addColumn (u8 (c.name), c.id, c.w, c.w, 400, juce::TableHeaderComponent::notSortable);
    h.setStretchToFitActive (true);
    table.setModel (this);
    table.setMultipleSelectionEnabled (true);
    table.setRowHeight (24);
    table.setColour (juce::ListBox::backgroundColourId, panel);
    table.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    h.setColour (juce::TableHeaderComponent::backgroundColourId, background);
    h.setColour (juce::TableHeaderComponent::textColourId, dimText);
    h.setColour (juce::TableHeaderComponent::outlineColourId, panel);
    addAndMakeVisible (table);

    statusLine.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (statusLine);
    reminder.setFont (juce::FontOptions (12.0f));
    reminder.setColour (juce::Label::textColourId, dimText);
    reminder.setJustificationType (juce::Justification::topLeft);
    reminder.setText (u8 ("times in ms (snapped to the zero crossing)  \xC2\xB7  transp.: semitones, decimals for cents (e.g. -3.5)  \xC2\xB7  "
                          "length: sixteenths, 1/2 fractions, t triplet (e.g. 2t)  \xC2\xB7  key: C3, F#2, Bb1 or a number (60 = C3 as in Ableton)\n"
                          "end: one-shot = the note does not matter, the loop repeats for the length  \xC2\xB7  "
                          "with the note = repeats while you hold the key (or the pedal), when you let go the release starts\n"
                          "double-click a cell to edit it  \xC2\xB7  double-click the waveform to add a slice  \xC2\xB7  drag the edges of the bars  \xC2\xB7  "
                          "wheel to zoom, Shift+wheel to scroll"), juce::dontSendNotification);
    addAndMakeVisible (reminder);

    setResizable (true, true);
    setResizeLimits (900, 520, 2600, 1800);
    setSize (1180, 640);
    wave.resetView();
    refreshAll();
    status (proc.hasSample() ? u8 ("ready") : u8 ("load a sound to begin"), false);
    startTimerHz (4);
}

FrammentiEditor::~FrammentiEditor() { table.setModel (nullptr); setLookAndFeel (nullptr); }

void FrammentiEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Fragments", 16, 8, 140, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String::fromUTF8 ("version " FRAMMENTI_VERSION_LABEL " · built " FRAMMENTI_BUILD_DATE), 140, 14, 240, 20, juce::Justification::centredLeft);
    const auto s = proc.getSample();
    juce::String info = s == nullptr ? u8 ("no sound loaded")
        : juce::String::fromUTF8 (s->name.c_str()) + "  \xC2\xB7  " + num (s->lengthMs() / 1000.0, 2) + " s  \xC2\xB7  "
              + juce::String (juce::roundToInt (s->sampleRate)) + " Hz  \xC2\xB7  " + (s->channels() > 1 ? "stereo" : "mono")
              + "  \xC2\xB7  " + juce::String ((int) proc.getDefs().size()) + " / 64 slice";
    g.drawText (juce::String::fromUTF8 (info.toRawUTF8()), 650, 14, getWidth() - 892, 20, juce::Justification::centredLeft, true);
}

void FrammentiEditor::resized()
{
    const int w = getWidth(), h = getHeight();
    volumeLabel.setBounds (w - 230, 12, 56, 24);
    volume.setBounds (w - 172, 12, 156, 24);
    presetLabel.setBounds (384, 12, 46, 24);
    presetBox.setBounds (432, 12, 210, 24);
    int x = 16; const int y = 44;
    loadButton.setBounds (x, y, 80, 26); x += 88;
    proposeButton.setBounds (x, y, 116, 26); x += 122;
    sensLabel.setBounds (x, y, 82, 26); x += 82;
    sensitivity.setBounds (x, y, 110, 26); x += 122;
    addButton.setBounds (x, y, 90, 26); x += 98;
    deleteButton.setBounds (x, y, 150, 26); x += 158;
    undoButton.setBounds (x, y, 90, 26);
    const int waveH = juce::jlimit (150, 320, (int) (h * 0.33));
    wave.setBounds (16, 80, w - 32, waveH);
    const int tableTop = 80 + waveH + 8;
    const int remH = w < 1130 ? 68 : 52;   // il promemoria va su quattro righe nelle finestre strette
    const int bottom = h - 8 - remH - 20;
    table.setBounds (16, tableTop, w - 32, juce::jmax (80, bottom - tableTop));
    statusLine.setBounds (16, bottom + 2, w - 32, 18);
    reminder.setBounds (16, bottom + 20, w - 32, remH);
}

bool FrammentiEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;caf")) return true;
    return false;
}

void FrammentiEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;caf")) { loadChosen (juce::File (f)); return; }
}

void FrammentiEditor::loadChosen (const juce::File& f)
{
    const auto err = proc.loadFile (f);
    errors.clear();
    wave.resetView();
    refreshAll();
    if (err.isNotEmpty()) status (err, true);
    else status (u8 ("loaded ") + f.getFileName() + u8 (": press \"propose slices\" or double-click the waveform (undo to go back to the previous sound)"), false);
}

void FrammentiEditor::status (const juce::String& text, bool error)
{
    statusLine.setText (text, juce::dontSendNotification);
    statusLine.setColour (juce::Label::textColourId, error ? errorColour : dimText);
}

std::set<int> FrammentiEditor::selectedUids() const
{
    std::set<int> out;
    const auto& d = proc.getDefs();
    const auto rows = table.getSelectedRows();
    for (int i = 0; i < rows.size(); ++i)
        if (rows[i] >= 0 && rows[i] < (int) d.size()) out.insert (d[(size_t) rows[i]].uid);
    return out;
}

int FrammentiEditor::rowOfUid (int uid) const
{
    const auto& d = proc.getDefs();
    for (int i = 0; i < (int) d.size(); ++i) if (d[(size_t) i].uid == uid) return i;
    return -1;
}

void FrammentiEditor::selectRow (int row, bool add)
{
    if (add) { if (table.isRowSelected (row)) table.deselectRow (row); else table.selectRow (row, false, false); }
    else if (! table.isRowSelected (row) || table.getNumSelectedRows() > 1) table.selectRow (row, false, true);
    table.scrollToEnsureRowIsOnscreen (row);
    wave.repaint();
}

void FrammentiEditor::refreshAll()
{
    const auto sel = selectedUids();
    table.updateContent();
    juce::SparseSet<int> rows;
    for (int uid : sel) { const int r = rowOfUid (uid); if (r >= 0) rows.addRange ({ r, r + 1 }); }
    table.setSelectedRows (rows, juce::dontSendNotification);
    table.repaint();
    wave.repaint();
    undoButton.setEnabled (proc.canUndo());
    lastNumRows = (int) proc.getDefs().size();
    repaint();
}

void FrammentiEditor::timerCallback()
{
    if ((int) proc.getDefs().size() != lastNumRows) { wave.resetView(); refreshAll(); }
    undoButton.setEnabled (proc.canUndo());
    if (proc.presetCounter.load() != shownPreset)   // stato caricato, annulla, suono nuovo
    {
        shownPreset = proc.presetCounter.load();
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
        refreshAll();
    }
}

void FrammentiEditor::choosePreset (int index)
{
    if (index < 0) return;
    const auto err = proc.applyPreset (index);
    shownPreset = proc.presetCounter.load();
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    errors.clear();
    if (frammentipresets::rewritesSlices (index)) wave.resetView();
    refreshAll();
    if (err.isNotEmpty()) { status (err, true); return; }
    status (u8 ("preset ") + frammentipresets::presetName (index) + ": " + frammentipresets::presetDescription (index)
                + u8 (" (undo to go back to the previous table)"), false);
}

void FrammentiEditor::addSliceAt (double ms)
{
    auto d = proc.getDefs();
    if ((int) d.size() >= maxSlices) { status (u8 ("there are already 64 slices, the maximum"), true); return; }
    auto s = proc.newSlice (ms, ms + 500.0);
    d.push_back (s);
    proc.setDefs (d, true);
    // l'ultimo uid assegnato e' il piu' alto
    int best = -1, bestUid = -1;
    for (int i = 0; i < (int) proc.getDefs().size(); ++i) if (proc.getDefs()[(size_t) i].uid > bestUid) { bestUid = proc.getDefs()[(size_t) i].uid; best = i; }
    refreshAll();
    if (best >= 0) { table.selectRow (best); table.scrollToEnsureRowIsOnscreen (best); wave.showRow (best); }
    status (u8 ("added slice ") + juce::String (best + 1) + u8 (" on key ") + juce::String (keyName (proc.getDefs()[(size_t) best].key)), false);
}

void FrammentiEditor::setEdge (int row, int edge, double ms)
{
    auto d = proc.getDefs();
    if (row < 0 || row >= (int) d.size()) return;
    auto& x = d[(size_t) row];
    if (edge < 0) x.startMs = proc.snapMs (juce::jmin (ms, x.endMs - minSliceMs));
    else x.endMs = proc.snapMs (juce::jmax (ms, x.startMs + minSliceMs));
    bool moved = false;
    if (x.loopStartMs < x.startMs) { x.loopStartMs = x.startMs; moved = true; }
    if (x.loopEndMs > x.endMs) { x.loopEndMs = x.endMs; moved = true; }
    if (x.loopEndMs - x.loopStartMs < 1.0) { x.loopStartMs = proc.snapMs (x.startMs + 0.75 * (x.endMs - x.startMs)); x.loopEndMs = x.endMs; moved = true; }
    proc.setDefs (d, false);
    refreshAll();
    status (moved ? u8 ("loop brought back inside the slice") : u8 ("edge snapped to the zero crossing: ") + ms1 (edge < 0 ? x.startMs : x.endMs) + " ms", false);
}

void FrammentiEditor::deleteSelected()
{
    const auto sel = selectedUids();
    if (sel.empty()) { status (u8 ("no slice selected"), true); return; }
    std::vector<SliceDef> keep;
    for (const auto& x : proc.getDefs()) if (! sel.count (x.uid)) keep.push_back (x);
    proc.setDefs (keep, true);
    table.deselectAllRows();
    refreshAll();
    status (u8 ("deleted ") + juce::String ((int) sel.size()) + u8 (" slices (undo to restore them)"), false);
}

// -------------------------------------------------------------------- tabella

int FrammentiEditor::getNumRows() { return (int) proc.getDefs().size(); }

void FrammentiEditor::paintRowBackground (juce::Graphics& g, int, int, int, bool selected)
{
    g.fillAll (selected ? rowSel : panel);
}

void FrammentiEditor::selectedRowsChanged (int lastRow)
{
    if (lastRow >= 0) wave.showRow (lastRow);
    wave.repaint();
}

juce::Component* FrammentiEditor::refreshComponentForCell (int row, int col, bool, juce::Component* existing)
{
    if (row < 0 || row >= (int) proc.getDefs().size()) { delete existing; return nullptr; }
    if (col == cDir || col == cLMode || col == cRetrig || col == cFine)
    {
        auto* c = dynamic_cast<CellCombo*> (existing);
        if (c == nullptr) { delete existing; c = new CellCombo (*this); }
        c->update (row, col);
        return c;
    }
    if (col == cVoice)
    {
        auto* t = dynamic_cast<CellToggle*> (existing);
        if (t == nullptr) { delete existing; t = new CellToggle (*this); }
        t->update (row);
        return t;
    }
    auto* l = dynamic_cast<CellLabel*> (existing);
    if (l == nullptr) { delete existing; l = new CellLabel (*this); }
    if (col == cNum) l->setEditable (false, false, false);
    l->update (row, col);
    return l;
}

juce::String FrammentiEditor::cellText (int row, int col) const
{
    const auto& d = proc.getDefs()[(size_t) row];
    switch (col)
    {
        case cNum:    return juce::String (row + 1);
        case cKey:    return juce::String (keyName (d.key));
        case cStart:  return ms1 (d.startMs);
        case cEnd:    return ms1 (d.endMs);
        case cSemis:  return (d.semis > 0 ? "+" : "") + num (d.semis, 2);
        case cLStart: return ms1 (d.loopStartMs);
        case cLEnd:   return ms1 (d.loopEndMs);
        case cLDur:   return juce::String::fromUTF8 (formatSixteenths (d.loopDur16).c_str()) + "/16";
        case cLFade:  return num (d.loopFadeMs, 1);
        case cGain:   return num (d.gainDb, 1);
        case cAtt:    return num (d.attackMs, 1);
        case cRel:    return num (d.releaseMs, 1);
        default:      return {};
    }
}

bool FrammentiEditor::cellError (int row, int col, juce::String& typed) const
{
    const auto& d = proc.getDefs();
    if (row < 0 || row >= (int) d.size()) return false;
    const auto it = errors.find ({ d[(size_t) row].uid, col });
    if (it == errors.end()) return false;
    typed = it->second.first;
    return true;
}

void FrammentiEditor::commitCell (int row, int col, const juce::String& text)
{
    auto defs = proc.getDefs();
    if (row < 0 || row >= (int) defs.size()) return;
    auto& x = defs[(size_t) row];
    const int uid = x.uid;
    const std::string t = text.toStdString();
    const auto s = proc.getSample();
    const double len = s != nullptr ? s->lengthMs() : 1e9;
    std::string why;
    double v = 0.0;
    auto fail = [&] (const juce::String& reason)
    {
        errors[{ uid, col }] = { text, reason };
        status (u8 ("row ") + juce::String (row + 1) + u8 (": ") + reason, true);
        table.updateContent();
        table.repaintRow (row);
    };
    auto number = [&] (double lo, double hi, const char* what) -> bool
    {
        if (! parseNumber (t, v)) { fail (juce::String::fromUTF8 (("'" + t + "' is not a number").c_str())); return false; }
        if (v < lo || v > hi) { fail (u8 (what) + u8 (": must be between ") + num (lo, 1) + u8 (" and ") + num (hi, 1)); return false; }
        return true;
    };
    bool loopMoved = false;
    switch (col)
    {
        case cKey:
        { int k = 0; if (! parseKey (t, k, why)) { fail (juce::String::fromUTF8 (why.c_str())); return; } x.key = k; break; }
        case cStart:
            if (! number (0.0, len, "start")) return;
            if (v >= x.endMs - minSliceMs + 1e-9) { fail (u8 ("the start must come before the end (") + ms1 (x.endMs) + u8 (" ms)")); return; }
            x.startMs = proc.snapMs (v); break;
        case cEnd:
            if (! number (0.0, len, "end")) return;
            if (v <= x.startMs + minSliceMs - 1e-9) { fail (u8 ("the end must come after the start (") + ms1 (x.startMs) + u8 (" ms)")); return; }
            x.endMs = proc.snapMs (v); break;
        case cSemis:
            if (! number (-maxSemis, maxSemis, "transposition")) return;
            x.semis = v; break;
        case cLStart:
            if (! number (0.0, len, "loop start")) return;
            if (v < x.startMs || v >= x.loopEndMs) { fail (u8 ("the loop must stay inside the slice (") + ms1 (x.startMs) + u8 (" \xE2\x80\x94 ") + ms1 (x.endMs) + u8 (" ms) and start before its end")); return; }
            x.loopStartMs = proc.snapMs (v); break;
        case cLEnd:
            if (! number (0.0, len, "loop end")) return;
            if (v > x.endMs || v <= x.loopStartMs) { fail (u8 ("the loop must stay inside the slice (") + ms1 (x.startMs) + u8 (" \xE2\x80\x94 ") + ms1 (x.endMs) + u8 (" ms) and end after its start")); return; }
            x.loopEndMs = proc.snapMs (v); break;
        case cLDur:
        {
            auto tt = text.trim();
            if (tt.endsWith ("/16")) tt = tt.dropLastCharacters (3);
            if (! parseDuration16 (tt.toStdString(), v, why)) { fail (juce::String::fromUTF8 (why.c_str())); return; }
            x.loopDur16 = v; break;
        }
        case cLFade: if (! number (0.0, maxFadeMs, "loop crossfade")) return; x.loopFadeMs = v; break;
        case cGain:  if (! number (minGainDb, maxGainDb, "volume")) return; x.gainDb = v; break;
        case cAtt:   if (! number (0.0, maxAttackMs, "attack")) return; x.attackMs = v; break;
        case cRel:   if (! number (0.0, maxReleaseMs, "release")) return; x.releaseMs = v; break;
        default: return;
    }
    if (col == cStart || col == cEnd)
    {
        if (x.loopStartMs < x.startMs) { x.loopStartMs = x.startMs; loopMoved = true; }
        if (x.loopEndMs > x.endMs) { x.loopEndMs = x.endMs; loopMoved = true; }
        if (x.loopEndMs - x.loopStartMs < 1.0) { x.loopStartMs = proc.snapMs (x.startMs + 0.75 * (x.endMs - x.startMs)); x.loopEndMs = x.endMs; loopMoved = true; }
    }
    errors.erase ({ uid, col });
    proc.setDefs (defs, false);
    refreshAll();
    const int nr = rowOfUid (uid);
    if (nr >= 0) { table.selectRow (nr); table.scrollToEnsureRowIsOnscreen (nr); }
    status (loopMoved ? u8 ("loop brought back inside the slice") : juce::String(), false);
}

void FrammentiEditor::setChoice (int row, int col, int index)
{
    auto defs = proc.getDefs();
    if (row < 0 || row >= (int) defs.size()) return;
    auto& x = defs[(size_t) row];
    if (col == cDir) x.reverse = index == 1;
    else if (col == cLMode) x.loopMode = (LoopMode) juce::jlimit (0, 3, index);
    else if (col == cRetrig) x.retrigger = index == 1 ? Retrigger::overlap : Retrigger::cut;
    else if (col == cFine) x.endMode = index == 1 ? EndMode::followNote : EndMode::oneShot;
    else if (col == cVoice) x.keepVoice = index == 1;
    proc.setDefs (defs, false);
    refreshAll();
}
