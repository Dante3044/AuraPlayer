#pragma once
#include "Common.h"

namespace aura
{
    struct TrackInfo
    {
        juce::String title, artist, album, year, genre, lyrics;
        juce::MemoryBlock cover;
        juce::String coverMime;
        int bitrate = 0, sampleRate = 0, channels = 0;
        double duration = 0.0;
        bool hasTags = false, readable = false;
    };

    struct TagEdit
    {
        juce::String title, artist, album, year, genre, lyrics;
        bool changeCover = false;                   // true + cover vacío = quitar portada
        juce::MemoryBlock cover;
        juce::String coverMime;
    };

    struct SaveResult
    {
        bool ok = false;
        juce::String message;                       // error, o avisos si ok
    };

    namespace TagService
    {
        TrackInfo read (const juce::File& file);
        // Escribe en una copia, la verifica y sustituye el original de forma atómica
        SaveResult write (const juce::File& file, const TagEdit& edit);
    }
}
