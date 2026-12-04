#include "ToolLookAndFeel.h"
#include <cmath>
#include <map>

using namespace juce;

//==============================================================================
Font ui::font (float size, bool bold, float kerning)
{
   #if JUCE_MAJOR_VERSION >= 8
    return Font (FontOptions (size, bold ? Font::bold : Font::plain)).withExtraKerningFactor (kerning);
   #else   // JUCE 7 (used only for the MinGW cross-build)
    return Font (size, bold ? Font::bold : Font::plain).withExtraKerningFactor (kerning);
   #endif
}

//==============================================================================
// Sandstone: domain-warped fBm value noise -> sediment strata + fine grain, mapped to a dark
// umber/ochre ramp, then vignetted. Generated once per size and cached (static, message thread only).
namespace
{
inline uint32_t hash2 (int x, int y)
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
inline float rnd (int x, int y) { return (float) (hash2 (x, y) & 0xffffff) / 16777215.0f; }
inline float smooth (float t) { return t * t * (3 - 2 * t); }

float vnoise (float x, float y)
{
    const int xi = (int) std::floor (x), yi = (int) std::floor (y);
    const float fx = smooth (x - (float) xi), fy = smooth (y - (float) yi);
    const float a = rnd (xi, yi), b = rnd (xi + 1, yi), c = rnd (xi, yi + 1), d = rnd (xi + 1, yi + 1);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}
float fbm (float x, float y, int oct)
{
    float s = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < oct; ++i) { s += amp * vnoise (x, y); norm += amp; x *= 2.03f; y *= 2.03f; amp *= 0.5f; }
    return s / norm;
}
Colour ramp (float t)
{
    // deep umber -> burnt sienna -> dusty ochre, kept dark so glass panels read on top
    static const Colour stops[] = { Colour (0xff0e0a07), Colour (0xff231710), Colour (0xff3b2819),
                                    Colour (0xff563a22), Colour (0xff6e4f31) };
    t = jlimit (0.0f, 0.9999f, t) * 4.0f;
    const int i = (int) t;
    return stops[i].interpolatedWith (stops[i + 1], t - (float) i);
}
} // namespace

Image ui::sandstone (int w, int h)
{
    static std::map<std::pair<int, int>, Image> cache;
    auto key = std::make_pair (w, h);
    if (auto it = cache.find (key); it != cache.end()) return it->second;

    Image img (Image::RGB, w, h, false);
    Image::BitmapData bd (img, Image::BitmapData::writeOnly);
    const float sx = 1000.0f / (float) w;   // texture defined in design units -> scale independent
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const float u = (float) x * sx, v = (float) y * sx;
            const float warp   = fbm (u * 0.004f, v * 0.004f, 4);
            const float strata = 0.5f + 0.5f * std::sin ((v + warp * 140.0f) * 0.045f + fbm (u * 0.01f, v * 0.03f, 3) * 4.0f);
            const float detail = fbm (u * 0.03f, v * 0.06f, 4);
            const float grain  = rnd (x, y) - 0.5f;
            float t = 0.50f * strata + 0.40f * detail + 0.08f * warp + 0.09f * grain;
            const float dx = u / 1000.0f - 0.5f, dy = v / (1000.0f * (float) h / (float) w) - 0.45f;
            const float vig = 1.0f - 1.25f * (dx * dx + dy * dy);
            bd.setPixelColour (x, y, ramp (t * 0.9f).withMultipliedBrightness (jlimit (0.35f, 1.0f, vig) * 0.95f));
        }
    cache[key] = img;
    return img;
}

Path ui::heptagram (Rectangle<float> r)
{
    Path p;
    const auto c = r.getCentre();
    const float rad = jmin (r.getWidth(), r.getHeight()) * 0.5f;
    auto pt = [&] (int i, float k)
    {
        const float a = -MathConstants<float>::halfPi + MathConstants<float>::twoPi * (float) i / 7.0f;
        return c + Point<float> (std::cos (a), std::sin (a)) * rad * k;
    };
    p.startNewSubPath (pt (0, 0.86f));
    for (int i = 1; i <= 7; ++i) p.lineTo (pt ((i * 3) % 7, 0.86f));
    p.closeSubPath();
    p.addEllipse (r.withSizeKeepingCentre (rad * 2, rad * 2));
    return p;
}

void ui::glassPanel (Graphics& g, Rectangle<float> r, Colour accent, const String& title)
{
    Path shape; shape.addRoundedRectangle (r, 14.0f);
    DropShadow (Colours::black.withAlpha (0.75f), 26, { 0, 10 }).drawForPath (g, shape);

    // smoked glass: darken what is behind, then a faint warm sheen
    g.setColour (Colours::black.withAlpha (0.50f)); g.fillPath (shape);
    g.setGradientFill (ColourGradient (Colour (0x1affeedd), r.getX(), r.getY(),
                                       Colour (0x04ffeedd), r.getX(), r.getBottom(), false));
    g.fillPath (shape);
    // diagonal reflection band
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        Path band;
        band.startNewSubPath (r.getX() + r.getWidth() * 0.18f, r.getY());
        band.lineTo (r.getX() + r.getWidth() * 0.42f, r.getY());
        band.lineTo (r.getX() + r.getWidth() * 0.10f, r.getBottom());
        band.lineTo (r.getX() - r.getWidth() * 0.14f, r.getBottom());
        band.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0x0cffffff), r.getX(), r.getY(), Colour (0x00ffffff), r.getX(), r.getBottom(), false));
        g.fillPath (band);
    }
    // edges: accent hairline fading downwards + top specular line
    g.setGradientFill (ColourGradient (accent.withAlpha (0.55f), r.getX(), r.getY(), accent.withAlpha (0.08f), r.getX(), r.getBottom(), false));
    g.strokePath (shape, PathStrokeType (1.0f));
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX() + 14, r.getRight() - 14);

    // title + rule
    g.setFont (font (12.5f, true, 0.32f));
    g.setColour (accent);
    const auto tr = Rectangle<float> (r.getX() + 20, r.getY() + 12, r.getWidth() - 40, 16);
    g.drawText (title.toUpperCase(), tr, Justification::centredLeft);
   #if JUCE_MAJOR_VERSION >= 8
    const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), title.toUpperCase());
   #else
    const float tw = g.getCurrentFont().getStringWidthFloat (title.toUpperCase());
   #endif
    g.setGradientFill (ColourGradient (accent.withAlpha (0.45f), tr.getX() + tw + 12, 0, accent.withAlpha (0.0f), tr.getRight(), 0, false));
    g.fillRect (Rectangle<float> (tr.getX() + tw + 12, tr.getCentreY(), tr.getRight() - tr.getX() - tw - 12, 1.0f));
}

//==============================================================================
ToolLookAndFeel::ToolLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, pal::obsidian);
    setColour (PopupMenu::textColourId, pal::bone);
    setColour (PopupMenu::highlightedBackgroundColourId, pal::gold.withAlpha (0.22f));
    setColour (PopupMenu::highlightedTextColourId, pal::bone);
    setColour (ComboBox::textColourId, pal::bone);
    setColour (ComboBox::arrowColourId, pal::gold);
    setColour (TooltipWindow::backgroundColourId, pal::obsidian.withAlpha (0.95f));
    setColour (TooltipWindow::textColourId, pal::bone);
    setColour (TooltipWindow::outlineColourId, pal::gold.withAlpha (0.4f));
}

void ToolLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float start, float end, Slider& s)
{
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const auto b = Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);
    const float trackR = r - 2.5f, bodyR = r - 9.0f;

    // track + value arc with soft glow
    Path track; track.addCentredArc (c.x, c.y, trackR, trackR, 0, start, end, true);
    g.setColour (Colours::white.withAlpha (0.07f));
    g.strokePath (track, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));
    if (pos > 0.001f)
    {
        Path val; val.addCentredArc (c.x, c.y, trackR, trackR, 0, start, ang, true);
        g.setColour (accent.withAlpha (0.16f));
        g.strokePath (val, PathStrokeType (8.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // body: dark glass bead
    const auto body = Rectangle<float> (bodyR * 2, bodyR * 2).withCentre (c);
    Path bp; bp.addEllipse (body);
    DropShadow (Colours::black.withAlpha (0.8f), 10, { 0, 4 }).drawForPath (g, bp);
    g.setGradientFill (ColourGradient (Colour (0xff2d241c), c.x - bodyR * 0.5f, c.y - bodyR * 0.6f,
                                       Colour (0xff0a0807), c.x + bodyR * 0.6f, c.y + bodyR, true));
    g.fillEllipse (body);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), c.x, body.getY(),
                                       Colours::white.withAlpha (0.0f), c.x, c.y + bodyR * 0.1f, false));
    g.fillEllipse (body.reduced (bodyR * 0.12f, 0).withHeight (bodyR * 1.05f).translated (0, bodyR * 0.06f));
    g.setColour (accent.withAlpha (s.isMouseOverOrDragging() ? 0.55f : 0.28f));
    g.drawEllipse (body, 1.0f);

    // pointer
    const Point<float> dir (std::sin (ang), -std::cos (ang));
    g.setColour (pal::bone);
    g.drawLine (Line<float> (c + dir * bodyR * 0.32f, c + dir * bodyR * 0.82f), 2.0f);
    g.setColour (accent);
    g.fillEllipse (Rectangle<float> (4.0f, 4.0f).withCentre (c + dir * trackR));
}

void ToolLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool hi, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    const float rad = r.getHeight() * 0.5f;
    if (on)
    {
        g.setColour (pal::oxblood.withAlpha (0.35f));
        g.fillRoundedRectangle (r.expanded (2.0f), rad + 2);
        g.setGradientFill (ColourGradient (pal::oxblood.brighter (0.25f), r.getX(), r.getY(), pal::oxblood.darker (0.6f), r.getX(), r.getBottom(), false));
    }
    else
        g.setGradientFill (ColourGradient (Colour (0x22ffffff), r.getX(), r.getY(), Colour (0x08ffffff), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (on ? pal::oxblood.brighter (0.6f) : pal::dim.withAlpha (hi ? 0.7f : 0.4f));
    g.drawRoundedRectangle (r, rad, 1.0f);
    g.setColour (on ? pal::bone : pal::dim);
    g.setFont (ui::font (12.0f, true, 0.3f));
    g.drawText (b.getButtonText().toUpperCase(), r, Justification::centred);
}

void ToolLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const auto accent = b.findColour (TextButton::buttonOnColourId);
    if (b.getToggleState())
    {
        g.setGradientFill (ColourGradient (accent.withAlpha (0.55f), r.getX(), r.getY(), accent.withAlpha (0.22f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (accent);
    }
    else
    {
        g.setColour (Colours::white.withAlpha (down ? 0.10f : hi ? 0.07f : 0.035f));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (accent.withAlpha (0.25f));
    }
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
}

void ToolLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (ui::font (12.0f, b.getToggleState(), 0.12f));
    g.setColour (b.getToggleState() ? pal::bone : pal::dim);
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

void ToolLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    const auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (Colours::white.withAlpha (0.04f));
    g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.5f), 7.0f);
    g.setColour (box.findColour (ComboBox::arrowColourId).withAlpha (box.isMouseOver() ? 0.7f : 0.35f));
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (box.findColour (ComboBox::arrowColourId));
    g.fillPath (arrow);
}

void ToolLookAndFeel::positionComboBoxText (ComboBox& box, Label& l)
{
    l.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box));
}

void ToolLookAndFeel::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (pal::obsidian);
    g.setColour (pal::gold.withAlpha (0.3f));
    g.drawRect (0, 0, w, h);
}
