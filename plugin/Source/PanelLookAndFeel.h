// The look of the styled panel (1.3.1, the "gold sections" look of Anamnesis 0.3.1): colours, fonts, and how knobs, buttons and menus
// are drawn. Appearance only; nothing here touches the controls or the step data.
//
// Black panel, gold hairline frames that group the controls into sections (the title sits in the top line), cream knob caps on black
// skirts inside a gold range arc, blue lamps as the only colour (blue = on / chosen), spaced capitals, and the title in Marcellus.
// Fonts are Space Grotesk and Marcellus (and IBM Plex Mono is still built in for the plain-slider window); all are embedded so it
// looks the same on every Mac. The drawing code is adapted from the Anamnesis plugin's Style.h / Controls.cpp.

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace FgStyle
{
    inline juce::Colour panel()     { return juce::Colour (0xFF0B0B0C); }
    inline juce::Colour gold()      { return juce::Colour (0xFFB08D57); }   // frames, lines, outlines
    inline juce::Colour goldText()  { return juce::Colour (0xFFD4B27A); }   // the title, section and row titles
    inline juce::Colour text()      { return juce::Colour (0xFFE8E1D0); }   // labels, chosen settings
    inline juce::Colour soft()      { return juce::Colour (0xFFB5AC98); }
    inline juce::Colour muted()     { return juce::Colour (0xFFA39886); }   // values, choices not chosen
    inline juce::Colour faint()     { return juce::Colour (0xFF5E574B); }
    inline juce::Colour lamp()      { return juce::Colour (0xFF4C9BFF); }   // lit lamps, the play head
    inline juce::Colour lampText()  { return juce::Colour (0xFF7DB6FF); }
    inline juce::Colour lampFill()  { return juce::Colour (0xFF1B3A66); }   // a lit button
    inline juce::Colour skirt()     { return juce::Colour (0xFF121212); }
    inline juce::Colour skirtLine() { return juce::Colour (0xFF2E2A22); }
    inline juce::Colour cap()       { return juce::Colour (0xFFE9E2D2); }
    inline juce::Colour capLine()   { return juce::Colour (0xFFBFB6A2); }
    inline juce::Colour pointer()   { return juce::Colour (0xFF161514); }
    inline juce::Colour menu()      { return juce::Colour (0xFF16161A); }   // pop-up menus

    inline constexpr float dimAlpha = 0.38f;        // a control that does nothing at the moment

    // The title, centred at x = 600 of the 1200-wide panel, must stay between these x positions at every zoom (inside the two gold
    // ornament lines; checked by the picture check program, also in the drawn pixels).
    inline constexpr float titleLeft = 430.0f, titleRight = 770.0f, titleSize = 24.0f, titleSpacing = 8.0f, titleBaseline = 36.0f;
    inline constexpr float ornamentLeftEnd = 420.0f, ornamentRightStart = 780.0f;

    // Space Grotesk (size = the font size in panel units; spacing = extra letter spacing in units) and Marcellus (the title).
    juce::Font font (float size, bool medium = false, float spacing = 0.0f);
    juce::Font titleFont();

    // Text with its baseline at y, starting at / centred on / ending at x.
    void textAt (juce::Graphics&, const juce::String&, float x, float y, juce::Colour, float size = 11.0f,
                 juce::Justification = juce::Justification::centred, bool medium = false, float spacing = 0.0f);
    float textWidth (const juce::String&, float size, bool medium = false, float spacing = 0.0f);
    float widthOf (const juce::String&, const juce::Font&);

    // A lamp: lit = blue with a soft halo; off = a thin ring.
    void drawLamp (juce::Graphics&, float cx, float cy, bool lit, float r = 3.2f);

    // A section frame: a gold hairline with the title set into the top line. (x, y, w, h) is the line's rectangle.
    void drawFrame (juce::Graphics&, float x, float y, float w, float h, const juce::String& title);

    // A small flow-line node (a ring on the panel colour).
    void drawNode (juce::Graphics&, float x, float y);

    // A knob drawn at (cx, cy) with u = 1 for the full-size knob (skirt r 22, cap r 16, gold arc r 31).
    void drawKnob (juce::Graphics&, float cx, float cy, float pos01, float u, bool hot = false);

    // A pill outline with its dividers, and the pill's text cells. cells = widths (empty = equal). selected < 0 = none chosen.
    void drawPill (juce::Graphics&, juce::Rectangle<float>, const juce::StringArray& labels, int selected, int dimFrom = -1,
                   const std::vector<float>& cells = {}, float size = 11.0f, float spacing = 1.2f);
}

class PanelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PanelLookAndFeel();

    // Knobs: a cream cap on a black skirt inside a gold range arc. (Sized by the slider: the full-size knob is 66 units across.)
    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    // Buttons: gold-outlined pills; lit = blue outline on a dark blue fill. Optional properties on a button:
    //   "fontSize" (a number) the label size;  "glow" (true) lights it for a moment (the momentary buttons);
    //   "round" (true) the RESEED ALL style: a round button with its label beside it;
    //   "option" (true) a lamp and a label, no outline (the settings page's switches);
    //   "bare" (true) the label only (the < and > of the LENGTH stepper).
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool isMouseOver, bool isButtonDown) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isMouseOver, bool isButtonDown) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    // Menus
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
};
