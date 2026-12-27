#include "Theme.h"

namespace aura
{
juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions ("Segoe UI", height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Image makeAppIcon (int size)
{
    juce::Image image (juce::Image::ARGB, size, size, true);
    juce::Graphics g (image);
    const float s = (float) size;
    g.setColour (colours::accent);
    g.fillEllipse (1.f, 1.f, s - 2.f, s - 2.f);
    juce::Path triangle;
    triangle.addTriangle (s * 0.38f, s * 0.28f, s * 0.38f, s * 0.72f, s * 0.74f, s * 0.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (triangle);
    return image;
}

void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    using juce::Path;
    auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const float d = juce::jmin (b.getWidth(), b.getHeight());
    const float pi = juce::MathConstants<float>::pi;
    const juce::PathStrokeType stroke (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    if (icon == Icon::closeDot || icon == Icon::minimiseDot || icon == Icon::trayDot)
    {
        const juce::Colour hover = icon == Icon::closeDot ? juce::Colour (0xffff5f57)
                                 : icon == Icon::minimiseDot ? juce::Colour (0xfffebc2e) : colours::accent;
        g.setColour (over ? hover : juce::Colour (0xff5c5a63));
        g.fillEllipse (juce::Rectangle<float> (12.f, 12.f).withCentre (c));
        return;
    }

    const bool main = icon == Icon::play || icon == Icon::pause;
    const bool round = main || icon == Icon::previous || icon == Icon::next
                       || icon == Icon::back10 || icon == Icon::forward10;
    const float shift = down ? 1.f : 0.f;

    if (main)
    {
        const auto outer = juce::Rectangle<float> (d - 2.f, d - 2.f).withCentre (c);
        const auto inner = outer.reduced (7.f);
        g.setColour (colours::accent.withAlpha (over ? 0.30f : 0.18f));
        g.fillEllipse (outer);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawEllipse (outer, 1.f);
        g.setGradientFill (juce::ColourGradient (colours::accentLight, c.x, inner.getY(),
                                                 colours::accent.darker (0.15f), c.x, inner.getBottom(), false));
        g.fillEllipse (inner);
    }
    else if (round)
    {
        const auto circle = juce::Rectangle<float> (d - 2.f, d - 2.f).withCentre (c);
        g.setColour (juce::Colours::white.withAlpha (over ? 0.16f : 0.08f));
        g.fillEllipse (circle);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawEllipse (circle, 1.f);
    }
    else if (icon == Icon::repeat)
    {
        const auto pill = b.reduced (1.f);
        g.setColour ((active ? colours::accent : juce::Colours::white).withAlpha (active ? 0.22f : 0.07f));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        g.setColour ((active ? colours::accent : juce::Colours::white).withAlpha (active ? 0.6f : 0.12f));
        g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.f);
    }

    const juce::Colour ink = main ? juce::Colours::white
                           : active ? colours::accentLight
                           : over ? colours::text : colours::text.withAlpha (0.72f);
    g.setColour (ink);

    const float x = c.x + shift, y = c.y + shift;
    Path p;

    switch (icon)
    {
        case Icon::play:
            p.addTriangle (x - 7.f, y - 11.f, x - 7.f, y + 11.f, x + 11.f, y);
            g.fillPath (p);
            break;
        case Icon::pause:
            g.fillRoundedRectangle (x - 8.f, y - 10.f, 5.5f, 20.f, 1.5f);
            g.fillRoundedRectangle (x + 2.5f, y - 10.f, 5.5f, 20.f, 1.5f);
            break;
        case Icon::previous:
        case Icon::next:
        {
            const float m = icon == Icon::next ? 1.f : -1.f;
            p.addTriangle (x - 7.f * m, y - 8.f, x - 7.f * m, y + 8.f, x + 4.f * m, y);
            g.fillPath (p);
            g.fillRoundedRectangle (juce::Rectangle<float> (3.f, 16.f).withCentre ({ x + 6.f * m, y }), 1.f);
            break;
        }
        case Icon::back10:
        case Icon::forward10:
        {
            const float m = icon == Icon::forward10 ? 1.f : -1.f;
            p.addCentredArc (x, y + 0.5f, 9.5f, 9.5f, 0.f, 0.35f * pi * m, 1.95f * pi * m, true);
            g.strokePath (p, stroke);
            Path head;                                   // punta de flecha en la parte superior
            head.addTriangle (x - 1.f * m, y - 12.5f, x - 1.f * m, y - 5.5f, x + 4.f * m, y - 9.f);
            g.fillPath (head);
            g.setFont (font (10.f, true));
            g.drawText ("10", b.translated (shift, shift + 0.5f), juce::Justification::centred, false);
            break;
        }
        case Icon::search:
            g.drawEllipse (x - 8.f, y - 8.f, 12.f, 12.f, 1.8f);
            p.startNewSubPath (x + 2.5f, y + 2.5f);
            p.lineTo (x + 8.f, y + 8.f);
            g.strokePath (p, stroke);
            break;
        case Icon::more:
            for (int i = -1; i <= 1; ++i)
                g.fillEllipse (x - 2.f, y + (float) i * 7.f - 2.f, 4.f, 4.f);
            break;
        case Icon::speaker:
        case Icon::muted:
            p.startNewSubPath (x - 8.f, y - 3.f);
            p.lineTo (x - 4.f, y - 3.f);
            p.lineTo (x + 1.f, y - 8.f);
            p.lineTo (x + 1.f, y + 8.f);
            p.lineTo (x - 4.f, y + 3.f);
            p.lineTo (x - 8.f, y + 3.f);
            p.closeSubPath();
            if (icon == Icon::muted)
            {
                p.startNewSubPath (x + 4.f, y - 3.f); p.lineTo (x + 10.f, y + 3.f);
                p.startNewSubPath (x + 10.f, y - 3.f); p.lineTo (x + 4.f, y + 3.f);
            }
            else
            {
                p.addCentredArc (x + 1.f, y, 4.5f, 4.5f, 0.f, 0.25f * pi, 0.75f * pi, true);
                p.addCentredArc (x + 1.f, y, 8.5f, 8.5f, 0.f, 0.25f * pi, 0.75f * pi, true);
            }
            g.strokePath (p, stroke);
            break;
        case Icon::shuffle:
            p.startNewSubPath (x - 9.f, y - 5.f);
            p.lineTo (x - 5.f, y - 5.f);
            p.cubicTo (x, y - 5.f, x, y + 5.f, x + 5.f, y + 5.f);
            p.lineTo (x + 8.f, y + 5.f);
            p.startNewSubPath (x - 9.f, y + 5.f);
            p.lineTo (x - 5.f, y + 5.f);
            p.cubicTo (x, y + 5.f, x, y - 5.f, x + 5.f, y - 5.f);
            p.lineTo (x + 8.f, y - 5.f);
            for (float yy : { -5.f, 5.f })
            {
                p.startNewSubPath (x + 5.5f, y + yy - 3.f);
                p.lineTo (x + 8.5f, y + yy);
                p.lineTo (x + 5.5f, y + yy + 3.f);
            }
            g.strokePath (p, stroke);
            break;
        case Icon::repeat:
        {
            const float ix = x - 16.f;
            p.startNewSubPath (ix - 8.f, y);
            p.quadraticTo (ix - 8.f, y - 5.f, ix - 3.f, y - 5.f);
            p.lineTo (ix + 7.f, y - 5.f);
            p.startNewSubPath (ix + 4.f, y - 8.f); p.lineTo (ix + 7.f, y - 5.f); p.lineTo (ix + 4.f, y - 2.f);
            p.startNewSubPath (ix + 8.f, y);
            p.quadraticTo (ix + 8.f, y + 5.f, ix + 3.f, y + 5.f);
            p.lineTo (ix - 7.f, y + 5.f);
            p.startNewSubPath (ix - 4.f, y + 2.f); p.lineTo (ix - 7.f, y + 5.f); p.lineTo (ix - 4.f, y + 8.f);
            g.strokePath (p, stroke);
            g.setFont (font (13.f, true));
            g.drawText (label, b.withTrimmedLeft (b.getWidth() * 0.45f).withTrimmedRight (6.f),
                        juce::Justification::centred, false);
            break;
        }
        case Icon::closeDot:
        case Icon::minimiseDot:
        case Icon::trayDot:
            break;
    }
}

Theme::Theme()
{
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff24222c));
    setColour (juce::PopupMenu::textColourId, colours::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff34313e));
    setColour (juce::TextButton::buttonOnColourId, colours::accent.darker (0.3f));
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff2b2934));
    setColour (juce::TextEditor::textColourId, colours::text);
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0x22ffffff));
    setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    setColour (juce::TextEditor::highlightColourId, colours::accent.withAlpha (0.4f));
    setColour (juce::CaretComponent::caretColourId, colours::accentLight);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ToggleButton::textColourId, colours::text);
    setColour (juce::ToggleButton::tickColourId, colours::accentLight);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2b2934));
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0x22ffffff));
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff24222c));
    setColour (juce::AlertWindow::textColourId, colours::text);
}

juce::Typeface::Ptr Theme::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
    {
        auto copy = f;
        copy.setTypefaceName ("Segoe UI");
        return juce::Typeface::createSystemTypefaceFor (copy);
    }
    return juce::LookAndFeel_V4::getTypefaceForFont (f);
}

void Theme::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                              juce::Slider::SliderStyle style, juce::Slider& slider)
{
    const bool vertical = style == juce::Slider::LinearVertical;
    const float alpha = slider.isEnabled() ? 1.f : 0.4f;
    const juce::Rectangle<float> track = vertical
        ? juce::Rectangle<float> ((float) x + (float) w * 0.5f - 2.f, (float) y, 4.f, (float) h)
        : juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 2.5f, (float) w, 5.f);

    g.setColour (juce::Colours::white.withAlpha (0.14f * alpha));
    g.fillRoundedRectangle (track, 2.5f);

    auto filled = track;
    juce::Point<float> thumb;
    if (vertical)
    {
        filled = filled.withTop (pos);
        thumb = { track.getCentreX(), pos };
    }
    else
    {
        filled = filled.withRight (pos);
        thumb = { pos, track.getCentreY() };
    }
    g.setColour (colours::accent.withAlpha (alpha));
    g.fillRoundedRectangle (filled, 2.5f);
    g.setColour (colours::accent.withAlpha (0.25f * alpha));
    g.fillEllipse (juce::Rectangle<float> (18.f, 18.f).withCentre (thumb));
    g.setColour (colours::accentLight.withAlpha (alpha));
    g.fillEllipse (juce::Rectangle<float> (12.f, 12.f).withCentre (thumb));
}
}
