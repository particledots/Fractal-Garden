#include "PanelLookAndFeel.h"
#include <FgFontData.h>

#include <cmath>

namespace
{
    juce::Typeface::Ptr load (const void* data, int size)
    {
        return juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
    }

    // Made once, the first time a font is asked for.
    struct Faces
    {
        juce::Typeface::Ptr regular = load (FgFontData::SpaceGroteskRegular_ttf, FgFontData::SpaceGroteskRegular_ttfSize);
        juce::Typeface::Ptr medium  = load (FgFontData::SpaceGroteskMedium_ttf,  FgFontData::SpaceGroteskMedium_ttfSize);
        juce::Typeface::Ptr title   = load (FgFontData::MarcellusRegular_ttf,    FgFontData::MarcellusRegular_ttfSize);
    };

    Faces& faces()
    {
        static Faces f;
        return f;
    }

    juce::Font make (juce::Typeface::Ptr face, float size, float spacing)
    {
        // If a font could not be read for any reason, fall back to the system font rather than draw nothing.
        juce::FontOptions o = face != nullptr ? juce::FontOptions (face) : juce::FontOptions();
        juce::Font f (o.withPointHeight (size));
        if (spacing > 0.0f)
            f = f.withExtraKerningFactor (spacing / f.getHeight());
        return f;
    }
}

namespace FgStyle
{
    juce::Font font (float size, bool medium, float spacing)
    {
        return make (medium ? faces().medium : faces().regular, size, spacing);
    }

    juce::Font titleFont()
    {
        return make (faces().title, titleSize, titleSpacing);
    }

    float widthOf (const juce::String& s, const juce::Font& f)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, s, 0.0f, 0.0f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }

    float textWidth (const juce::String& s, float size, bool medium, float spacing)
    {
        return widthOf (s, font (size, medium, spacing));
    }

    void textAt (juce::Graphics& g, const juce::String& s, float x, float y, juce::Colour c, float size,
                 juce::Justification just, bool medium, float spacing)
    {
        const auto f = font (size, medium, spacing);
        g.setColour (c);
        g.setFont (f);
        const float asc = f.getAscent(), h = f.getHeight(), w = 1100.0f;
        juce::Rectangle<float> r;
        if (just == juce::Justification::centredLeft)       r = { x, y - asc, w, h };
        else if (just == juce::Justification::centredRight) r = { x - w, y - asc, w, h };
        else                                                 r = { x - w * 0.5f, y - asc, w, h };
        g.drawText (s, r, just, false);
    }

    void drawLamp (juce::Graphics& g, float cx, float cy, bool lit, float r)
    {
        if (lit)
        {
            g.setColour (lamp().withAlpha (0.22f));
            g.fillEllipse (cx - r * 2.2f, cy - r * 2.2f, r * 4.4f, r * 4.4f);
            g.setColour (lamp());
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
        else
        {
            g.setColour (muted());
            g.drawEllipse (cx - r + 0.3f, cy - r + 0.3f, r * 2.0f - 0.6f, r * 2.0f - 0.6f, 0.9f);
        }
    }

    void drawFrame (juce::Graphics& g, float x, float y, float w, float h, const juce::String& title)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (x, y, w, h, 10.0f, 0.9f);
        const float wd = textWidth (title, 11.0f, false, 2.0f);
        g.setColour (panel());
        g.fillRect (x + 12.0f, y - 5.0f, wd + 12.0f, 10.0f);
        textAt (g, title, x + 18.0f, y + 4.0f, goldText(), 11.0f, juce::Justification::centredLeft, false, 2.0f);
    }

    void drawNode (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    void drawKnob (juce::Graphics& g, float cx, float cy, float pos, float u, bool hot)
    {
        const float ring = 31.0f * u;
        const float a0 = juce::degreesToRadians (-135.0f), a1 = juce::degreesToRadians (135.0f);
        const float a = a0 + pos * (a1 - a0);

        juce::Path arc;
        arc.addCentredArc (cx, cy, ring, ring, 0.0f, a0, a1, true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f * u));
        const float d = ring * 0.70710678f;
        g.fillEllipse (cx - d - 1.8f * u, cy + d - 1.8f * u, 3.6f * u, 3.6f * u);
        g.fillEllipse (cx + d - 1.8f * u, cy + d - 1.8f * u, 3.6f * u, 3.6f * u);

        auto disc = [&] (float radius, juce::Colour fill, juce::Colour line, float lw)
        {
            g.setColour (fill);
            g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
            g.setColour (line);
            g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, lw);
        };
        disc (22.0f * u, skirt(), hot ? gold() : skirtLine(), 1.2f * u);
        disc (16.0f * u, cap(), capLine(), 0.8f * u);

        const float sx = std::sin (a), sy = -std::cos (a);
        juce::Path p;
        p.startNewSubPath (cx + 5.0f * u * sx, cy + 5.0f * u * sy);
        p.lineTo (cx + 15.0f * u * sx, cy + 15.0f * u * sy);
        g.setColour (pointer());
        g.strokePath (p, juce::PathStrokeType (2.0f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawPill (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::StringArray& labels, int selected, int dimFrom,
                   const std::vector<float>& cells, float size, float spacing)
    {
        const auto r = bounds.reduced (0.5f);
        g.setColour (gold());
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.7f);
        const int n = labels.size();
        std::vector<float> widths;
        for (int i = 0; i < n; ++i)
            widths.push_back (i < (int) cells.size() ? cells[(std::size_t) i] * (bounds.getWidth() / std::max (1.0f, [&] { float t = 0; for (float c : cells) t += c; return t; }()))
                                                       : bounds.getWidth() / (float) n);
        float x = bounds.getX();
        const auto f = font (size, false, spacing);
        for (int i = 0; i < n; ++i)
        {
            const float cw = widths[(std::size_t) i];
            if (i > 0)
            {
                g.setColour (gold());
                g.fillRect (x - 0.35f, r.getY() + 0.5f, 0.7f, r.getHeight() - 1.0f);
            }
            const bool on = i == selected;
            const bool dim = dimFrom >= 0 && i >= dimFrom;
            const float cx = x + cw * 0.5f, cy = r.getCentreY();
            const float tw = widthOf (labels[i], f);
            textAt (g, labels[i], cx + (on ? 3.5f : 0.0f), cy + 4.0f, (on ? text() : muted()).withAlpha (dim ? dimAlpha : 1.0f), size,
                    juce::Justification::centred, false, spacing);
            if (on)
                drawLamp (g, cx + 3.5f - tw * 0.5f - 7.0f, cy, true, 2.2f);
            x += cw;
        }
    }
}

//==============================================================================
PanelLookAndFeel::PanelLookAndFeel()
{
    using namespace FgStyle;

    setColour (juce::ResizableWindow::backgroundColourId, panel());
    setColour (juce::PopupMenu::backgroundColourId, menu());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, lampFill());
    setColour (juce::PopupMenu::highlightedTextColourId, text());
    setColour (juce::PopupMenu::headerTextColourId, muted());
    setColour (juce::ComboBox::textColourId, text());
    setColour (juce::ComboBox::backgroundColourId, panel());
    setColour (juce::ComboBox::outlineColourId, gold());
    setColour (juce::ComboBox::arrowColourId, gold());
    setColour (juce::TextButton::textColourOffId, text());
    setColour (juce::TextButton::textColourOnId, text());
    setColour (juce::Label::textColourId, text());
}

void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                                         float startAngle, float endAngle, juce::Slider& slider)
{
    juce::ignoreUnused (startAngle, endAngle);
    const auto b = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float u = juce::jmin (b.getWidth(), b.getHeight()) / 66.0f;       // one panel unit
    const bool hot = slider.isMouseOverOrDragging() && slider.isEnabled();
    FgStyle::drawKnob (g, b.getCentreX(), b.getCentreY(), pos, u, hot);
}

void PanelLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                             bool isMouseOver, bool isButtonDown)
{
    using namespace FgStyle;

    const auto props = button.getProperties();
    const bool on = button.getToggleState() || (bool) props.getWithDefault ("glow", false);
    const float op = button.isEnabled() ? 1.0f : dimAlpha;
    const auto b = button.getLocalBounds().toFloat();

    if ((bool) props.getWithDefault ("option", false) || (bool) props.getWithDefault ("bare", false))
        return;

    if ((bool) props.getWithDefault ("round", false))
    {
        const float cx = b.getX() + 20.0f, cy = b.getCentreY(), R = 13.0f;
        if (on)
        {
            g.setColour (lamp().withAlpha (0.18f));
            g.fillEllipse (cx - 19.0f, cy - 19.0f, 38.0f, 38.0f);
            g.setColour (lampFill());
            g.fillEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f);
            g.setColour (lamp());
            g.drawEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f, 1.4f);
        }
        else
        {
            g.setColour (skirt());
            g.fillEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f);
            g.setColour (isMouseOver || isButtonDown ? goldText() : gold());
            g.drawEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f, 1.1f);
        }
        return;
    }

    const auto r = b.reduced (0.5f);
    if (on)
    {
        g.setColour (lampFill().withAlpha (op));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }
    else if (isMouseOver || isButtonDown)
    {
        g.setColour (gold().withAlpha (isButtonDown ? 0.22f : 0.12f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }
    g.setColour ((on ? lamp() : gold()).withAlpha (op));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, on ? 1.1f : 0.7f);
}

juce::Font PanelLookAndFeel::getTextButtonFont (juce::TextButton& b, int)
{
    const float size = b.getProperties().contains ("fontSize") ? (float) (double) b.getProperties()["fontSize"] : 11.0f;
    return FgStyle::font (size, false, (bool) b.getProperties().getWithDefault ("bare", false) ? 0.0f : 1.0f);
}

void PanelLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    using namespace FgStyle;

    const auto props = button.getProperties();
    const bool on = button.getToggleState() || (bool) props.getWithDefault ("glow", false);
    const float op = button.isEnabled() ? 1.0f : dimAlpha;
    const auto b = button.getLocalBounds().toFloat();
    const float size = props.contains ("fontSize") ? (float) (double) props["fontSize"] : 11.0f;

    if ((bool) props.getWithDefault ("round", false))
    {
        textAt (g, button.getButtonText(), b.getX() + 20.0f + 13.0f + 9.0f, b.getCentreY() + 4.0f, text().withAlpha (op), size,
                juce::Justification::centredLeft, false, 1.6f);
        return;
    }
    if ((bool) props.getWithDefault ("option", false))
    {
        drawLamp (g, b.getX() + 8.0f, b.getCentreY(), on, on ? 3.2f : 3.0f);
        textAt (g, button.getButtonText(), b.getX() + 17.0f, b.getCentreY() + 4.0f, (on ? text() : soft()).withAlpha (op), size,
                juce::Justification::centredLeft, false, 1.3f);
        return;
    }
    if ((bool) props.getWithDefault ("bare", false))
    {
        textAt (g, button.getButtonText(), b.getCentreX(), b.getCentreY() + 4.5f, text().withAlpha (op), size, juce::Justification::centred);
        return;
    }
    textAt (g, button.getButtonText(), b.getCentreX(), b.getCentreY() + 4.0f, text().withAlpha (op), size, juce::Justification::centred,
            false, 1.0f);
}

void PanelLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    using namespace FgStyle;

    const float op = box.isEnabled() ? 1.0f : dimAlpha;
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    if (box.isMouseOver())
    {
        g.setColour (gold().withAlpha (0.12f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    }
    g.setColour (gold().withAlpha (op));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 0.8f);
    juce::Path chevron;
    const float cx = (float) width - 13.0f, cy = (float) height * 0.5f;
    chevron.startNewSubPath (cx - 4.0f, cy - 2.5f);
    chevron.lineTo (cx, cy + 2.5f);
    chevron.lineTo (cx + 4.0f, cy - 2.5f);
    g.strokePath (chevron, juce::PathStrokeType (0.9f));
}

juce::Font PanelLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return FgStyle::font (11.0f, false, 1.0f);
}

void PanelLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBorderSize (juce::BorderSize<int> (0));
    label.setBounds (0, 0, box.getWidth() - 14, box.getHeight());
    label.setJustificationType (juce::Justification::centred);
    label.setFont (getComboBoxFont (box));
}

juce::Font PanelLookAndFeel::getPopupMenuFont()
{
    return FgStyle::font (13.0f, false, 0.6f);
}

void PanelLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (FgStyle::menu());
    g.setColour (FgStyle::gold());
    g.drawRect (0, 0, width, height, 1);
}
