#include "StyledPanel.h"
#include <fg/Presets.h>

#include <fg/Branch.h>
#include <fg/Mod.h>
#include <fg/Perform.h>
#include <fg/Steps.h>

#include <cmath>

using namespace FgStyle;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    int roundedInt (float v) { return (int) std::lround (v); }
    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

    // What a step's Mod output does over the step in Shapes mode (the engine's own curve: shape and rate together, an OFF step is flat 0).
    void drawShape (juce::Graphics& g, const fg::Step& step, float x, float y, float w, float h, juce::Colour colour)
    {
        fg::Step shown = step;
        shown.on = true;                    // an OFF step is drawn as its curve, dimmed by the caller's colour
        juce::Path p;
        const int n = 96;
        for (int k = 0; k <= n; ++k)
        {
            const double t = (double) k / n;
            const double v = fg::shapesModValue (shown, std::min (t, 0.9999));
            const float px = x + (float) t * w, py = y + h - (float) v * h;
            if (k == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    int readInt (juce::AudioProcessorValueTreeState& s, const char* id)
    {
        return roundedInt (s.getRawParameterValue (id)->load());
    }

    // The step editor's geometry (panel units), from the approved mock-up.
    constexpr float kColX0 = 40.0f, kColPitch = 141.0f, kColW = 130.0f;       // the eight step columns
    constexpr float kBoxY = 174.5f, kBoxH = 99.0f;                            // a step's value box
    constexpr float kOvX = 352.0f, kOvY = 112.0f, kOvW = 805.0f, kOvH = 26.0f; // the overview strip of all 64 steps
    constexpr float kTabX = 40.0f, kTabY = 82.0f, kTabH = 24.0f;
    constexpr float kTabCells[5] = { 84.0f, 140.0f, 84.0f, 108.0f, 76.0f };
    constexpr float kPageX = 84.0f, kPageY = 114.0f, kPageW = 240.0f, kPageH = 22.0f;
    const char* const kTabNames[5] = { "NOTE", "GATE LENGTH", "SLEW", "RATCHET", "MOD" };
}

//==============================================================================
// ChipSelector
ChipSelector::ChipSelector (juce::AudioProcessorValueTreeState& apvts, const char* id, const juce::StringArray& chipLabels,
                            std::vector<float> cellWidths, float size, float space)
    : parameterId (id), labels (chipLabels), cells (std::move (cellWidths)), fontSize (size), spacing (space)
{
    parameter = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id));
    jassert (parameter != nullptr);
    attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float v)
    {
        selected = juce::jlimit (0, juce::jmax (0, labels.size() - 1), roundedInt (v));
        repaint();
    });
    attachment->sendInitialUpdate();
}

int ChipSelector::indexAt (juce::Point<int> p) const
{
    if (p.y < 0 || p.y >= getHeight() || p.x < 0 || p.x >= getWidth() || labels.isEmpty())
        return -1;
    float total = 0.0f;
    for (int i = 0; i < labels.size(); ++i)
        total += i < (int) cells.size() ? cells[(std::size_t) i] : 1.0f;
    float x = 0.0f;
    for (int i = 0; i < labels.size(); ++i)
    {
        x += (i < (int) cells.size() ? cells[(std::size_t) i] : 1.0f) / total * (float) getWidth();
        if ((float) p.x < x)
            return i;
    }
    return labels.size() - 1;
}

bool ChipSelector::labelsFit() const
{
    float total = 0.0f;
    for (int i = 0; i < labels.size(); ++i)
        total += i < (int) cells.size() ? cells[(std::size_t) i] : 1.0f;
    for (int i = 0; i < labels.size(); ++i)
    {
        const float cw = (i < (int) cells.size() ? cells[(std::size_t) i] : 1.0f) / total * (float) getWidth();
        if (textWidth (labels[i], fontSize, false, spacing) + 18.0f > cw)
            return false;
    }
    return true;
}

void ChipSelector::select (int index)
{
    if (index >= 0 && index < labels.size() && attachment != nullptr)
        attachment->setValueAsCompleteGesture ((float) index);
}

void ChipSelector::mouseDown (const juce::MouseEvent& e)
{
    select (indexAt (e.getPosition()));
}

void ChipSelector::paint (juce::Graphics& g)
{
    drawPill (g, getLocalBounds().toFloat(), labels, selected, -1, cells, fontSize, spacing);
}

//==============================================================================
// StepperControl
StepperControl::StepperControl (juce::AudioProcessorValueTreeState& apvts, const char* id)
{
    parameter = apvts.getParameter (id);
    jassert (parameter != nullptr);
    attachment = std::make_unique<juce::ParameterAttachment> (*parameter, [this] (float v)
    {
        value = roundedInt (v);
        repaint();
        if (auto* p = getParentComponent()) p->repaint();       // the hints under the steppers follow the value
    });
    attachment->sendInitialUpdate();
}

void StepperControl::nudge (int delta)
{
    if (attachment == nullptr) return;
    const auto range = parameter->getNormalisableRange();
    const float next = juce::jlimit (range.start, range.end, (float) (value + delta));
    attachment->setValueAsCompleteGesture (next);
}

void StepperControl::mouseDown (const juce::MouseEvent& e)
{
    if (e.x < 30) nudge (-1);
    else if (e.x >= getWidth() - 30) nudge (+1);
}

void StepperControl::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    nudge (w.deltaY > 0.0f ? 1 : (w.deltaY < 0.0f ? -1 : 0));
}

void StepperControl::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto r = b.reduced (0.5f);
    g.setColour (gold());
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
    g.fillRect (30.0f, 1.0f, 0.7f, b.getHeight() - 2.0f);
    g.fillRect (b.getWidth() - 30.0f, 1.0f, 0.7f, b.getHeight() - 2.0f);
    textAt (g, "-", 15.0f, b.getHeight() * 0.5f + 4.5f, text(), 12.0f);
    textAt (g, juce::String (value), b.getWidth() * 0.5f, b.getHeight() * 0.5f + 5.0f, text(), 14.0f, juce::Justification::centred, true);
    textAt (g, "+", b.getWidth() - 15.0f, b.getHeight() * 0.5f + 4.5f, text(), 12.0f);
}

//==============================================================================
// KnobCard
KnobCard::KnobCard (juce::AudioProcessorValueTreeState& apvts, const char* id, const juce::String& cardTitle,
                    std::function<juce::String (double)> readoutFn, std::function<juce::String()> noteFn)
    : parameterId (id), title (cardTitle), readout (std::move (readoutFn)), note (std::move (noteFn))
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (1.25f * kPi, 2.75f * kPi, true);
    slider.onValueChange = [this] { repaint(); };
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    addAndMakeVisible (slider);
}

void KnobCard::resized()
{
    slider.setBounds (getWidth() / 2 - 33, 1, 66, 66);
}

juce::Font KnobCard::readoutFont (const juce::String& s) const
{
    float size = 11.0f;
    while (size > 8.5f && textWidth (s, size) > kTextRoom)
        size -= 0.25f;
    return font (size);
}

juce::Font KnobCard::noteFont (const juce::String& s) const
{
    float size = 10.5f, spacing = 1.0f;
    while (size > 8.0f && widthOf (s, font (size, false, spacing)) > kTextRoom)
    {
        size -= 0.25f;
        spacing = juce::jmax (0.3f, spacing - 0.05f);
    }
    return font (size, false, spacing);
}

void KnobCard::paint (juce::Graphics& g)
{
    const float cx = (float) getWidth() * 0.5f;
    textAt (g, title, cx, 86.0f, text(), 11.0f, juce::Justification::centred, false, 2.0f);
    const juce::String r = readout (slider.getValue());
    {
        const auto f = readoutFont (r);
        g.setColour (muted());
        g.setFont (f);
        g.drawText (r, juce::Rectangle<float> (cx - 100.0f, 101.0f - f.getAscent(), 200.0f, f.getHeight()), juce::Justification::centred, false);
    }
    const juce::String n = note();
    {
        const auto f = noteFont (n);
        g.setColour (muted().withAlpha (0.8f));
        g.setFont (f);
        g.drawText (n, juce::Rectangle<float> (cx - 100.0f, 116.0f - f.getAscent(), 200.0f, f.getHeight()), juce::Justification::centred, false);
    }
}

//==============================================================================
// StepEditor
StepEditor::StepEditor (FractalGardenProcessor& p) : proc (p)
{
    setBounds (kX, kY, kW, kH);
}

int StepEditor::length() const   { return readInt (proc.getValueTreeState(), fg::id::length); }
int StepEditor::scaleIndex() const { return juce::jlimit (0, fg::kNumScales - 1, readInt (proc.getValueTreeState(), fg::id::scale)); }
int StepEditor::keyIndex() const   { return juce::jlimit (0, fg::kNumKeys - 1, readInt (proc.getValueTreeState(), fg::id::key)); }
int StepEditor::rootValue() const  { return readInt (proc.getValueTreeState(), fg::id::root); }
int StepEditor::baseNoteValue() const { return juce::jlimit (0, fg::kMaxBaseNote, readInt (proc.getValueTreeState(), fg::id::baseNote)); }
int StepEditor::pitchSnapValue() const { return juce::jlimit (0, fg::kNumPitchSnaps - 1, readInt (proc.getValueTreeState(), fg::id::pitchSnap)); }
int StepEditor::bendRangeValue() const { return juce::jlimit (1, fg::kMaxBendRange, readInt (proc.getValueTreeState(), fg::id::bendRange)); }
int StepEditor::activePages() const { return juce::jlimit (1, fg::kNumPages, (length() + fg::kStepsPerPage - 1) / fg::kStepsPerPage); }
int StepEditor::modMode() const  { return readInt (proc.getValueTreeState(), fg::id::modMode); }
int StepEditor::tab() const      { return proc.getEditorTab(); }
int StepEditor::page() const     { return proc.getEditorPage(); }

void StepEditor::selectTab (int t)   { proc.setEditorTab (t);  refresh(); repaint(); }
void StepEditor::selectPage (int p)  { proc.setEditorPage (juce::jlimit (0, activePages() - 1, p)); refresh(); repaint(); }

void StepEditor::toggleStep (int i)
{
    if (i < 0 || i >= fg::kNumSteps) return;
    auto s = proc.getSteps().steps[(std::size_t) i];
    s.on = ! s.on;
    proc.setStep (i, s);
    repaint();
}

void StepEditor::refresh()
{
    const int rev = proc.getStepsRevision(), t = tab(), pg = page(), len = length(), mm = modMode();
    const int sc = scaleIndex(), ky = keyIndex(), rt = rootValue(), sn = pitchSnapValue();
    const int en = proc.entryOn() ? proc.getEntryStep() : -1;
    if (rev != lastRevision || en != lastEntry || t != lastTab || pg != lastPage || len != lastLength || mm != lastModMode || sc != lastScale || ky != lastKey || rt != lastRoot || sn != lastSnap)
    {
        lastSnap = sn;
        lastEntry = en;
        lastRevision = rev; lastTab = t; lastPage = pg; lastLength = len; lastModMode = mm; lastScale = sc; lastKey = ky; lastRoot = rt;
        repaint();
    }
}

// The column and the overview bar of a step on the page that is showing (panel coordinates).
juce::Array<juce::Rectangle<int>> StepEditor::playheadAreas (int step) const
{
    juce::Array<juce::Rectangle<int>> a;
    if (step < 0 || step >= fg::kNumSteps)
        return a;
    const float pitch = kOvW / 64.0f;
    a.add ({ (int) (kOvX + (float) step * pitch) - 2, (int) kOvY - 3, (int) pitch + 5, (int) kOvH + 7 });
    const int c = step - page() * 8;
    if (c >= 0 && c < 8)
        a.add ({ (int) (kColX0 + (float) c * kColPitch) - 3, 150, (int) kColW + 7, 190 });
    return a;
}

void StepEditor::setPlayhead (int step)
{
    if (step == playhead)
        return;
    for (auto r : playheadAreas (playhead)) repaint (r.translated (-kX, -kY));
    playhead = step;
    for (auto r : playheadAreas (playhead)) repaint (r.translated (-kX, -kY));
}

double StepEditor::overviewFraction (const fg::Step& s, int tabIndex) const
{
    switch (tabIndex)
    {
        case 0:  return fg::storedToDegree (s.note, scaleIndex()) / (double) juce::jmax (1, fg::degreeCount (scaleIndex()) - 1);
        case 1:  return s.gate / (double) fg::kGateMax;
        case 2:  return s.slew / (double) fg::kSlewMax;
        case 3:  return s.ratchet / (double) fg::kRatchetMax;      // the place in the list x1 x2 x3 x4 x6 x8 x16 x32
        default: return modMode() == 0 ? (s.modShape + 1) / (double) fg::kNumModShapes : s.mod / (double) fg::kModMax;
    }
}

void StepEditor::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::translation ((float) -kX, (float) -kY));    // draw in panel coordinates, like the mock-up

    const auto data = proc.getSteps();
    const int tb = tab(), pg = page(), len = length();
    const bool shapesMode = modMode() == 0;

    // The tab pill and the page pill (the page numbers that LENGTH does not reach are dim)
    {
        juce::StringArray tabs, pages;
        for (auto* n : kTabNames) tabs.add (n);
        for (int i = 1; i <= 8; ++i) pages.add (juce::String (i));
        drawPill (g, { kTabX, kTabY, 492.0f, kTabH }, tabs, tb, -1, std::vector<float> (kTabCells, kTabCells + 5));
        drawPill (g, { kPageX, kPageY, kPageW, kPageH }, pages, pg, activePages());
        textAt (g, "MOD OUT", 700.0f, 98.0f, goldText(), 11.0f, juce::Justification::centredLeft, false, 1.5f);
        textAt (g, "PAGE", 40.0f, 129.0f, goldText(), 11.0f, juce::Justification::centredLeft, false, 1.5f);
    }

    // Overview of all 64 steps; the first eight of the page that is showing are framed
    const float pitch = kOvW / 64.0f;
    for (int s = 0; s < 64; ++s)
    {
        const bool beyond = s >= len;
        const auto& st = data.steps[(std::size_t) s];
        const float x = kOvX + (float) s * pitch;
        if (beyond)
        {
            g.setColour (muted().withAlpha (0.25f));
            g.fillRoundedRectangle (x + 1.0f, kOvY + kOvH - 3.0f, pitch - 2.2f, 2.0f, 1.0f);
        }
        else
        {
            const float hh = juce::jmax (2.0f, (float) overviewFraction (st, tb) * (kOvH - 4.0f));
            g.setColour ((s == playhead ? lamp() : text()).withAlpha (s == playhead ? 1.0f : (st.on ? 0.45f : 0.18f)));
            g.fillRoundedRectangle (x + 1.0f, kOvY + kOvH - 2.0f - hh, pitch - 2.2f, hh, 1.2f);
        }
    }
    g.setColour (gold());
    g.drawRoundedRectangle (kOvX + (float) pg * 8.0f * pitch - 1.0f + 0.5f, kOvY - 2.0f + 0.5f, 8.0f * pitch + 1.0f, kOvH + 3.0f, 4.0f, 0.9f);

    // The eight step columns
    for (int c = 0; c < 8; ++c)
    {
        const int s = pg * 8 + c;
        const float x = kColX0 + (float) c * kColPitch;
        const bool beyond = s >= len, playing = s == playhead;
        const auto& st = data.steps[(std::size_t) s];
        const bool on = st.on;
        const float dimf = beyond ? 0.35f : 1.0f;

        textAt (g, "STEP", x + 2.0f, 164.0f, muted().withAlpha (dimf), 11.0f, juce::Justification::centredLeft, false, 1.5f);
        textAt (g, juce::String (s + 1), x + 44.0f, 165.0f, (playing ? lampText() : text()).withAlpha (dimf), 14.0f, juce::Justification::centredLeft, true);

        const auto box = juce::Rectangle<float> (x + 0.5f, kBoxY, kColW - 1.0f, kBoxH);
        g.setColour ((playing ? lamp() : gold()).withAlpha (playing ? 1.0f : (beyond ? 0.3f : 0.7f)));
        g.drawRoundedRectangle (box, 6.0f, playing ? 1.3f : 0.8f);
        if (proc.entryOn() && s == proc.getEntryStep() && ! beyond)     // where the next key goes
        {
            g.setColour (text());
            g.drawRoundedRectangle (box.reduced (3.0f), 4.0f, 2.0f);
        }

        juce::String readout = "-";
        if (! beyond)
        {
            if (tb == 0)
            {
                g.setColour (gold().withAlpha (0.18f));
                for (int k = 1; k < 5; ++k)
                    g.fillRect (x + 6.0f, kBoxY + kBoxH * (float) k / 5.0f - 0.25f, kColW - 12.0f, 0.5f);
            }
            if (tb == 4 && shapesMode)
            {
                drawShape (g, st, x + 16.0f, kBoxY + 10.0f, 98.0f, 56.0f, text().withAlpha (on ? 0.9f : 0.35f));
                textAt (g, on ? fg::kModRateCaptions[st.modRate] : "0 V", x + 65.0f, kBoxY + kBoxH - 12.0f, muted().withAlpha (on ? 1.0f : 0.5f), 10.5f);
                readout = fg::kModShapeNames[st.modShape];
            }
            else
            {
                const double frac = overviewFraction (st, tb);
                const float bh = juce::jmax (6.0f, (float) frac * (kBoxH - 8.0f));
                const float by = kBoxY + kBoxH - 4.0f - bh;
                g.setColour (text().withAlpha (on ? 0.12f : 0.06f));
                g.fillRoundedRectangle (x + 22.0f, by, 86.0f, bh, 2.0f);
                g.setColour (text().withAlpha (on ? 0.9f : 0.35f));
                g.fillRoundedRectangle (x + 22.0f, by, 86.0f, 2.2f, 1.0f);
                char nm[16];
                switch (tb)
                {
                    case 0:
                    {
                        const auto pp = fg::playedPitch (st.note, st.fine, pitchSnapValue(), scaleIndex(), keyIndex(), rootValue(), baseNoteValue(), bendRangeValue());
                        fg::noteName (pp.note, nm, sizeof nm);
                        readout = nm;
                        if (pitchSnapValue() == fg::kSnapFree)             // FREE: the cents left over after the nearest semitone
                        {
                            const int cents = (int) std::lround ((pp.bend - fg::kBendCenter) * bendRangeValue() * 100.0 / (double) fg::kBendCenter);
                            if (cents != 0)
                                readout << (cents > 0 ? " +" : " ") << cents << "c";
                        }
                        break;
                    }
                    case 1:  readout = juce::String (st.gate) + " %"; break;
                    case 2:  readout = juce::String (st.slew) + " %"; break;
                    case 3:  readout = "x" + juce::String (fg::kRatchetAmounts[juce::jlimit (0, fg::kRatchetMax, (int) st.ratchet)]); break;
                    default: readout = juce::String (st.mod) + " %"; break;
                }
            }
        }

        const float rs = readout.length() < 9 ? 13.0f : 11.0f;
        textAt (g, readout, x + 65.0f, 296.0f, beyond ? faint() : (on ? text() : faint()), rs, juce::Justification::centred, true, 1.0f);

        // The ON / OFF switch
        g.setColour (gold().withAlpha (beyond ? 0.3f : 1.0f));
        g.drawRoundedRectangle (x + 0.5f, 308.5f, kColW - 1.0f, 21.0f, 10.5f, 0.7f);
        if (beyond)
            textAt (g, "BEYOND LENGTH", x + 65.0f, 323.0f, muted().withAlpha (0.45f), 10.5f, juce::Justification::centred, false, 1.0f);
        else
        {
            drawLamp (g, x + 22.0f, 319.0f, on, on ? 3.2f : 3.0f);
            textAt (g, on ? "ON" : "OFF", x + 70.0f, 323.0f, on ? text() : muted(), 11.0f, juce::Justification::centred, false, 1.3f);
        }
    }
}

int StepEditor::tabCellAt (juce::Point<int> p) const
{
    if ((float) p.y < kTabY || (float) p.y >= kTabY + kTabH)
        return -1;
    float x = kTabX;
    for (int i = 0; i < 5; ++i)
    {
        if ((float) p.x >= x && (float) p.x < x + kTabCells[i])
            return i;
        x += kTabCells[i];
    }
    return -1;
}

int StepEditor::pageCellAt (juce::Point<int> p) const
{
    if ((float) p.y < kPageY || (float) p.y >= kPageY + kPageH || (float) p.x < kPageX || (float) p.x >= kPageX + kPageW)
        return -1;
    return (int) (((float) p.x - kPageX) / (kPageW / 8.0f));
}

void StepEditor::dragValue (int stepIndex, int tabIndex, float mouseY)
{
    if (tabIndex == 0 && pitchSnapValue() == fg::kSnapFree && stepIndex >= 0 && stepIndex < fg::kNumSteps && stepIndex < length())
    {
        // FREE: relative drag, 10 cents per pixel (1 cent with Shift held down, see mouseDrag)
        const int cents = dragStartCents + (int) std::lround ((dragStartY - mouseY) * dragCentsPerPixel);
        auto s = proc.getSteps().steps[(std::size_t) stepIndex];
        fg::setPitchCents (s.note, s.fine, cents, scaleIndex(), rootValue());
        proc.setStep (stepIndex, s);
        repaint();
        return;
    }
    setValue (stepIndex, tabIndex, 1.0f - juce::jlimit (0.0f, 1.0f, (mouseY - kBoxY - 4.0f) / (kBoxH - 8.0f)));
}

void StepEditor::setValue (int stepIndex, int tabIndex, float fraction)
{
    if (stepIndex < 0 || stepIndex >= fg::kNumSteps || stepIndex >= length())
        return;
    const float f = juce::jlimit (0.0f, 1.0f, fraction);
    auto s = proc.getSteps().steps[(std::size_t) stepIndex];
    switch (tabIndex)
    {
        case 0:
            if (pitchSnapValue() == fg::kSnapStep)
            {
                s.note = (std::uint8_t) fg::degreeToStored (roundedInt (f * (float) (fg::degreeCount (scaleIndex()) - 1)), scaleIndex());
                s.fine = 0;
            }
            else        // SEMITONES (and a plain click in FREE): the height gives a whole semitone anywhere between the lowest and the highest scale note
            {
                const int lo = fg::pitchCentsOf (fg::degreeToStored (0, scaleIndex()), 0, scaleIndex(), rootValue());
                const int hi = fg::pitchCentsOf (fg::degreeToStored (fg::degreeCount (scaleIndex()) - 1, scaleIndex()), 0, scaleIndex(), rootValue());
                fg::setPitchCents (s.note, s.fine, lo + roundedInt (f * (float) ((hi - lo) / 100)) * 100, scaleIndex(), rootValue());
            }
            break;
        case 1:  s.gate = (std::uint8_t) roundedInt (f * (float) fg::kGateMax); break;
        case 2:  s.slew = (std::uint8_t) roundedInt (f * (float) fg::kSlewMax); break;
        case 3:  s.ratchet = (std::uint8_t) roundedInt (f * (float) fg::kRatchetMax); break;
        default: s.mod = (std::uint8_t) roundedInt (f * (float) fg::kModMax); break;
    }
    proc.setStep (stepIndex, s);
    repaint();
}

void StepEditor::nudgeNote (int stepIndex, int cents)
{
    if (stepIndex < 0 || stepIndex >= fg::kNumSteps || stepIndex >= length() || pitchSnapValue() == fg::kSnapStep)
        return;
    auto s = proc.getSteps().steps[(std::size_t) stepIndex];
    fg::nudgePitchCents (s.note, s.fine, cents, scaleIndex(), rootValue(), pitchSnapValue() == fg::kSnapSemitones);
    proc.setStep (stepIndex, s);
    repaint();
}

void StepEditor::resetValue (int stepIndex, int tabIndex)
{
    if (stepIndex < 0 || stepIndex >= fg::kNumSteps || stepIndex >= length())
        return;
    auto st = proc.getSteps().steps[(std::size_t) stepIndex];
    const fg::Step defaults;
    switch (tabIndex)
    {
        case 0:  st.note = defaults.note; st.fine = 0; break;
        case 1:  st.gate = defaults.gate; break;
        case 2:  st.slew = defaults.slew; break;
        case 3:  st.ratchet = defaults.ratchet; break;
        default: st.mod = defaults.mod; break;
    }
    proc.setStep (stepIndex, st);
    repaint();
}

void StepEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition() + juce::Point<int> (kX, kY);        // panel coordinates
    dragStep = -1;

    if (const int t = tabCellAt (p); t >= 0) { selectTab (t); return; }
    if (const int pg = pageCellAt (p); pg >= 0)
    {
        if (pg < activePages())             // a page that LENGTH does not reach cannot be chosen
            selectPage (pg);
        return;
    }
    if (juce::Rectangle<float> (kOvX, kOvY - 2.0f, kOvW, kOvH + 4.0f).contains (p.toFloat()))
    {
        selectPage (juce::jlimit (0, activePages() - 1, (int) (((float) p.x - kOvX) / (kOvW / 64.0f) / 8.0f)));
        return;
    }

    for (int c = 0; c < 8; ++c)
    {
        const int s = page() * 8 + c;
        const float x = kColX0 + (float) c * kColPitch;
        if (s >= length())
            continue;
        if (juce::Rectangle<float> (x, 306.0f, kColW, 26.0f).contains (p.toFloat())) { toggleStep (s); return; }
        if (juce::Rectangle<float> (x, kBoxY - 0.5f, kColW, kBoxH + 1.0f).contains (p.toFloat()))
        {
            if (tab() == 4 && modMode() == 0)             // Mod, Shapes: a click goes to the next shape; the caption strip at the bottom, to the next rate
            {                                             // (shift or right click goes back one)
                auto st = proc.getSteps().steps[(std::size_t) s];
                const int dir = (e.mods.isShiftDown() || e.mods.isPopupMenu()) ? -1 : 1;
                if ((float) p.y >= kBoxY + kBoxH - 24.0f)
                    st.modRate = (std::uint8_t) ((st.modRate + dir + fg::kNumModRates) % fg::kNumModRates);
                else
                    st.modShape = (std::uint8_t) ((st.modShape + dir + fg::kNumModShapes) % fg::kNumModShapes);
                proc.setStep (s, st);
                repaint();
            }
            else
            {
                dragStep = s;
                if (tab() == 0 && pitchSnapValue() == fg::kSnapFree)
                {
                    // FREE: a click does not jump; the drag moves the pitch from where it is
                    const auto& st = proc.getSteps().steps[(std::size_t) s];
                    dragStartY = (float) p.y;
                    dragStartCents = fg::pitchCentsOf (st.note, st.fine, scaleIndex(), rootValue());
                    dragCentsPerPixel = e.mods.isShiftDown() ? 1.0f : 10.0f;
                }
                else
                    dragValue (s, tab(), (float) p.y);
            }
            return;
        }
    }
}

void StepEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStep >= 0)
    {
        if (tab() == 0 && pitchSnapValue() == fg::kSnapFree)
        {
            const float newRate = e.mods.isShiftDown() ? 1.0f : 10.0f;
            if (newRate != dragCentsPerPixel)         // Shift pressed or let go mid-drag: carry on from here without a jump
            {
                const auto& st = proc.getSteps().steps[(std::size_t) dragStep];
                dragStartY = (float) (e.getPosition().y + kY);
                dragStartCents = fg::pitchCentsOf (st.note, st.fine, scaleIndex(), rootValue());
                dragCentsPerPixel = newRate;
            }
        }
        dragValue (dragStep, tab(), (float) (e.getPosition().y + kY));
    }
}

// The mouse wheel over a step's box on the Note tab (SEMITONES: one semitone a notch; FREE: 10 cents, 1 cent with Shift).
void StepEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int s = stepUnder (e.getPosition() + juce::Point<int> (kX, kY));
    if (s < 0 || tab() != 0 || pitchSnapValue() == fg::kSnapStep)
        return;
    const int notches = w.deltaY > 0.0f ? 1 : (w.deltaY < 0.0f ? -1 : 0);
    const int unit = pitchSnapValue() == fg::kSnapSemitones ? 100 : (e.mods.isShiftDown() ? 1 : 10);
    nudgeNote (s, notches * unit);
}

int StepEditor::stepUnder (juce::Point<int> p) const
{
    for (int c = 0; c < 8; ++c)
    {
        const int s = page() * 8 + c;
        const float x = kColX0 + (float) c * kColPitch;
        if (s < length() && juce::Rectangle<float> (x, kBoxY - 0.5f, kColW, kBoxH + 1.0f).contains (p.toFloat()))
            return s;
    }
    return -1;
}

// A double click on a step's box puts that tab's value back to its default (the Mod tab in Shapes mode cycles shapes on a click, so it is left alone).
void StepEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int s = stepUnder (e.getPosition() + juce::Point<int> (kX, kY));
    if (s < 0)
        return;
    if (tab() == 4 && modMode() == 0)         // Shapes: a double click puts the shape and the rate back to their defaults
    {
        auto st = proc.getSteps().steps[(std::size_t) s];
        const fg::Step defaults;
        st.modShape = defaults.modShape;
        st.modRate = defaults.modRate;
        proc.setStep (s, st);
        repaint();
        return;
    }
    resetValue (s, tab());
}

//==============================================================================
// ChanceMixPanel
ChanceMixPanel::ChanceMixPanel (juce::AudioProcessorValueTreeState& apvts)
{
    static const char* const paramIds[8] = { fg::id::chanceForward, fg::id::chanceBackward, fg::id::chancePendulum, fg::id::chancePingPong,
                                             fg::id::chanceRandom, fg::id::chanceDrunk, fg::id::chanceRunMin, fg::id::chanceRunMax };
    static const char* const names[8] = { "FWD", "BACK", "PEND", "PING-PONG", "RANDOM", "DRUNK", "SHORTEST", "LONGEST" };
    for (int i = 0; i < 8; ++i)
    {
        auto d = std::make_unique<Dial>();
        d->name = names[i];
        d->slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        d->slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        d->slider.setRotaryParameters (1.25f * kPi, 2.75f * kPi, true);
        d->slider.onValueChange = [this] { repaint(); };
        d->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramIds[i], d->slider);
        addAndMakeVisible (d->slider);
        ids.push_back (paramIds[i]);
        dials.push_back (std::move (d));
    }
    done.getProperties().set ("fontSize", 11.0);
    done.onClick = [this] { if (onDone) onDone(); };
    addAndMakeVisible (done);
}

void ChanceMixPanel::resized()
{
    const float cw = (float) (kWidth - 32) / 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        const int cx = (int) std::lround (16.0f + cw * (float) i + cw * 0.5f);
        dials[(std::size_t) i]->slider.setBounds (cx - 30, kTop + 82 - 30, 60, 60);
    }
    done.setBounds (kWidth - 84, kTop + 12, 68, 22);
}

void ChanceMixPanel::paint (juce::Graphics& g)
{
    g.fillAll (panel());
    g.addTransform (juce::AffineTransform::translation (0.0f, (float) kTop));
    drawFrame (g, 0.5f, 0.5f, (float) kWidth - 1.0f, (float) (kHeight - kTop) - 1.0f, "CHANCE MIX");
    textAt (g, utf8 ("weights: how often each order is picked  \xc2\xb7  run: steps before it switches"), (float) kWidth - 100.0f, 30.0f, muted(), 10.5f,
            juce::Justification::centredRight);

    const float cw = (float) (kWidth - 32) / 8.0f;
    for (int i = 0; i < 8; ++i)
    {
        const float cx = 16.0f + cw * (float) i + cw * 0.5f;
        textAt (g, dials[(std::size_t) i]->name, cx, 129.0f, text(), 10.5f, juce::Justification::centred, false, 1.3f);
        textAt (g, juce::String (roundedInt ((float) dials[(std::size_t) i]->slider.getValue())), cx, 144.0f, muted(), 11.0f);
    }
    g.setColour (gold().withAlpha (0.5f));
    g.fillRect (16.0f + cw * 6.0f - 0.35f, 50.0f, 0.7f, 106.0f);
}

//==============================================================================
// SettingsPanel
namespace
{
    constexpr const char* kStepperIds[6]   = { fg::id::midiChannel, fg::id::ccSlew, fg::id::ccMod, fg::id::baseNote, fg::id::rangeOctaves, fg::id::bendRange };
    constexpr const char* kStepperNames[6] = { "MIDI CHANNEL", "SLEW CC", "MOD CC", "BASE NOTE", "RANGE (OCTAVES)", "BEND RANGE" };
    constexpr const char* kReseedIds[5]    = { fg::id::reseedFilterNote, fg::id::reseedFilterGate, fg::id::reseedFilterSlew,
                                               fg::id::reseedFilterRatchet, fg::id::reseedFilterMod };
    constexpr const char* kReseedNames[5]  = { "NOTE", "GATE", "SLEW", "RATCHET", "MOD" };
    constexpr const char* kRegenIds[9]     = { fg::id::regenNote, fg::id::regenGate, fg::id::regenSlew, fg::id::regenRatchet, fg::id::regenStepOnOff,
                                               fg::id::regenLength, fg::id::regenResize, fg::id::regenRotate, fg::id::regenTranspose };
    constexpr const char* kRegenNames[9]   = { "NOTE", "GATE", "SLEW", "RATCHET", "ON / OFF", "LENGTH", "RESIZE", "ROTATE", "TRANSPOSE" };

    float optionWidth (const char* label) { return 17.0f + textWidth (label, 11.0f, false, 1.3f) + 6.0f; }
}

SettingsPanel::SettingsPanel (juce::AudioProcessorValueTreeState& apvts) : state (apvts)
{
    for (int i = 0; i < 6; ++i)
    {
        auto st = std::make_unique<Stepper>();
        st->name = kStepperNames[i];
        st->control = std::make_unique<StepperControl> (apvts, kStepperIds[i]);
        addAndMakeVisible (*st->control);
        ids.push_back (kStepperIds[i]);
        steppers.push_back (std::move (st));
    }

    snapChips = std::make_unique<ChipSelector> (apvts, fg::id::pitchSnap, juce::StringArray { "STEP", "SEMITONES", "FREE" });
    addAndMakeVisible (*snapChips);
    ids.push_back (fg::id::pitchSnap);

    resizeChips = std::make_unique<ChipSelector> (apvts, fg::id::resizeMethod, juce::StringArray { "SPREAD", "STRETCH", "CLONE" });
    addAndMakeVisible (*resizeChips);
    ids.push_back (fg::id::resizeMethod);

    auto addToggle = [&] (std::vector<std::unique_ptr<Toggle>>& list, const char* id, const char* label)
    {
        auto t = std::make_unique<Toggle>();
        t->button.setButtonText (label);
        t->button.getProperties().set ("option", true);
        t->button.getProperties().set ("fontSize", 11.0);
        t->button.setClickingTogglesState (true);
        t->attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, t->button);
        addAndMakeVisible (t->button);
        ids.push_back (id);
        list.push_back (std::move (t));
    };
    for (int i = 0; i < 5; ++i) addToggle (reseedToggles, kReseedIds[i], kReseedNames[i]);
    for (int i = 0; i < 9; ++i) addToggle (regenToggles, kRegenIds[i], kRegenNames[i]);

    done.getProperties().set ("fontSize", 11.0);
    done.onClick = [this] { if (onDone) onDone(); };
    addAndMakeVisible (done);
}

void SettingsPanel::resized()
{
    for (int i = 0; i < 4; ++i)
        steppers[(std::size_t) i]->control->setBounds (24 + i * 196, kTop + 72, 168, 24);
    steppers[4]->control->setBounds (24, kTop + 420, 168, 24);
    steppers[5]->control->setBounds (24 + 196, kTop + 420, 168, 24);
    snapChips->setBounds (24 + 392, kTop + 420, 300, 24);
    resizeChips->setBounds (24, kTop + 168, 270, 24);
    float x = 24.0f;
    for (int i = 0; i < 5; ++i)
    {
        const float w = optionWidth (kReseedNames[i]);
        reseedToggles[(std::size_t) i]->button.setBounds ((int) x, kTop + 251, (int) w, 22);
        x += w - 2.0f + 22.0f;
    }
    x = 24.0f;
    for (int i = 0; i < 9; ++i)
    {
        const float w = optionWidth (kRegenNames[i]);
        regenToggles[(std::size_t) i]->button.setBounds ((int) x, kTop + 333, (int) w, 22);
        x += w - 2.0f + 18.0f;
    }
    done.setBounds (kWidth - 92, kTop + 12, 74, 22);
}

void SettingsPanel::paint (juce::Graphics& g)
{
    g.fillAll (panel());
    g.addTransform (juce::AffineTransform::translation (0.0f, (float) kTop));
    drawFrame (g, 0.5f, 0.5f, (float) kWidth - 1.0f, (float) (kHeight - kTop) - 1.0f, "SETTINGS");
    textAt (g, utf8 ("the manual's options, as plain settings  \xc2\xb7  saved with the project"), (float) kWidth - 110.0f, 26.0f, muted(), 10.5f,
            juce::Justification::centredRight);

    auto rowTitle = [&] (float x, float y, const juce::String& s) { textAt (g, s, x, y, goldText(), 11.0f, juce::Justification::centredLeft, false, 1.5f); };
    auto hint = [&] (float x, float y, const juce::String& s, juce::Colour c = muted()) { textAt (g, s, x, y, c, 10.5f, juce::Justification::centredLeft); };
    auto sep = [&] (float y) { g.setColour (gold().withAlpha (0.35f)); g.fillRect (14.0f, y - 0.3f, (float) kWidth - 28.0f, 0.6f); };

    for (int i = 0; i < 4; ++i)
        rowTitle ((float) (24 + i * 196), 62.0f, steppers[(std::size_t) i]->name);
    {
        char nm[16];
        fg::noteName (steppers[3]->control->getValue(), nm, sizeof nm);
        hint (24.0f, 118.0f, "channel 1 to 16");
        hint (24.0f + 196.0f, 118.0f, "CC 0 to 127 (default 84)");
        hint (24.0f + 392.0f, 118.0f, "CC 0 to 127 (default 1)");
        hint (24.0f + 588.0f, 118.0f, "= " + juce::String (nm) + " in Logic", text());
    }
    sep (134.0f);
    rowTitle (24.0f, 158.0f, "RESIZE METHOD");
    hint (314.0f, 184.0f, "how EXPAND fills the new steps: SPREAD leaves them empty,");
    hint (314.0f, 200.0f, "STRETCH repeats each step, CLONE repeats the whole pattern");
    sep (216.0f);
    rowTitle (24.0f, 240.0f, "RESEED ALL CHANGES");
    hint (24.0f, 286.0f, "lit = included when RESEED ALL is pressed (the single RESEED buttons are not affected)");
    sep (300.0f);
    rowTitle (24.0f, 322.0f, "BRANCHES ARE MADE AGAIN BY");
    hint (24.0f, 368.0f, "lit = this kind of edit makes the branches again (Mod edits always do; Unmutate and Pattern Load always do)");
    sep (386.0f);
    rowTitle (24.0f, 410.0f, steppers[4]->name);
    rowTitle (24.0f + 196.0f, 410.0f, steppers[5]->name);
    rowTitle (24.0f + 392.0f, 410.0f, "PITCH SNAP");
    {
        const int octaves = steppers[4]->control->getValue();
        hint (24.0f, 466.0f, "from the base note up (" + juce::String (octaves) + (octaves == 1 ? " octave)" : " octaves)"));
        hint (24.0f, 482.0f, "limits Reseed and Mutate. 5 = full range");
        hint (24.0f + 196.0f, 466.0f, "+/- semitones; match your synth");
        hint (24.0f + 392.0f, 466.0f, "STEP = scale notes, SEMITONES = whole notes");
        hint (24.0f + 392.0f, 482.0f, "FREE = exact pitch (sends pitch bend)");
    }
}

//==============================================================================
// The panel
namespace
{
    constexpr float kKnobX[3] = { 175.0f, 315.0f, 455.0f };
    constexpr float kKnobY = 412.0f;

    const juce::Rectangle<int> kHeaderLeft   { 20, 6, 330, 52 };
    const juce::Rectangle<int> kHeaderLamps  { 1038, 12, 26, 40 };
    const juce::Rectangle<int> kTreeArea     { 640, 376, 536, 38 };
    const juce::Rectangle<int> kSlotText     { 300, 672, 290, 16 };
    const juce::Rectangle<int> kLengthText   { 70, 608, 36, 22 };
    const juce::Rectangle<int> kRootText     { 976, 608, 66, 22 };
    const juce::Rectangle<int> kSharedText   { 850, 776, 330, 16 };
}

FractalGardenStyledPanel::FractalGardenStyledPanel (FractalGardenProcessor& p, const juce::String& version)
    : proc (p), state (p.getValueTreeState()), versionText (version)
{
    setSize (kWidth, kHeight);

    // The fixed artwork, held as a stored picture; the controls sit on top of it.
    backdrop = std::make_unique<Backdrop> (*this);
    backdrop->setBounds (0, 0, kWidth, kHeight);
    backdrop->setBufferedToImage (true);
    addAndMakeVisible (*backdrop);

    // Header
    plainSliders.getProperties().set ("fontSize", 10.5);
    plainSliders.onClick = [this] { if (onSwitchToPlain) onSwitchToPlain(); };
    plainSliders.setBounds (1072, 34, 108, 20);
    addAndMakeVisible (plainSliders);
    settingsButton.getProperties().set ("fontSize", 10.5);
    settingsButton.onClick = [this] { openSettings (! settingsPanel->isVisible()); };
    settingsButton.setBounds (1072, 8, 108, 20);
    addAndMakeVisible (settingsButton);

    // 1.4.0: the factory presets
    for (int i = 0; i < fg::kNumPresets; ++i)
        presetMenu.addItem (fg::makePreset (i).name, i + 1);
    presetMenu.setTextWhenNothingSelected ("PRESETS");
    presetMenu.setSelectedId (proc.getPresetIndex() + 1, juce::dontSendNotification);
    presetMenu.onChange = [this] { if (presetMenu.getSelectedId() > 0) proc.loadPreset (presetMenu.getSelectedId() - 1); };
    presetMenu.setBounds (874, 18, 128, 24);
    addAndMakeVisible (presetMenu);

    // Step editor and the Mod Out pill (on top of its frame)
    stepEditor = std::make_unique<StepEditor> (proc);
    addAndMakeVisible (*stepEditor);
    modOutChips = std::make_unique<ChipSelector> (state, fg::id::modMode, juce::StringArray { "SHAPES", "VELOCITY", "ENVELOPE", "SMOOTH" });
    modOutChips->setBounds (780, 82, 377, 24);
    addAndMakeVisible (*modOutChips);
    controlIds.push_back (fg::id::modMode);

    // 1.4.0: keyboard entry
    entryButton.getProperties().set ("fontSize", 10.5);
    entryButton.setClickingTogglesState (true);
    entryButton.setBounds (556, 82, 118, 24);
    entryButton.onClick = [this] { proc.setEntry (entryButton.getToggleState()); stepEditor->refresh(); };
    addAndMakeVisible (entryButton);

    // The nine Branch / Path / Mutate knobs: three shown at a time
    auto branchCount = [this] { return juce::jlimit (0, 7, roundedInt (floatParam (fg::id::branch) * 7.0f)); };
    auto percent = [] (double v) { return juce::String (roundedInt ((float) (v * 100.0))); };

    auto add = [this] (const char* id, const juce::String& title, std::function<juce::String (double)> readout,
                       std::function<juce::String()> note, int slot)
    {
        auto card = std::make_unique<KnobCard> (state, id, title, std::move (readout), std::move (note));
        card->setBounds ((int) kKnobX[slot] - KnobCard::kWidth / 2, (int) kKnobY - 34, KnobCard::kWidth, KnobCard::kHeight);
        addChildComponent (*card);
        controlIds.push_back (id);
        knobCards.push_back (std::move (card));
    };

    // Default mode
    add (fg::id::branch, "BRANCH",
         [] (double v) { const int n = juce::jlimit (0, 7, roundedInt ((float) v * 7.0f)); return juce::String (n) + (n == 1 ? " branch" : " branches"); },
         [] { return juce::String ("0 ... 7 BRANCHES"); }, 0);
    add (fg::id::path, "PATH",
         [branchCount] (double v)
         {
             const int n = branchCount(), paths = 1 << n;
             return "path " + juce::String (roundedInt ((float) v * (float) (paths - 1)) + 1) + " / " + juce::String (paths);
         },
         [branchCount]
         {
             const int n = branchCount();
             if (n == 0) return juce::String ("NO BRANCHES YET");
             if (n > 3) return "2 ^ " + juce::String (n) + " = " + juce::String (1 << n) + " ROUTES";
             juce::String s;
             for (int i = 0; i < n; ++i) s << (i > 0 ? " x 2" : "2");
             return s + " ROUTES";
         }, 1);
    add (fg::id::mutate, "MUTATE",
         [] (double v)
         {
             return v < 0.5 ? "note " + juce::String (roundedInt ((float) (v / 0.5 * 100.0))) + " %"
                            : "note+gate " + juce::String (roundedInt ((float) ((v - 0.5) / 0.5 * 100.0))) + " %";
         },
         [] { return juce::String ("NOTE  |  + GATE"); }, 2);

    // Micro Mutate mode: the probability of changing each aspect of the steps for good
    add (fg::id::microRatchet, "MICRO RATCHET",
         [percent] (double v) { return v <= 0.0 ? juce::String ("off") : "ratchet " + percent (v) + " %"; },
         [] { return juce::String ("CHANGES RATCHETS"); }, 0);
    add (fg::id::microSlew, "MICRO SLEW",
         [percent] (double v) { return v <= 0.0 ? juce::String ("off") : "slew " + percent (v) + " %"; },
         [] { return juce::String ("CHANGES SLEW"); }, 1);
    add (fg::id::microMod, "MICRO MOD",
         [percent] (double v) { return v <= 0.0 ? juce::String ("off") : "mod " + percent (v) + " %"; },
         [] { return juce::String ("CHANGES MOD"); }, 2);

    // Performance mode: temporary effects; zone 1 is random, zone 2 is fixed
    add (fg::id::perfRatchet, "RATCHET FX",
         [] (double v)
         {
             if (v <= 0.0)                return juce::String ("off");
             if (! fg::perfInZone2 (v))   return "random " + juce::String (roundedInt ((float) (fg::perfChance (v) * 100.0))) + " % (x2-x6)";
             return "fixed x" + juce::String (fg::kRatchetAmounts[fg::perfFixedRatchet (v)]) + " on every step";
         },
         [] { return juce::String ("RANDOM | FIXED"); }, 0);
    add (fg::id::perfSlew, "SLEW FX",
         [] (double v)
         {
             if (v <= 0.0)                return juce::String ("off");
             if (! fg::perfInZone2 (v))   return "random " + juce::String (roundedInt ((float) (fg::perfChance (v) * 100.0))) + " %";
             return "fixed " + juce::String (fg::perfFixedSlew (v)) + " % on every step";
         },
         [] { return juce::String ("RANDOM | FIXED"); }, 1);
    add (fg::id::perfMutate, "MUTATE FX",
         [] (double v)
         {
             if (v <= 0.0)                return juce::String ("off");
             if (! fg::perfInZone2 (v))   return "mutate " + juce::String (roundedInt ((float) (fg::perfChance (v) * 100.0))) + " %";
             const auto pct = juce::String (roundedInt ((float) (fg::perfOrnamentChance (v) * 100.0))) + " %";
             if (v <= fg::kPerfTwoNoteTop)  return "ornaments " + pct + ", 2-note";
             if (v <= fg::kPerfFourNoteTop) return "ornaments " + pct + ", +4-note";
             return "ornaments " + pct + ", +trills";
         },
         [] { return juce::String ("MUTATE | ORNAMENTS"); }, 2);

    knobModeChips = std::make_unique<ChipSelector> (state, fg::id::knobMode, juce::StringArray { "DEFAULT", "MICRO MUTATE", "PERFORMANCE" });
    knobModeChips->setBounds (140, 517, 420, 22);
    addAndMakeVisible (*knobModeChips);
    controlIds.push_back (fg::id::knobMode);

    // Reseed
    addMomentary (fg::id::reseedAll, "RESEED ALL", 11.0f, { 640, 444, 135, 36 }, true);
    reseedScopeChips = std::make_unique<ChipSelector> (state, fg::id::reseedScope, juce::StringArray { "PAGE", "ALL 64" });
    reseedScopeChips->setBounds (942, 452, 216, 22);
    addAndMakeVisible (*reseedScopeChips);
    controlIds.push_back (fg::id::reseedScope);
    {
        struct Kind { const char* id; const char* label; int w; };
        const Kind kinds[6] = { { fg::id::reseedBranches, "BRANCHES", 88 }, { fg::id::reseedNote, "NOTE", 56 }, { fg::id::reseedGate, "GATE", 56 },
                                { fg::id::reseedSlew, "SLEW", 56 }, { fg::id::reseedRatchet, "RATCHET", 80 }, { fg::id::reseedMod, "MOD", 52 } };
        int x = 730;
        for (const auto& k : kinds) { addMomentary (k.id, k.label, 11.0f, { x, 487, k.w, 22 }); x += k.w + 6; }
    }
    // 1.3.0: the two one-click buttons (they follow the same PAGE / ALL 64 choice)
    addMomentary (fg::id::gatesFull,      "ALL GATES 100%", 10.5f, { 730, 517, 152, 22 });
    addMomentary (fg::id::ratchetsClear,  "CLEAR RATCHETS", 10.5f, { 890, 517, 150, 22 });

    // TIME: Length, Order (with its slot), Rate, Ratio
    lengthDown.getProperties().set ("fontSize", 12.0);
    lengthUp.getProperties().set ("fontSize", 12.0);
    lengthDown.getProperties().set ("bare", true);
    lengthUp.getProperties().set ("bare", true);
    lengthDown.onClick = [this] { stepLength (-1); };
    lengthUp.onClick   = [this] { stepLength (+1); };
    lengthDown.setBounds (41, 607, 27, 22);
    lengthUp.setBounds (104, 607, 27, 22);
    addAndMakeVisible (lengthDown);
    addAndMakeVisible (lengthUp);
    controlIds.push_back (fg::id::length);

    addMenu (fg::id::order,    { 142, 606, 156, 24 });
    addMenu (fg::id::stepRate, { 414, 606, 80, 24 });
    addMenu (fg::id::ratio,    { 504, 606, 64, 24 });

    repeatEnds.getProperties().set ("fontSize", 10.5);
    repeatEnds.setClickingTogglesState (true);
    repeatEnds.setBounds (306, 606, 94, 24);
    repeatEndsAttachment = std::make_unique<ButtonAttachment> (state, fg::id::pendRepeat, repeatEnds);
    addAndMakeVisible (repeatEnds);
    controlIds.push_back (fg::id::pendRepeat);

    chanceButton.getProperties().set ("fontSize", 10.5);
    chanceButton.setBounds (306, 606, 94, 24);
    chanceButton.onClick = [this] { openChance (! chancePanel->isVisible()); };
    addChildComponent (chanceButton);

    // PITCH: Scale, Key, Root, Transpose
    addMenu (fg::id::scale, { 652, 606, 208, 24 });
    addMenu (fg::id::key,   { 870, 606, 54, 24 });
    rootDial.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    rootDial.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    rootDial.setRotaryParameters (1.25f * kPi, 2.75f * kPi, true);
    rootDial.onValueChange = [this] { repaint (kRootText); };
    rootDial.setBounds (932, 600, 42, 42);
    rootAttachment = std::make_unique<SliderAttachment> (state, fg::id::root, rootDial);
    addAndMakeVisible (rootDial);
    controlIds.push_back (fg::id::root);
    addMomentary (fg::id::transposeDown, "DOWN", 11.0f, { 1046, 606, 52, 24 });
    addMomentary (fg::id::transposeUp,   "UP",   11.0f, { 1104, 606, 52, 24 });

    // PATTERN
    addMenu (fg::id::patternSlot, { 40, 692, 98, 24 });
    addMomentary (fg::id::patternLoad,  "LOAD",  11.0f, { 150, 692, 62, 24 });
    addMomentary (fg::id::patternSave,  "SAVE",  11.0f, { 220, 692, 62, 24 });
    addMomentary (fg::id::patternShare, "SHARE", 11.0f, { 290, 692, 62, 24 });
    addMomentary (fg::id::patternGrab,  "GRAB",  11.0f, { 360, 692, 62, 24 });

    // EDIT
    addMomentary (fg::id::rotateLeft,    "LEFT",   11.0f, { 652, 692, 52, 24 });
    addMomentary (fg::id::rotateRight,   "RIGHT",  11.0f, { 710, 692, 56, 24 });
    addMomentary (fg::id::resizeShrink,  "SHRINK", 11.0f, { 812, 692, 64, 24 });
    addMomentary (fg::id::resizeExpand,  "EXPAND", 11.0f, { 882, 692, 66, 24 });
    addMomentary (fg::id::reset,         "TO 1",   11.0f, { 994, 692, 52, 24 });
    addMomentary (fg::id::unmutate,      "UNDO",   11.0f, { 1086, 692, 70, 24 });

    // The Chance mix pop-over (on top of everything; hidden until CHANCE... is pressed)
    chancePanel = std::make_unique<ChanceMixPanel> (state);
    chancePanel->setBounds (330, 420 - ChanceMixPanel::kTop, ChanceMixPanel::kWidth, ChanceMixPanel::kHeight);
    chancePanel->onDone = [this] { openChance (false); };
    addChildComponent (*chancePanel);
    for (const auto& id : chancePanel->controlledParameterIds())
        controlIds.push_back (id);

    // The settings page pop-over (hidden until SETTINGS... is pressed)
    settingsPanel = std::make_unique<SettingsPanel> (state);
    settingsPanel->setBounds ((kWidth - SettingsPanel::kWidth) / 2, 118 - SettingsPanel::kTop, SettingsPanel::kWidth, SettingsPanel::kHeight);
    settingsPanel->onDone = [this] { openSettings (false); };
    addChildComponent (*settingsPanel);
    for (const auto& id : settingsPanel->controlledParameterIds())
        controlIds.push_back (id);

    const auto view = proc.getPlayerView();
    lastStepCount = view.stepCount;
    lastNoteCount = view.noteCount;
    syncState();
    startTimerHz (30);
}

FractalGardenStyledPanel::~FractalGardenStyledPanel()
{
    stopTimer();
    proc.setEntry (false);              // closing the window ends keyboard entry, so playing never overwrites steps unseen
}

int FractalGardenStyledPanel::intParam (const char* id) const    { return roundedInt (state.getRawParameterValue (id)->load()); }
float FractalGardenStyledPanel::floatParam (const char* id) const { return state.getRawParameterValue (id)->load(); }

void FractalGardenStyledPanel::addMomentary (const char* id, const juce::String& label, float fontSize, juce::Rectangle<int> bounds, bool round)
{
    auto m = std::make_unique<MomentaryButton>();
    m->button.setButtonText (label);
    m->button.getProperties().set ("fontSize", (double) fontSize);
    if (round)
        m->button.getProperties().set ("round", true);
    m->button.setClickingTogglesState (true);
    m->button.setBounds (bounds);
    auto* raw = m.get();
    m->button.onClick = [raw] { raw->glow = 10; raw->button.getProperties().set ("glow", true); raw->button.repaint(); };
    m->attachment = std::make_unique<ButtonAttachment> (state, id, m->button);
    addAndMakeVisible (m->button);
    controlIds.push_back (id);
    momentary.push_back (std::move (m));
}

void FractalGardenStyledPanel::addMenu (const char* id, juce::Rectangle<int> bounds)
{
    const auto* spec = fg::findParam (id);
    jassert (spec != nullptr && spec->kind == fg::Kind::Choice);
    auto m = std::make_unique<Menu>();
    juce::StringArray items;
    for (int i = 0; i < spec->numChoices; ++i)
        items.add (spec->choices[i]);
    m->box.addItemList (items, 1);
    m->box.setBounds (bounds);
    m->attachment = std::make_unique<ComboBoxAttachment> (state, id, m->box);
    addAndMakeVisible (m->box);
    controlIds.push_back (id);
    menus.push_back (std::move (m));
}

void FractalGardenStyledPanel::stepLength (int delta)
{
    if (auto* p = state.getParameter (fg::id::length))
    {
        const int now = roundedInt (p->convertFrom0to1 (p->getValue()));
        const int next = juce::jlimit (1, fg::kNumSteps, now + delta);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
        p->endChangeGesture();
    }
}

void FractalGardenStyledPanel::openChance (bool open)
{
    chancePanel->setVisible (open);
    if (open)
        chancePanel->toFront (false);
    chanceButton.setToggleState (open, juce::dontSendNotification);
    repaint();
}

void FractalGardenStyledPanel::openSettings (bool open)
{
    settingsPanel->setVisible (open);
    if (open)
        settingsPanel->toFront (false);
    settingsButton.setToggleState (open, juce::dontSendNotification);
    repaint();
}

juce::String FractalGardenStyledPanel::rootText() const
{
    const int v = intParam (fg::id::root);
    return (v >= 0 ? "+" : "-") + juce::String (std::abs (v)) + (std::abs (v) == 1 ? " step" : " steps");
}

juce::String FractalGardenStyledPanel::headerLine1() const
{
    if (previewHeader)
        return previewLine1;
    const auto h = proc.getHostSnapshot();
    if (! h.known)
        return "LOGIC: NO TRANSPORT YET";
    return juce::String (h.playing ? "LOGIC PLAYING" : "LOGIC STOPPED") + (h.tempoKnown ? " " + juce::String (h.bpm, 1) + " BPM" : juce::String());
}

juce::String FractalGardenStyledPanel::headerLine2() const
{
    if (previewHeader)
        return previewLine2;
    const auto view = proc.getPlayerView();
    const juce::String where = view.running && view.section > 0 ? "BRANCH " + juce::String (view.section) : juce::String ("TRUNK");
    return "STEP " + (view.running && view.step >= 0 ? juce::String (view.step + 1) : juce::String ("-")) + "/" + juce::String (intParam (fg::id::length))
           + " PAGE " + juce::String (proc.getEditorPage() + 1) + " " + where;
}

juce::String FractalGardenStyledPanel::headerCaption() const
{
    const auto h = proc.getHostSnapshot();
    juce::String position = "BAR -";
    if (h.ppqKnown)
    {
        const double barLength = 4.0 * (double) juce::jmax (1, h.sigNum) / (double) juce::jmax (1, h.sigDen);     // in quarter notes
        const double beatLength = 4.0 / (double) juce::jmax (1, h.sigDen);
        const double bars = std::floor (h.ppq / barLength);
        const int beat = (int) std::floor ((h.ppq - bars * barLength) / beatLength + 1e-9) + 1;
        position = "BAR " + juce::String ((int) bars + 1) + " BEAT " + juce::String (juce::jmin (beat, juce::jmax (1, h.sigNum)));
    }
    return position;
}

void FractalGardenStyledPanel::setPreviewHeader (const juce::String& l1, const juce::String& l2, bool lit)
{
    previewHeader = true; previewLine1 = l1; previewLine2 = l2; previewLights = lit; repaint();
}

void FractalGardenStyledPanel::clearPreviewHeader()
{
    previewHeader = false; previewLights = false; repaint();
}

void FractalGardenStyledPanel::syncState()
{
    // Knob Mode: three of the nine knob cards are shown
    const int mode = juce::jlimit (0, 2, intParam (fg::id::knobMode));
    for (std::size_t i = 0; i < knobCards.size(); ++i)
        knobCards[i]->setVisible ((int) i / 3 == mode);
    if (mode != shownMode)
        shownMode = mode;

    // The slot next to Order: REPEAT ENDS for Pendulum, CHANCE... for Chance mix, greyed for the other orders
    const int order = intParam (fg::id::order);
    const bool chance = order == fg::kOrderChanceMix;
    repeatEnds.setVisible (! chance);
    repeatEnds.setEnabled (order == fg::kOrderPendulum);
    chanceButton.setVisible (chance);
    if (! chance && chancePanel->isVisible())
        openChance (false);
}

std::vector<juce::Rectangle<int>> FractalGardenStyledPanel::liveAreas() const
{
    std::vector<juce::Rectangle<int>> a { kHeaderLeft, kHeaderLamps, kTreeArea, kSlotText, kLengthText, kRootText, kSharedText };
    for (auto r : stepEditor->playheadAreas (stepEditor->getPlayhead()))
        a.push_back (r);
    return a;
}

void FractalGardenStyledPanel::repaintLive()
{
    for (auto r : liveAreas())
        repaint (r);
}

void FractalGardenStyledPanel::timerCallback()
{
    // The glow of the momentary buttons (they pop back at once; the glow shows that they were pressed)
    for (auto& m : momentary)
        if (m->glow > 0 && --m->glow == 0)
        {
            m->button.getProperties().set ("glow", false);
            m->button.repaint();
        }

    syncState();
    entryButton.setToggleState (proc.entryOn(), juce::dontSendNotification);
    presetMenu.setSelectedId (proc.getPresetIndex() + 1, juce::dontSendNotification);
    stepEditor->refresh();
    updateHeaderLights();

    // The live parts the panel paints itself depend on these
    const auto h = proc.getHostSnapshot();
    int sig = 17;
    auto mixIn = [&sig] (int v) { sig = sig * 31 + v; };
    mixIn (intParam (fg::id::length));
    mixIn (intParam (fg::id::root));
    mixIn (juce::jlimit (0, 7, roundedInt (floatParam (fg::id::branch) * 7.0f)));
    {
        const auto bv = proc.getBranchView();
        mixIn (bv.path); mixIn ((int) bv.seed);            // the TREE letters depend on the path and the seed
    }
    mixIn (h.known ? 1 : 0); mixIn (h.playing ? 1 : 0); mixIn (h.tempoKnown ? 1 : 0); mixIn (roundedInt ((float) h.bpm * 10.0f));
    mixIn (proc.getEditorPage());
    mixIn (chancePanel->isVisible() ? 1 : 0);
    mixIn (settingsPanel->isVisible() ? 1 : 0);
    mixIn (proc.getPatternRevision());
    mixIn (proc.getPatternSlot());
    mixIn ((int) proc.getSharedText().hashCode());
    if (sig != lastSignature)
    {
        lastSignature = sig;
        repaintLive();
        for (auto& c : knobCards)
            c->repaint();                      // the Path read-out depends on the Branch knob
    }
}

void FractalGardenStyledPanel::updateHeaderLights()
{
    // The window looks at the sequencer about 30 times a second, so a lamp is lit for a few looks after each step or note.
    const auto view = proc.getPlayerView();
    if (stepLampTicks > 0) --stepLampTicks;
    if (gateLampTicks > 0) --gateLampTicks;
    if (view.stepCount != lastStepCount) { lastStepCount = view.stepCount; stepLampTicks = 3; }
    if (view.noteCount != lastNoteCount) { lastNoteCount = view.noteCount; gateLampTicks = 3; }
    const bool newStepLit = view.running && stepLampTicks > 0;
    const bool newGateLit = view.running && (view.gate || gateLampTicks > 0);

    stepEditor->setPlayhead (view.running && view.section <= 0 ? view.step : -1);       // the step editor shows the trunk; the TREE shows the branches
    const int playingSection = view.running ? view.section : -1;
    if (playingSection != liveTreeSection)
    {
        liveTreeSection = playingSection;
        repaint (kTreeArea);
    }

    const auto line1 = headerLine1(), line2 = headerLine2(), caption = headerCaption();
    if (newStepLit != stepLit || newGateLit != gateLit)
    {
        stepLit = newStepLit; gateLit = newGateLit;
        repaint (kHeaderLamps);
    }
    if (line1 != lastLine1 || line2 != lastLine2 || caption != lastCaption)
    {
        lastLine1 = line1; lastLine2 = line2; lastCaption = caption;
        repaint (kHeaderLeft);
    }
}

//==============================================================================
float FractalGardenStyledPanel::titleWidthNow() const
{
    return widthOf ("FRACTAL-GARDEN", titleFont());
}

// The fixed artwork: everything that never changes while the plugin runs (the version text is fixed for a build).
void FractalGardenStyledPanel::paintBackdropFor (juce::Graphics& g) const
{
    g.fillAll (panel());

    // Title between two ornament lines
    {
        const auto f = titleFont();
        g.setColour (goldText());
        g.setFont (f);
        g.drawText ("FRACTAL-GARDEN", juce::Rectangle<float> (600.0f - 350.0f, titleBaseline - f.getAscent(), 700.0f, f.getHeight()),
                    juce::Justification::centred, false);
    }
    g.setColour (gold());
    g.fillRect (330.0f, 29.6f, ornamentLeftEnd - 330.0f, 0.8f);
    g.fillRect (ornamentRightStart, 29.6f, 870.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (328.2f, 28.2f, 3.6f, 3.6f);
    g.fillEllipse (868.2f, 28.2f, 3.6f, 3.6f);

    textAt (g, "STEP", 1038.0f, 26.0f, text(), 11.0f, juce::Justification::centredRight, false, 1.3f);
    textAt (g, "GATE", 1038.0f, 46.0f, soft(), 11.0f, juce::Justification::centredRight, false, 1.3f);

    // Section frames, each with its title set into the top line
    drawFrame (g, 20.5f, 66.5f, 1159.0f, 272.0f, "STEPS");
    drawFrame (g, 20.5f, 356.5f, 580.0f, 196.0f, "GROW & MUTATE");
    drawFrame (g, 630.5f, 356.5f, 549.0f, 66.0f, juce::String ("TREE  ") + utf8 ("\xc2\xb7") + "  PLAY ORDER");
    drawFrame (g, 630.5f, 432.5f, 549.0f, 120.0f, "RESEED");
    drawFrame (g, 20.5f, 570.5f, 580.0f, 76.0f, "TIME");
    drawFrame (g, 630.5f, 570.5f, 549.0f, 76.0f, "PITCH");
    drawFrame (g, 20.5f, 656.5f, 580.0f, 76.0f, "PATTERN");
    drawFrame (g, 630.5f, 656.5f, 549.0f, 76.0f, "EDIT");

    auto label = [&] (float x, float y, const char* s) { textAt (g, s, x, y, goldText(), 11.0f, juce::Justification::centredLeft, false, 1.5f); };
    label (40.0f, 531.0f, "KNOB MODE");
    label (886.0f, 466.0f, "SCOPE");
    label (652.0f, 501.0f, "ONE KIND");
    label (652.0f, 531.0f, "SET");
    label (40.0f, 598.0f, "LENGTH");
    label (142.0f, 598.0f, "ORDER");
    label (414.0f, 598.0f, "RATE");
    label (504.0f, 598.0f, "RATIO");
    label (652.0f, 598.0f, "SCALE");
    label (870.0f, 598.0f, "KEY");
    label (934.0f, 598.0f, "ROOT");
    label (1046.0f, 598.0f, "TRANSPOSE");
    label (40.0f, 684.0f, "SLOT");
    label (652.0f, 684.0f, "ROTATE");
    label (812.0f, 684.0f, "RESIZE");
    label (994.0f, 684.0f, "RESET");
    label (1086.0f, 684.0f, "UNMUTATE");

    // The LENGTH box: its outline and the two dividers (the number and the < > sit on top of it)
    g.setColour (gold());
    g.drawRoundedRectangle (40.5f, 606.5f, 91.0f, 23.0f, 11.5f, 0.7f);
    g.fillRect (67.65f, 607.0f, 0.7f, 23.0f);
    g.fillRect (103.65f, 607.0f, 0.7f, 23.0f);

    // The TREE's connecting lines (each branch is made from the one before it); the cells sit on top
    g.setColour (gold());
    {
        float px = 716.0f;
        for (int i = 0; i < 7; ++i)
        {
            const float x = 730.0f + (float) i * 62.0f;
            g.fillRect (px, 396.0f - 0.45f, x - px, 0.9f);
            px = x + 50.0f;
        }
    }

    // The footer
    textAt (g, "FRACTAL-GARDEN V" + versionText.toUpperCase() + "  " + utf8 ("\xc2\xb7") + "  AN ORIGINAL MIDI EFFECT INSPIRED BY THE FEEL OF A FRACTAL SEQUENCER  "
                + utf8 ("\xc2\xb7") + "  NOT AFFILIATED WITH QU-BIT ELECTRONIX", 26.0f, 772.0f, muted(), 10.0f, juce::Justification::centredLeft, false, 1.2f);

    // Flow lines (drawn last, so the hop sits on top): only where one part really works on another
    auto stroke = [&] (const juce::Path& p) { g.setColour (gold()); g.strokePath (p, juce::PathStrokeType (0.9f, juce::PathStrokeType::curved)); };
    for (float x : kKnobX)              // the three knobs work on the steps
    {
        juce::Path p;
        p.startNewSubPath (x, kKnobY - 31.0f);
        p.lineTo (x, 338.5f);
        stroke (p);
        drawNode (g, x, 356.5f);
        drawNode (g, x, 338.5f);
    }
    {                                   // TIME and PITCH feed the steps: two upright runs in the gap between the left and right sections
        juce::Path p;
        p.startNewSubPath (600.5f, 608.0f); p.lineTo (612.0f, 608.0f); p.lineTo (612.0f, 338.5f);
        stroke (p);
        drawNode (g, 600.5f, 608.0f); drawNode (g, 612.0f, 338.5f);
        juce::Path q;
        q.startNewSubPath (630.5f, 620.0f); q.lineTo (619.0f, 620.0f); q.lineTo (619.0f, 338.5f);
        stroke (q);
        drawNode (g, 630.5f, 620.0f); drawNode (g, 619.0f, 338.5f);
    }
    {                                   // GROW & MUTATE -> TREE, hopping over the two runs
        juce::Path p;
        p.startNewSubPath (600.5f, 389.0f); p.lineTo (604.0f, 389.0f);
        p.quadraticTo (615.5f, 377.0f, 627.0f, 389.0f);
        p.lineTo (630.5f, 389.0f);
        stroke (p);
        drawNode (g, 600.5f, 389.0f); drawNode (g, 630.5f, 389.0f);
    }
}

void FractalGardenStyledPanel::paint (juce::Graphics& g)
{
    g.fillAll (panel());          // (the backdrop is a child and draws the artwork on top of this)
}

// The live parts. They are drawn over the controls, so a pop-over that is open is left alone.
void FractalGardenStyledPanel::paintOverChildren (juce::Graphics& g)
{
    if (chancePanel->isVisible())   g.excludeClipRegion (chancePanel->getBounds());
    if (settingsPanel->isVisible()) g.excludeClipRegion (settingsPanel->getBounds());

    // Header: the three lines on the left, the two lamps on the right
    textAt (g, headerLine1(), 26.0f, 19.0f, text(), 11.0f, juce::Justification::centredLeft, false, 1.5f);
    textAt (g, headerLine2(), 26.0f, 35.0f, lampText(), 11.0f, juce::Justification::centredLeft, false, 1.5f);
    textAt (g, headerCaption(), 26.0f, 51.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 1.5f);
    drawLamp (g, 1050.0f, 22.0f, stepLampLit(), 3.2f);
    drawLamp (g, 1050.0f, 42.0f, gateLampLit(), 3.2f);

    // Tree: the play order of the trunk and the branches, with a letter for what each branch did on the current path
    {
        const int nb = juce::jlimit (0, 7, roundedInt (floatParam (fg::id::branch) * 7.0f));
        const auto bv = proc.getBranchView();
        const int playing0 = previewTreePlay >= 0 ? previewTreePlay : liveTreeSection;          // 0 = trunk, 1.. = branch, -1 = nothing playing
        auto cell = [&] (float x, bool active, bool playing, const juce::String& label, float w)
        {
            const auto r = juce::Rectangle<float> (x + 0.5f, 382.5f, w - 1.0f, 27.0f);
            g.setColour (panel());
            g.fillRoundedRectangle (r, 6.0f);
            if (playing)
            {
                g.setColour (lampFill());
                g.fillRoundedRectangle (r, 6.0f);
            }
            g.setColour ((playing ? lamp() : gold()).withAlpha (active ? 1.0f : 0.35f));
            g.drawRoundedRectangle (r, 6.0f, playing ? 1.1f : 0.8f);
            textAt (g, label, x + w * 0.5f, 400.5f, active ? text() : faint(), active && label.length() > 1 ? 11.0f : 12.0f,
                    juce::Justification::centred, active && label.length() == 1, label.length() > 1 ? 1.3f : 0.0f);
        };
        cell (652.0f, true, playing0 == 0, "TRUNK", 64.0f);
        for (int i = 0; i < 7; ++i)
        {
            const bool active = i < nb;
            cell (730.0f + (float) i * 62.0f, active, active && playing0 == i + 1,
                  active ? juce::String::charToString ((juce::juce_wchar) fg::kBranchLetters[fg::branchKindFor (i + 1, bv.path, bv.count, bv.seed)]) : juce::String ("-"), 50.0f);
        }
    }

    // The LENGTH number and the ROOT read-out
    textAt (g, juce::String (intParam (fg::id::length)), 86.0f, 623.0f, text(), 14.0f, juce::Justification::centred, true);
    textAt (g, rootText(), 978.0f, 622.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 1.0f);

    // The pattern slot's state
    {
        const int slot = proc.getPatternSlot();
        const auto info = proc.getPatternInfo (slot);
        textAt (g, info.used ? "SLOT " + juce::String (slot + 1) + ": " + juce::String (info.length) + " STEPS" : "SLOT " + juce::String (slot + 1) + ": EMPTY",
                580.0f, 684.0f, info.used ? text() : muted(), 11.0f, juce::Justification::centredRight, false, 1.2f);
    }

    // The shared pattern file (SHARE / GRAB): its state, or why the last SHARE / GRAB did not work
    textAt (g, proc.getSharedText(), 1174.0f, 789.0f, muted(), 10.0f, juce::Justification::centredRight, false, 1.2f);
}

void FractalGardenStyledPanel::resized() {}
