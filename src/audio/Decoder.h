#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <memory>

namespace aura
{
    // Fuente de PCM estéreo entrelazado. Solo se usa desde el hilo de decodificación.
    class Decoder
    {
    public:
        virtual ~Decoder() = default;

        virtual double sampleRate() const = 0;
        virtual juce::int64 totalFrames() const = 0;
        virtual void seek (juce::int64 frame) = 0;
        // Devuelve los frames leídos; 0 = fin del archivo
        virtual int read (float* interleavedStereo, int maxFrames) = 0;

        // M4A usa Media Foundation; el resto usa los lectores de JUCE
        static std::unique_ptr<Decoder> open (const juce::File& file, juce::AudioFormatManager& formats);
    };
}
