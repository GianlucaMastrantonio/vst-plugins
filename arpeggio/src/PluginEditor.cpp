#include "PluginEditor.h"

#include <numeric>

#ifndef ARPEGGIO_BUILD_DATE
 #define ARPEGGIO_BUILD_DATE ""
#endif

using namespace arpeggio;

namespace
{
    const juce::Colour background  { 0xff1c1f24 };
    const juce::Colour panel       { 0xff262a31 };
    const juce::Colour textColour  { 0xffd8dbe0 };
    const juce::Colour dimText     { 0xff8a919c };
    const juce::Colour accent      { 0xffe8a33d };
    const juce::Colour errorColour { 0xffd9534f };
    const juce::Colour sliderCol   { 0xff2f5683 };
    const juce::Colour weakCol     { 0xff5b8fd0 };
    const juce::Colour selRowCol   { 0xff2d3440 };

    constexpr int editorW = 1080;
    constexpr int labelH = 18, controlH = 26;
    constexpr int ySet1 = 48, ySet2 = 100, ySet3 = 152, yStatus = 200, statusH = 30;
    constexpr int yHead = 234, yRows = 254, rowH = 28;
    constexpr int yRem = yRows + maxRows * rowH + 10, remH = 52;
    constexpr int yTr = yRem + remH + 4, trH = 206;
    constexpr int yPrev = yTr + trH + 6, prevH = 8 * 16 + 40;
    constexpr int editorH = yPrev + prevH + 14;

    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String u8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::Colour colourOf (Accent a) { return a == Accent::strong ? accent : a == Accent::weak ? weakCol : dimText; }

    std::string noteNames (const std::vector<int>& v)
    {
        std::string s;
        for (size_t i = 0; i < v.size(); ++i) s += (i ? " " : "") + noteName (v[i]);
        return s;
    }

    std::vector<int> expanded (const OrderLine& ol, int N)
    {
        std::vector<int> e;
        e.reserve ((size_t) maxSteps * (size_t) (2 * maxHeld));
        expandOrder (ol, N, e);
        return e;
    }

    int nonRestCount (const TimeLine& t)
    {
        int c = 0;
        for (int i = 0; i < t.size; ++i) c += t.steps[(size_t) i].rest ? 0 : 1;
        return c;
    }

    template <typename T> T mod (T a, T b) { T r = a % b; return r < 0 ? r + b : r; }

    // Note di partenza di un elemento dell'ordine espanso. Vuoto: casuale, non si sa prima.
    std::vector<int> notesForCode (int code, const std::vector<int>& held, const std::vector<int>& pressed, const Params& p)
    {
        const int N = (int) held.size();
        if (N == 0) return {};
        if (code < slotPressed) return { held[(size_t) ((code - 1) % N)] };
        if (code < slotChord)
        {
            const auto& src = pressed.size() == held.size() ? pressed : held;
            return { src[(size_t) ((code - slotPressed - 1) % N)] };
        }
        if (code == slotChord) return held;
        if (p.randomness > 0.0) return {};
        const int k = code < slotRandomNew ? code - slotRandom : code < slotRandomFixed ? code - slotRandomNew : code - slotRandomFixed;
        return { held[(size_t) ((k - 1) % N)] };   // casualita' 0: come su
    }

    int outPitch (int base, int interval, int transp, const Params& p)
    {
        int n = base + interval;
        if (p.scaleOn)
        {
            n = snapToScale (n, p.tonic, p.scaleType);
            if (transp != 0) n = shiftDegrees (n, transp, p.tonic, p.scaleType);
        }
        else n += transp;
        return n;
    }

    double offsetShiftQ (const TimeLine& tl, int offset)
    {
        double shift = 0.0;
        if (tl.size == 0) return 0.0;
        if (offset > 0) for (int i = 0; i < offset; ++i) shift += tl.steps[(size_t) (i % tl.size)].len16 / 4.0;
        else for (int i = offset; i < 0; ++i) shift -= tl.steps[(size_t) mod (i, tl.size)].len16 / 4.0;
        return shift;
    }

    double swingDelayView (double s, const Params& p, double stepLen)
    {
        if (p.swing <= 0.0) return 0.0;
        const double g = p.swingGrid == SwingGrid::eighth ? 0.5 : 0.25;
        const double u = s / g, r = std::round (u);
        if (std::abs (u - r) > 1e-6 || (std::llabs ((long long) r) % 2) == 0) return 0.0;
        return std::min (p.swing * g / 3.0, 0.5 * stepLen);
    }

    juce::String everyText (const Params& p)
    {
        if (p.restartUnit == RestartUnit::bars)
            return p.restartEvery == 1 ? u8 ("every bar") : u8 ("every ") + juce::String (p.restartEvery) + u8 (" bars");
        return u8 ("every ") + u8 (formatSixteenths (p.restartEvery)) + "/16";
    }

    const juce::String reminderNote = u8 (
        "times: sixteenths, 1/2 fractions, t triplet (2t), s rest (4s)  ·  pitches: semitones from the note (0 7 12 -5)  ·  "
        "accents: > strong, . weak, - normal (>.-.)  ·  length: percentage of the step (50), ~ ties  ·  "
        "offset: which step the row starts from (2, -1)\n"
        "each column cycles on its own and drifts against the others; rests use no pitches, accents or lengths  ·  "
        "Enter or click outside the cell to confirm; wrong items are in red below and do not count");
    const juce::String reminderOrder = u8 (
        "order: positions from the lowest (1 3 2 4) or styles: up, down, up-down, converge, diverge, con-div, played, chord, "
        "random, random-new, random-fixed; r flips everything  ·  offset: which order position to start from (2)\n"
        "times: sixteenths, 1/2, t triplet, s rest  ·  pitches: semitones  ·  accents: > . -  ·  length: percentage or ~  ·  "
        "rests use neither the order nor the other columns  ·  Enter or click outside the cell to confirm, errors in red");
}

// ---------------------------------------------------------------- TokenLine

int TokenLine::heightFor (int width) const
{
    juce::TextLayout layout;
    layout.createLayout (build(), (float) width);
    return (int) std::ceil (layout.getHeight()) + 5;
}

void TokenLine::paint (juce::Graphics& g)
{
    juce::TextLayout layout;
    layout.createLayout (build(), (float) getWidth());
    layout.draw (g, getLocalBounds().toFloat());
}

juce::AttributedString TokenLine::build() const
{
    juce::AttributedString a;
    a.setWordWrap (juce::AttributedString::byWord);
    const juce::FontOptions font (12.5f);
    const juce::FontOptions bold = juce::FontOptions (12.5f).withStyle ("Bold");
    a.append (title + ":  ", font, dimText);
    if (tokens.empty()) a.append (u8 ("empty"), font, dimText.withAlpha (0.8f));
    for (size_t i = 0; i < tokens.size(); ++i)
    {
        if (i > 0) a.append (u8 ("  ·  "), font, dimText.withAlpha (0.7f));
        const auto& t = tokens[i];
        auto what = u8 (t.what);
        if (t.ok && what.length() <= 28) what = what.replaceCharacter (' ', (juce::juce_wchar) 0x00a0);
        a.append (what, t.ok ? juce::Font (font) : juce::Font (bold), t.ok ? textColour.withAlpha (0.85f) : errorColour);
    }
    return a;
}

// ---------------------------------------------------------------- NoteCell

void NoteCell::paint (juce::Graphics& g)
{
    const auto& e = ed.proc.getEngine();
    const auto p = ed.proc.currentParams();
    auto r = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
    juce::String text;
    juce::Colour fill = panel, ink = dimText;
    if (row == orderRowIndex)
    {
        const int out = e.viewRowOut (0);
        if (out >= 0) { text = e.viewOrderPosition() == Engine::allPositions ? u8 ("chord") : u8 (noteName (out)); fill = accent; ink = background; }
        else if (e.viewHeldCount() > 0) { text = juce::String (e.viewHeldCount()) + u8 (" notes"); ink = textColour; }
        else text = u8 ("—");
    }
    else
    {
        const int note = e.viewRowNote (row), out = e.viewRowOut (row);
        if (row >= p.maxNotes) text = u8 ("over max");
        else if (note >= 0)
        {
            text = u8 (noteName (note));
            if (out >= 0) { fill = accent; ink = background; }
            else ink = textColour;
        }
        else text = u8 ("—");
    }
    g.setColour (fill);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (ink);
    g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
    g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1, 0.6f);
}

void NoteCell::mouseDown (const juce::MouseEvent&) { ed.selectCell (row, row == orderRowIndex ? Column::order : Column::times); }

void CellEditor::focusGained (FocusChangeType t)
{
    juce::TextEditor::focusGained (t);
    ed.selectCell (row, col);
}

// ---------------------------------------------------------------- PreviewView

PreviewView::PreviewView (ArpeggioEditor& e) : ed (e) { startTimerHz (30); }

void PreviewView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (panel);
    g.fillRoundedRectangle (area, 6.0f);
    auto& proc = ed.proc;
    const auto& eng = proc.getEngine();
    const auto prm = proc.currentParams();
    const bool order = prm.mode == Mode::order;
    const double barQ = std::max (0.25, proc.currentBarQ());
    const double q = eng.viewQ();
    const double w0 = std::floor (q / (2.0 * barQ) + 1e-9) * 2.0 * barQ, w1 = w0 + 2.0 * barQ;
    const bool running = eng.viewRunning();
    const float alpha = running ? 1.0f : 0.45f;

    auto inner = area.reduced (12.0f, 6.0f).withTrimmedTop (18.0f).withTrimmedBottom (14.0f);
    auto leftCol = inner.removeFromLeft (78.0f);
    const int lanes = order ? 1 : maxRows;
    const float laneH = order ? 34.0f : std::min (16.0f, inner.getHeight() / (float) lanes);
    auto xOf = [&] (double t) { return inner.getX() + inner.getWidth() * (float) ((t - w0) / (w1 - w0)); };
    const float laneBottom = inner.getY() + laneH * (float) lanes;

    // battute e quarti
    for (double b = w0; b <= w1 + 1e-9; b += 1.0)
    {
        const bool isBar = std::abs (std::fmod (b - w0, barQ)) < 1e-6 || std::abs (std::fmod (b - w0, barQ) - barQ) < 1e-6;
        g.setColour (juce::Colours::white.withAlpha (isBar ? 0.22f : 0.07f));
        g.drawVerticalLine ((int) xOf (b), inner.getY(), laneBottom);
    }
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (dimText);
    const int barNumber = (int) std::floor (w0 / barQ + 1e-9);
    for (int b = 0; b < 2; ++b)
        g.drawText (u8 ("bar ") + juce::String (barNumber + b + 1), juce::Rectangle<float> (xOf (w0 + b * barQ) + 3.0f, laneBottom + 1.0f, 90.0f, 12.0f),
                    juce::Justification::centredLeft);

    // tratti del disegno: ognuno con la sua origine (ripartenze)
    struct Segment { double from, to, origin; bool count; };
    std::vector<Segment> segs;
    if (prm.restart == Restart::everyN)
    {
        const int N = std::max (1, prm.restartEvery);
        const double I = prm.restartUnit == RestartUnit::bars ? N * barQ : N / 4.0;
        for (double b = std::floor (w0 / I + 1e-9) * I; b < w1 - 1e-9 && segs.size() < 64; b += I)
            segs.push_back ({ std::max (b, w0), std::min (b + I, w1), b, w0 - b < 64.0 });
    }
    else if (prm.restart == Restart::onNote)
    {
        const double po = eng.viewPatternOrigin();
        if (po < w1) segs.push_back ({ std::max (po, w0), w1, po, w0 - po < 64.0 });
    }
    else segs.push_back ({ w0, w1, 0.0, false });
    for (const auto& sg : segs)
        if (sg.origin > w0 + 1e-9 && sg.origin < w1)
        {
            g.setColour (accent.withAlpha (0.55f * alpha));
            g.fillRect (juce::Rectangle<float> (xOf (sg.origin) - 1.0f, inner.getY() - 3.0f, 2.0f, laneBottom - inner.getY() + 6.0f));
        }

    // note tenute, per il modo ordine
    std::vector<int> held, pressed;
    for (int i = 0; i < maxHeld; ++i) { const int n = eng.viewOrderNote (i); if (n >= 0) held.push_back (n); }
    for (int i = 0; i < maxHeld; ++i) { const int n = eng.viewPressedNote (i); if (n >= 0) pressed.push_back (n); }
    const auto ex = expanded (proc.getUiOrder(), std::max (1, (int) held.size()));
    bool anyCut = false;

    for (int lane = 0; lane < lanes; ++lane)
    {
        const int r = order ? orderRowIndex : lane;
        const auto row = proc.getUiRow (r);
        const auto& tl = row.times;
        const float y = inner.getY() + laneH * (float) lane;
        const int note = order ? -1 : eng.viewRowNote (lane);
        const bool beyond = ! order && lane >= prm.maxNotes;
        const float la = beyond ? 0.25f : (! order && note < 0 ? 0.5f : 1.0f);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (dimText.withAlpha (beyond ? 0.5f : 1.0f));
        juce::String name = order ? u8 ("order") : juce::String (lane + 1) + (note >= 0 ? "  " + u8 (noteName (note)) : juce::String());
        g.drawText (name, leftCol.withY (y).withHeight (laneH), juce::Justification::centredLeft);
        if (tl.size == 0)
        {
            g.drawText (u8 ("off"), juce::Rectangle<float> (inner.getX() + 4.0f, y, 80.0f, laneH), juce::Justification::centredLeft);
            continue;
        }
        const double cycleQ = std::max (1e-6, timesSum16 (tl) / 4.0);
        const int nrpc = nonRestCount (tl);
        const double shift = order ? 0.0 : offsetShiftQ (tl, row.offset);
        const int64_t giroLen = order ? std::max<int64_t> (1, (int64_t) ex.size()) : tl.size;
        for (const auto& sg : segs)
        {
            // si parte dal passo che suona in "start" con l'origine del tratto (come il motore)
            const double oe = sg.origin - shift;
            const double start = sg.count ? sg.origin : sg.from;
            const double cyc = std::floor ((start - oe) / cycleQ + 1e-9);
            double off = (start - oe) - cyc * cycleQ, acc = 0.0;
            int i = 0, nrBefore = 0;
            for (; i < tl.size - 1; ++i)
            {
                const double l = tl.steps[(size_t) i].len16 / 4.0;
                if (off + 1e-9 < acc + l) break;
                acc += l;
                nrBefore += tl.steps[(size_t) i].rest ? 0 : 1;
            }
            double s = oe + cyc * cycleQ + acc;
            int64_t k = (int64_t) cyc * nrpc + nrBefore;
            int64_t count = 0;
            int guard = 0;
            while (s < sg.to - 1e-9 && guard++ < 4096)
            {
                const auto& st = tl.steps[(size_t) i];
                const double len = st.len16 / 4.0;
                int64_t giro = 0;
                bool plays = ! st.rest;
                if (sg.count)
                {
                    const int64_t idx = count;
                    if (! order || ! st.rest) ++count;
                    giro = idx / giroLen;
                    if (prm.repetitions > 0 && idx >= (int64_t) prm.repetitions * giroLen) { plays = false; if (s >= sg.from - 1e-9) anyCut = true; }
                }
                if (plays)
                {
                    const auto acc2 = row.accents.size > 0 ? row.accents.steps[(size_t) mod<int64_t> (k, row.accents.size)] : Accent::normal;
                    const auto dur = row.durations.size > 0 ? row.durations.steps[(size_t) mod<int64_t> (k, row.durations.size)] : DurStep {};
                    const int pitch = row.pitches.size > 0 ? row.pitches.steps[(size_t) mod<int64_t> (k, row.pitches.size)] : 0;
                    const int transp = prm.transpSteps > 0 && sg.count ? (int) (giro % (prm.transpSteps + 1)) * prm.transpDist : 0;
                    const double d = swingDelayView (s, prm, len);
                    const double b0 = s + d, e = dur.tie ? s + len : b0 + (len - d) * dur.pct / 100.0;
                    if (e > sg.from && b0 < sg.to)
                    {
                        const float x0 = xOf (std::max (b0, sg.from)), x1 = xOf (std::min (e, sg.to));
                        auto bar = juce::Rectangle<float> (x0, y + 2.0f, std::max (2.0f, x1 - x0 - (dur.tie ? 0.0f : 1.0f)), laneH - 4.0f);
                        const bool now = running && la >= 1.0f && q >= b0 && q < e;
                        g.setColour (colourOf (acc2).withAlpha ((acc2 == Accent::normal ? 0.55f : 0.85f) * alpha * la));
                        g.fillRoundedRectangle (bar, 2.5f);
                        if (now) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.drawRoundedRectangle (bar.expanded (0.5f), 2.5f, 1.2f); }
                        juce::String label;
                        if (order && ! ex.empty())
                        {
                            const int code = ex[(size_t) mod<int64_t> (k + row.offset, (int64_t) ex.size())];
                            if (held.empty()) label = code < slotPressed ? juce::String (code) : code == slotChord ? u8 ("acc") : code < slotChord ? u8 ("p") : u8 ("?");
                            else
                            {
                                const auto bases = notesForCode (code, held, pressed, prm);
                                if (bases.empty()) label = "?";
                                else if (bases.size() > 1) label = u8 ("acc");
                                else label = u8 (noteName (outPitch (bases[0], pitch, transp, prm)));
                            }
                        }
                        else if (pitch + (prm.scaleOn ? 0 : transp) != 0) { const int t = pitch + (prm.scaleOn ? 0 : transp); label = (t > 0 ? "+" : "") + juce::String (t); }
                        if (label.isNotEmpty() && bar.getWidth() > 14.0f)
                        {
                            g.setColour (background.withAlpha (0.9f));
                            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                            g.drawFittedText (label, bar.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
                        }
                    }
                }
                if (! st.rest) ++k;
                s += len;
                i = (i + 1) % tl.size;
            }
        }
    }
    // dove siamo
    if (q >= w0 && q <= w1)
    {
        g.setColour (juce::Colours::white.withAlpha (running ? 0.85f : 0.35f));
        g.drawVerticalLine ((int) xOf (q), inner.getY() - 2.0f, laneBottom + 2.0f);
    }

    juce::String caption = u8 ("two-bar preview  ·  bar as long as the note  ·  orange strong, blue weak, grey normal");
    if (prm.restart != Restart::always) caption << u8 ("  ·  orange line: restart");
    if (anyCut) caption << u8 ("  ·  silent after the repetitions");
    if (prm.restart == Restart::always && (prm.repetitions > 0 || prm.transpSteps > 0))
        caption << u8 ("  ·  repetitions and transposition count from the first note, not drawn here");
    if (! running) caption << (prm.run ? u8 ("  ·  waiting for start") : u8 ("  ·  Start off"));
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (caption, area.withHeight (20.0f).reduced (12.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

// ---------------------------------------------------------------- ArpeggioEditor

ArpeggioEditor::ArpeggioEditor (ArpeggioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), preview (*this)
{
    setupCombo (mode, "modo", "Mode");
    setupCombo (numbering, "numera", "Number by");
    setupCombo (reassign, "riassegna", "Reassign");
    setupCombo (latch, "tieni", "Hold");
    setupCombo (scaleOn, "scala", "Stay in scale");
    setupCombo (tonic, "tonica", "Tonic");
    setupCombo (scaleType, "tipoScala", "Scale");
    setupCombo (run, "run", "Start");
    setupCombo (startQuant, "startQuant", "Start quantize");
    setupCombo (reference, "reference", "Reference");
    setupCombo (restart, "ripartenza", "Restart");
    setupCombo (restartUnit, "ripartiUnita", u8 ("Unit"));
    setupCombo (swingGrid, "swingSu", "Swing on");
    setupCombo (velRestart, "velRiparte", "Velocity: restart");

    setupSlider (maxNotes, "massimo", "Max notes");
    setupSlider (restartEvery, "ripartiOgni", "Every");
    setupSlider (repetitions, "ripetizioni", "Repetitions");
    setupSlider (transpSteps, "traspPassi", "Transpose: steps");
    setupSlider (transpDist, "traspDistanza", "Distance");
    setupSlider (swing, "swing", "Swing");
    setupSlider (randomness, "casualita", u8 ("Randomness"));
    setupSlider (velTime, "velTempo", "Velocity: time");
    setupSlider (velTarget, "velArrivo", "Velocity: target");

    for (auto* l : { &runNote, &reminder, &notesLine, &selTitle })
    {
        l->setColour (juce::Label::textColourId, dimText);
        l->setFont (juce::FontOptions (12.0f));
        l->setBorderSize ({ 0, 2, 0, 2 });
        l->setJustificationType (juce::Justification::topLeft);
        l->setMinimumHorizontalScale (1.0f);
        addAndMakeVisible (*l);
    }
    runNote.setColour (juce::Label::textColourId, textColour.withAlpha (0.8f));
    notesLine.setColour (juce::Label::textColourId, textColour.withAlpha (0.85f));
    notesLine.setFont (juce::FontOptions (12.5f));
    selTitle.setColour (juce::Label::textColourId, accent);
    selTitle.setFont (juce::FontOptions (13.0f, juce::Font::bold));

    for (auto& h : headers)
    {
        h.setColour (juce::Label::textColourId, dimText);
        h.setFont (juce::FontOptions (12.0f));
        h.setBorderSize ({ 0, 4, 0, 2 });
        addAndMakeVisible (h);
    }
    for (int r = 0; r < maxRows; ++r)
    {
        auto& l = rowLabels[(size_t) r];
        l.setText (juce::String (r + 1), juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, dimText);
        l.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        l.setJustificationType (juce::Justification::centred);
        l.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (l);
    }
    orderRowLabel.setText (u8 ("ord."), juce::dontSendNotification);
    orderRowLabel.setColour (juce::Label::textColourId, dimText);
    orderRowLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    orderRowLabel.setJustificationType (juce::Justification::centred);
    addChildComponent (orderRowLabel);

    for (int r = 0; r <= orderRowIndex; ++r)
    {
        noteCells.push_back (std::make_unique<NoteCell> (*this, r));
        addAndMakeVisible (*noteCells.back());
    }
    for (int r = 0; r <= orderRowIndex; ++r)
        for (int c = 0; c < numColumns; ++c)
            if (rowHasColumn (r, (Column) c))
                cells.push_back (std::make_unique<CellEditor> (*this, r, (Column) c));
    for (auto& c : cells) setupCell (*c);

    for (auto& t : translation) addAndMakeVisible (t);
    addAndMakeVisible (preview);

    presetLabel.setText ("Preset", juce::dontSendNotification);
    presetLabel.setColour (juce::Label::textColourId, dimText);
    presetLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (presetLabel);
    arpeggio::fillPresetBox (presetBox);   // gruppi come intestazioni (dalla 0.4)
    presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
    };
    addAndMakeVisible (presetBox);
    shownPreset = proc.presetCounter.load();

    setSize (editorW, editorH);
    lastOrderMode = orderMode();
    reloadTexts();
    updateMode();
    timerCallback();
    startTimerHz (15);
}

ArpeggioEditor::~ArpeggioEditor() = default;

void ArpeggioEditor::setupCombo (LabelledCombo& c, const juce::String& paramId, const juce::String& text)
{
    c.label.setText (text, juce::dontSendNotification);
    c.label.setColour (juce::Label::textColourId, dimText);
    c.label.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (c.label);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        c.box.addItemList (choice->choices, 1);
    addAndMakeVisible (c.box);
    c.attachment = std::make_unique<ComboAttachment> (proc.apvts, paramId, c.box);
}

void ArpeggioEditor::setupSlider (LabelledSlider& s, const juce::String& paramId, const juce::String& text)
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

void ArpeggioEditor::setupCell (CellEditor& c)
{
    c.setColour (juce::TextEditor::backgroundColourId, panel);
    c.setColour (juce::TextEditor::textColourId, textColour);
    c.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    c.setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.7f));
    c.setFont (juce::FontOptions (15.0f));
    c.setIndents (6, 4);
    c.setSelectAllWhenFocused (false);
    c.onReturnKey = [this, &c] { applyCell (c); };
    c.onFocusLost = [this, &c] { applyCell (c); };
    c.onTextChange = [this, &c] { if (c.row == selRow) translate(); };
    addAndMakeVisible (c);
}

void ArpeggioEditor::applyCell (CellEditor& c)
{
    const bool ok = proc.setText (c.row, c.col, c.getText());
    c.applyColourToAllText (ok ? textColour : errorColour);
    translate();
}

CellEditor* ArpeggioEditor::cellFor (int row, Column col)
{
    for (auto& c : cells) if (c->row == row && c->col == col) return c.get();
    return nullptr;
}

void ArpeggioEditor::reloadTexts()
{
    for (auto& c : cells)
    {
        c->setText (proc.getText (c->row, c->col), false);
        c->applyColourToAllText (textColour);
    }
    seenTexts = proc.textsVersion();
    translate();
}

void ArpeggioEditor::selectCell (int row, Column col)
{
    if (row == selRow && col == selCol) return;
    selRow = row;
    selCol = col;
    translate();
    repaint (0, yRows - 2, getWidth(), maxRows * rowH + 4);
}

void ArpeggioEditor::updateMode()
{
    const bool order = orderMode();
    for (auto& c : cells) c->setVisible ((c->row == orderRowIndex) == order);
    for (int r = 0; r < maxRows; ++r) { rowLabels[(size_t) r].setVisible (! order); noteCells[(size_t) r]->setVisible (! order); }
    noteCells[(size_t) orderRowIndex]->setVisible (order);
    orderRowLabel.setVisible (order);
    const char* perNoteHeads[8] = { "row", "note", "times", "pitches", "accents", "length", "offset", "" };
    const char* orderHeads[8] = { "", "plays", "order", "times", "pitches", "accents", "length", "offset" };
    for (int i = 0; i < 8; ++i) headers[(size_t) i].setText (u8 (order ? orderHeads[i] : perNoteHeads[i]), juce::dontSendNotification);
    reminder.setText (order ? reminderOrder : reminderNote, juce::dontSendNotification);
    if (order) { selRow = orderRowIndex; selCol = Column::order; }
    else if (selRow == orderRowIndex) { selRow = 0; selCol = Column::times; }
    lastOrderMode = order;
    updateEnabled();
    resized();
    translate();
    repaint();
}

void ArpeggioEditor::updateEnabled()
{
    const auto cp = proc.currentParams();
    numbering.box.setEnabled (! lastOrderMode);
    reassign.box.setEnabled (! lastOrderMode && cp.numbering == Numbering::byPitch);
    const bool every = cp.restart == Restart::everyN;
    restartEvery.slider.setEnabled (every);
    restartUnit.box.setEnabled (every);
    transpDist.slider.setEnabled (cp.transpSteps > 0);
    const juce::String dl = cp.scaleOn ? u8 ("Distance (degrees)") : u8 ("Distance (semitones)");
    if (transpDist.label.getText() != dl) transpDist.label.setText (dl, juce::dontSendNotification);
    swingGrid.box.setEnabled (cp.swing > 0.0);
    randomness.slider.setEnabled (lastOrderMode);
    velTarget.slider.setEnabled (cp.velTime16 > 0.0);
    velRestart.box.setEnabled (cp.velTime16 > 0.0);
    for (auto* s : { &restartEvery, &transpDist, &randomness, &velTarget })
        s->label.setAlpha (s->slider.isEnabled() ? 1.0f : 0.5f);
    for (auto* c : { &numbering, &reassign, &restartUnit, &swingGrid, &velRestart })
        c->label.setAlpha (c->box.isEnabled() ? 1.0f : 0.5f);
}

juce::String ArpeggioEditor::statusLine() const
{
    const auto cp = proc.currentParams();
    const auto& e = proc.getEngine();
    if (! cp.run) return u8 ("Start off: no notes out.");
    if (! e.viewRunning()) return u8 ("Waiting for the quantized start.");
    const bool order = cp.mode == Mode::order;
    juce::String s;
    const juce::String who = order ? u8 ("The order") : u8 ("The rows");
    if (cp.restart == Restart::always)
        s << who << (order ? u8 (" always cycles, locked ") : u8 (" always cycle, locked ")) << (cp.refStart ? u8 ("to the start") : u8 ("to the song"))
          << (order ? u8 (": an incoming note joins at the next step.") : u8 (": an incoming note plays from the next hit of its row."));
    else if (cp.restart == Restart::onNote)
        s << who << (order ? u8 (" restarts") : u8 (" restart")) << u8 (" on every new note; notes arriving within 30 ms play together.");
    else
        s << who << (order ? u8 (" restarts ") : u8 (" restart ")) << everyText (cp) << u8 (", counting ") << (cp.refStart ? u8 ("from the start.") : u8 ("from the beginning of the song."));
    juce::StringArray more;
    const juce::String giro = order ? u8 ("order cycle") : u8 ("time cycle");
    if (cp.repetitions > 0)
        more.add (juce::String (cp.repetitions) + (cp.repetitions == 1 ? u8 (" cycle") : u8 (" cycles")) + u8 (", then silence until ")
                  + (cp.restart == Restart::always ? u8 ("a note after the silence") : u8 ("the restart")));
    if (cp.transpSteps > 0)
        more.add (u8 ("transposition by ") + (cp.transpDist > 0 ? "+" : "") + juce::String (cp.transpDist) + (cp.scaleOn ? u8 (" degrees") : u8 (" semitones"))
                  + u8 (" at each ") + giro + u8 (", ") + juce::String (cp.transpSteps) + (cp.transpSteps == 1 ? u8 (" step") : u8 (" steps")) + u8 (" and then from the top"));
    if (cp.swing > 0.0)
        more.add (u8 ("swing ") + juce::String (juce::roundToInt (cp.swing * 100.0)) + u8 ("% on ") + (cp.swingGrid == SwingGrid::eighth ? u8 ("eighths") : u8 ("sixteenths")));
    if (cp.velTime16 > 0.0)
        more.add (u8 ("velocity towards ") + juce::String (cp.velTarget) + u8 (" in ") + u8 (formatSixteenths (cp.velTime16)) + "/16"
                  + (cp.velRestart ? u8 (", restarts with the pattern") : juce::String()));
    if (more.size() > 0) s << "\n" << more.joinIntoString (u8 ("  ·  "));
    return s;
}

void ArpeggioEditor::translate()
{
    const bool order = selRow == orderRowIndex;
    auto text = [&] (Column c) { auto* e = cellFor (selRow, c); return e ? e->getText().toStdString() : std::string(); };

    auto tt = describeTimes (text (Column::times));
    TimeLine tl;
    const bool timesOk = parseTimes (text (Column::times), tl);
    if (! timesOk) tl = proc.getUiRow (selRow).times;
    if (tt.empty()) tt.push_back ({ "", true, "row off: no notes" });
    else if (timesOk) tt.push_back ({ "", true, "cycle " + formatSixteenths (timesSum16 (tl)) + "/16" });
    translation[(size_t) Column::times].setTokens ("times", std::move (tt));
    auto tp = describePitches (text (Column::pitches));
    translation[(size_t) Column::pitches].setTokens ("pitches", tp.empty() ? std::vector<TokenInfo> { { "", true, "always the note" } } : std::move (tp));
    auto ta = describeAccents (text (Column::accents));
    translation[(size_t) Column::accents].setTokens ("accents", ta.empty() ? std::vector<TokenInfo> { { "", true, "all normal" } } : std::move (ta));
    auto td = describeDurations (text (Column::durations));
    translation[(size_t) Column::durations].setTokens ("length", td.empty() ? std::vector<TokenInfo> { { "", true, "80% of the step" } } : std::move (td));
    auto tf = describeOffset (text (Column::offset), order);
    translation[(size_t) Column::offset].setTokens ("offset", tf.empty() ? std::vector<TokenInfo> { { "", true, "no shift" } } : std::move (tf));
    if (order)
    {
        auto to = describeOrder (text (Column::order));
        translation[(size_t) Column::order].setTokens ("order", to.empty() ? std::vector<TokenInfo> { { "", true, "up" } } : std::move (to));
    }
    translation[(size_t) Column::order].setVisible (order);

    // note che escono, dopo la scala
    const auto row = proc.getUiRow (selRow);
    const auto prm = proc.currentParams();
    const auto& eng = proc.getEngine();
    std::vector<int> held, pressed;
    for (int i = 0; i < maxHeld; ++i) { const int n = eng.viewOrderNote (i); if (n >= 0) held.push_back (n); }
    for (int i = 0; i < maxHeld; ++i) { const int n = eng.viewPressedNote (i); if (n >= 0) pressed.push_back (n); }
    juce::String title, line;
    juce::StringArray outNotes;
    const int nr = nonRestCount (tl);
    std::vector<int> sizes { row.pitches.size, row.accents.size, row.durations.size };
    if (order)
    {
        const bool example = held.empty();
        if (example) { held = { 60, 64, 67, 71 }; pressed = held; }
        const auto ex = expanded (proc.getUiOrder(), (int) held.size());
        sizes.push_back ((int) ex.size());
        for (int k = 0; k < 16 && ! ex.empty(); ++k)
        {
            const int code = ex[(size_t) mod (k + row.offset, (int) ex.size())];
            const int interval = row.pitches.size > 0 ? row.pitches.steps[(size_t) (k % row.pitches.size)] : 0;
            const auto bases = notesForCode (code, held, pressed, prm);
            if (bases.empty()) { outNotes.add ("?"); continue; }
            juce::StringArray chord;
            for (int b : bases) chord.add (u8 (noteName (outPitch (b, interval, 0, prm))));
            outNotes.add (chord.joinIntoString ("+"));
        }
        title = u8 ("order row");
        line = u8 (example ? "for example with C3 E3 G3 B3 held" : ("with " + noteNames (held)).c_str());
    }
    else
    {
        const int note = eng.viewRowNote (selRow);
        const int b = note >= 0 ? note : 60;
        const int P = std::max (1, row.pitches.size);
        for (int k = 0; k < std::min (16, P); ++k)
            outNotes.add (u8 (noteName (outPitch (b, row.pitches.size > 0 ? row.pitches.steps[(size_t) k] : 0, 0, prm))));
        title = u8 ("row ") + juce::String (selRow + 1) + (note >= 0 ? u8 (", note ") + u8 (noteName (note)) : u8 (", no note"));
        if (selRow >= prm.maxNotes) title << u8 (", over max notes: does not play");
        line = note >= 0 ? u8 ("with ") + u8 (noteName (note)) : u8 ("for example with C3");
    }
    line << u8 (": ") << outNotes.joinIntoString (" ");
    if (outNotes.contains ("?")) line << u8 ("  (? = random)");
    if (prm.scaleOn) line << u8 ("  (in the scale ") << u8 (std::string ("") + noteName (prm.tonic + 60).substr (0, noteName (prm.tonic + 60).size() - 1) + " " + scaleName (prm.scaleType)) << ")";
    if (nr > 0)
    {
        long long l = nr;
        for (int s : sizes) if (s > 0) l = std::lcm (l, (long long) s);
        const long long cycles = l / nr;
        const auto len = formatSixteenths (timesSum16 (tl) * (double) cycles);
        if (cycles <= 1) line << u8 ("  ·  the columns go together, the cycle lasts ") << u8 (len) << "/16";
        else line << u8 ("  ·  the columns line up again every ") << (int) cycles << u8 (" time cycles (") << u8 (len) << "/16)";
    }
    else if (tl.size > 0) line << u8 ("  ·  all steps are rests");
    selTitle.setText (title, juce::dontSendNotification);
    notesLine.setText (line, juce::dontSendNotification);
    layoutTranslation();
}

void ArpeggioEditor::timerCallback()
{
    const int pc = proc.presetCounter.load();
    if (pc != shownPreset)
    {
        shownPreset = pc;
        presetBox.setSelectedId (proc.currentPresetIndex() + 1, juce::dontSendNotification);
    }
    if (proc.textsVersion() != seenTexts) reloadTexts();
    if (orderMode() != lastOrderMode) updateMode();
    updateEnabled();
    const auto cp = proc.currentParams();
    const auto& e = proc.getEngine();

    const juce::String rn = statusLine();
    if (rn != seenRunNote) { runNote.setText (rn, juce::dontSendNotification); seenRunNote = rn; }

    // la riga tradotta dipende dalle note tenute, dalla scala e dalla casualita'
    juce::String sig;
    sig << (int) cp.scaleOn << cp.tonic << "." << cp.scaleType << "." << cp.maxNotes << "." << (cp.randomness > 0.0 ? 1 : 0) << "|";
    for (int r = 0; r < maxRows; ++r) sig << e.viewRowNote (r) << ",";
    for (int i = 0; i < maxHeld; ++i) sig << e.viewOrderNote (i) << ",";
    for (int i = 0; i < maxHeld; ++i) sig << e.viewPressedNote (i) << ",";
    if (sig != seenSig) { seenSig = sig; translate(); }
    for (auto& n : noteCells) if (n->isVisible()) n->repaint();
    repaint (getWidth() - 430, 10, 414, 30);
    if (lastOrderMode) repaint (0, yRows + rowH + 10, getWidth(), 100);
}

void ArpeggioEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("Arpeggio", 16, 10, 120, 28, juce::Justification::centredLeft);
    g.setColour (dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (juce::String::fromUTF8 ("version " ARPEGGIO_VERSION_LABEL " · built " ARPEGGIO_BUILD_DATE), 126, 16, 240, 20, juce::Justification::centredLeft);

    const auto& e = proc.getEngine();
    std::vector<int> held;
    for (int i = 0; i < maxHeld; ++i) { const int n = e.viewOrderNote (i); if (n >= 0) held.push_back (n); }
    juce::String h = held.empty() ? u8 ("no notes in") : u8 ("in: ") + u8 (noteNames (held));
    if (e.viewHeldCount() > (int) held.size()) h << u8 (" (e ") << (e.viewHeldCount() - (int) held.size()) << u8 (" over the max)");
    h << u8 ("  ·  MIDI out, channel 1");
    g.drawText (h, getWidth() - 430, 16, 414, 20, juce::Justification::centredRight, true);

    // riga selezionata
    if (! lastOrderMode && selRow < maxRows)
    {
        g.setColour (selRowCol);
        g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, (float) (yRows + selRow * rowH - 1), (float) getWidth() - 24.0f, (float) rowH), 4.0f);
    }
    else if (lastOrderMode)
    {
        g.setColour (selRowCol);
        g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, (float) (yRows - 1), (float) getWidth() - 24.0f, (float) rowH), 4.0f);
    }
    if (lastOrderMode)
    {
        // le note tenute con la loro posizione
        const int y = yRows + rowH + 16;
        g.setColour (dimText);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (u8 ("held notes, numbered from the lowest (the order positions):"), 16, y, 600, 18, juce::Justification::centredLeft);
        const int out = e.viewRowOut (0);
        const int maxN = proc.currentParams().maxNotes;
        int heldAll = e.viewHeldCount();
        if (held.empty())
        {
            g.setColour (dimText.withAlpha (0.7f));
            g.drawText (u8 ("none: play a chord"), 16, y + 24, 400, 30, juce::Justification::centredLeft);
        }
        for (int i = 0; i < (int) held.size(); ++i)
        {
            auto box = juce::Rectangle<float> (16.0f + (float) i * 118.0f, (float) y + 24.0f, 110.0f, 34.0f);
            const bool now = out >= 0 && (e.viewOrderPosition() == i || e.viewOrderPosition() == Engine::allPositions);
            g.setColour (now ? accent : panel);
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (now ? background : textColour);
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText (juce::String (i + 1) + "   " + u8 (noteName (held[(size_t) i])), box.toNearestInt(), juce::Justification::centred);
        }
        if (heldAll > (int) held.size())
        {
            g.setColour (dimText);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (u8 ("e ") + juce::String (heldAll - (int) held.size()) + u8 (" over max notes (") + juce::String (maxN) + ")",
                        16 + (int) held.size() * 118, y + 24, 300, 34, juce::Justification::centredLeft);
        }
        g.setColour (dimText.withAlpha (0.8f));
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (u8 ("a position above the held notes wraps from the bottom: with three notes, 4 is 1 and 5 is 2"), 16, y + 64, 900, 18,
                    juce::Justification::centredLeft);
    }
    g.setColour (dimText);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (u8 ("rows"), 16, ySet1 + labelH + 5, 60, 16, juce::Justification::centredLeft);
    g.drawText (u8 ("cycle"), 16, ySet2 + labelH + 5, 60, 16, juce::Justification::centredLeft);
    g.drawText (u8 ("sound"), 16, ySet3 + labelH - 2, 60, 16, juce::Justification::centredLeft);
    g.drawText (u8 ("and start"), 16, ySet3 + labelH + 12, 60, 16, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine (yStatus - 4, 16.0f, (float) getWidth() - 16.0f);
    // fondo dei cursori a barra, perche' si vedano anche al minimo
    for (auto* sl : { &maxNotes, &restartEvery, &repetitions, &transpSteps, &transpDist, &swing, &randomness, &velTime, &velTarget })
    {
        g.setColour (panel.withAlpha (sl->slider.isEnabled() ? 1.0f : 0.5f));
        g.fillRect (sl->slider.getBounds());
    }
}

void ArpeggioEditor::resized()
{
    const int left = 84, right = getWidth() - 16, gap = 10;
    const int colW = (right - left - 7 * gap) / 8;
    auto colX = [&] (int col) { return left + col * (colW + gap); };
    auto spanW = [&] (int span) { return colW * span + gap * (span - 1); };
    auto place = [&] (juce::Component& label, juce::Component& control, int col, int y, int span = 1)
    {
        label.setBounds (colX (col), y, spanW (span), labelH);
        control.setBounds (colX (col), y + labelH, spanW (span), controlH);
    };
    place (mode.label, mode.box, 0, ySet1);
    place (numbering.label, numbering.box, 1, ySet1);
    place (reassign.label, reassign.box, 2, ySet1);
    place (maxNotes.label, maxNotes.slider, 3, ySet1);
    place (latch.label, latch.box, 4, ySet1);
    place (scaleOn.label, scaleOn.box, 5, ySet1);
    place (tonic.label, tonic.box, 6, ySet1);
    place (scaleType.label, scaleType.box, 7, ySet1);

    place (restart.label, restart.box, 0, ySet2);
    place (restartEvery.label, restartEvery.slider, 1, ySet2);
    place (restartUnit.label, restartUnit.box, 2, ySet2);
    place (repetitions.label, repetitions.slider, 3, ySet2);
    place (transpSteps.label, transpSteps.slider, 4, ySet2);
    place (transpDist.label, transpDist.slider, 5, ySet2);
    place (swing.label, swing.slider, 6, ySet2);
    place (swingGrid.label, swingGrid.box, 7, ySet2);

    place (velTime.label, velTime.slider, 0, ySet3);
    place (velTarget.label, velTarget.slider, 1, ySet3);
    place (velRestart.label, velRestart.box, 2, ySet3);
    place (randomness.label, randomness.slider, 3, ySet3);
    place (run.label, run.box, 5, ySet3);
    place (startQuant.label, startQuant.box, 6, ySet3);
    place (reference.label, reference.box, 7, ySet3);
    runNote.setBounds (16, yStatus, right - 16, statusH);
    presetLabel.setBounds (370, 12, 54, 24);
    presetBox.setBounds (428, 12, 212, 24);

    // tabella
    const bool order = lastOrderMode;
    const int x0 = 16, numW = 40, noteW = 74, tx = x0 + numW + 4 + noteW + 6;
    const int textW = right - tx;
    // colonne nell'ordine in cui si vedono
    std::vector<Column> cols = order ? std::vector<Column> { Column::order, Column::times, Column::pitches, Column::accents, Column::durations, Column::offset }
                                     : std::vector<Column> { Column::times, Column::pitches, Column::accents, Column::durations, Column::offset };
    std::vector<float> share = order ? std::vector<float> { 0.24f, 0.21f, 0.18f, 0.15f, 0.14f, 0.08f } : std::vector<float> { 0.29f, 0.23f, 0.21f, 0.19f, 0.08f };
    std::vector<int> cx, cw;
    float acc = 0.0f;
    for (float s : share) { cx.push_back (tx + (int) (acc * (float) textW)); acc += s; cw.push_back (tx + (int) (acc * (float) textW) - cx.back() - 6); }
    headers[0].setBounds (x0, yHead, numW, labelH);
    headers[1].setBounds (x0 + numW + 4, yHead, noteW, labelH);
    for (size_t i = 0; i < 6; ++i)
    {
        if (i < cx.size()) headers[i + 2].setBounds (cx[i], yHead, cw[i], labelH);
        else headers[i + 2].setBounds ({});
    }
    for (int r = 0; r <= orderRowIndex; ++r)
    {
        const int y = r == orderRowIndex ? yRows : yRows + r * rowH;
        if (r < maxRows) rowLabels[(size_t) r].setBounds (x0, y, numW, rowH - 2);
        else orderRowLabel.setBounds (x0, y, numW, rowH - 2);
        noteCells[(size_t) r]->setBounds (x0 + numW + 4, y, noteW, rowH - 2);
    }
    for (auto& c : cells)
    {
        const int y = c->row == orderRowIndex ? yRows : yRows + c->row * rowH;
        const auto rowCols = c->row == orderRowIndex
            ? std::vector<Column> { Column::order, Column::times, Column::pitches, Column::accents, Column::durations, Column::offset }
            : std::vector<Column> { Column::times, Column::pitches, Column::accents, Column::durations, Column::offset };
        const size_t i = (size_t) (std::find (rowCols.begin(), rowCols.end(), c->col) - rowCols.begin());
        if (i < cx.size() && (c->row == orderRowIndex) == order) c->setBounds (cx[i], y, cw[i], rowH - 2);
    }

    reminder.setBounds (16, yRem, right - 16, remH);
    layoutTranslation();
    preview.setBounds (16, yPrev, getWidth() - 32, prevH);
}

void ArpeggioEditor::layoutTranslation()
{
    const int right = getWidth() - 16, w = right - 18;
    selTitle.setBounds (16, yTr, right - 16, 18);
    int y = yTr + 21;
    auto put = [&] (TokenLine& t) { const int h = std::max (19, t.heightFor (w)); t.setBounds (18, y, w, h); y += h; };
    if (lastOrderMode) put (translation[(size_t) Column::order]);
    for (Column c : { Column::times, Column::pitches, Column::accents, Column::durations, Column::offset }) put (translation[(size_t) c]);
    notesLine.setBounds (16, std::min (y + 2, yTr + trH - 20), right - 16, 20);
}
