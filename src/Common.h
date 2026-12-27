#pragma once
#include <juce_gui_extra/juce_gui_extra.h>

// Cadenas con acentos o símbolos (los fuentes están en UTF-8)
#define T8(s) juce::String::fromUTF8 (s)

namespace aura
{
    inline const char* const supportedExtensions = "mp3;flac;wav;ogg;m4a";
    inline const char* const supportedWildcard   = "*.mp3;*.flac;*.wav;*.ogg;*.m4a";

    inline bool isSupported (const juce::File& f) { return f.hasFileExtension (supportedExtensions); }

    inline juce::String formatTime (double seconds)
    {
        const int s = juce::jmax (0, (int) seconds);
        const auto mmss = juce::String ((s / 60) % 60).paddedLeft ('0', 2) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
        return s >= 3600 ? juce::String (s / 3600) + ":" + mmss : mmss;
    }
}
