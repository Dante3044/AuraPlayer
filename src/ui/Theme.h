#pragma once
#include "Common.h"

namespace aura
{
    namespace colours
    {
        const juce::Colour accent      { 0xffa78bde };
        const juce::Colour accentLight { 0xffc4aef2 };
        const juce::Colour text        { 0xfff2f0f7 };
        const juce::Colour textDim     { 0xff9a97a6 };
        const juce::Colour panel       { 0xf51e1c25 };
    }

    juce::Font font (float height, bool bold = false);
    juce::Image makeAppIcon (int size);

    enum class Icon { search, more, previous, next, play, pause, back10, forward10,
                      speaker, muted, repeat, shuffle, closeDot, minimiseDot, trayDot };

    class IconButton final : public juce::Button
    {
    public:
        explicit IconButton (Icon i) : juce::Button ({}), icon (i)
        {
            setWantsKeyboardFocus (false);
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void setIcon (Icon i)              { if (icon != i) { icon = i; repaint(); } }
        void setActive (bool a)            { if (active != a) { active = a; repaint(); } }
        void setLabel (const juce::String& s) { if (label != s) { label = s; repaint(); } }
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        Icon icon;
        bool active = false;
        juce::String label;
    };

    class Theme final : public juce::LookAndFeel_V4
    {
    public:
        Theme();
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        int getSliderThumbRadius (juce::Slider&) override { return 7; }
        juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;
    };
}
