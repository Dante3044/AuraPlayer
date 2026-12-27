#include "Decoder.h"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>
#include <wrl/client.h>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace aura
{
namespace
{
    class JuceDecoder final : public Decoder
    {
    public:
        explicit JuceDecoder (juce::AudioFormatReader* r) : reader (r) {}

        double sampleRate() const override       { return reader->sampleRate; }
        juce::int64 totalFrames() const override { return reader->lengthInSamples; }
        void seek (juce::int64 frame) override   { position = juce::jlimit ((juce::int64) 0, totalFrames(), frame); }

        int read (float* out, int maxFrames) override
        {
            const int n = (int) juce::jmin ((juce::int64) maxFrames, totalFrames() - position);
            if (n <= 0)
                return 0;

            temp.setSize (2, n, false, false, true);
            temp.clear();
            if (! reader->read (&temp, 0, n, position, true, true))
                return 0;

            const float* l = temp.getReadPointer (0);
            const float* r = temp.getReadPointer (1);
            for (int i = 0; i < n; ++i)
            {
                out[2 * i]     = l[i];
                out[2 * i + 1] = r[i];
            }
            position += n;
            return n;
        }

    private:
        std::unique_ptr<juce::AudioFormatReader> reader;
        juce::AudioBuffer<float> temp;
        juce::int64 position = 0;
    };

    constexpr DWORD audioStream = (DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM;

    class MediaFoundationDecoder final : public Decoder
    {
    public:
        bool openFile (const juce::File& file)
        {
            const auto path = file.getFullPathName();
            if (FAILED (MFCreateSourceReaderFromURL (path.toWideCharPointer(), nullptr, &reader)))
                return false;

            reader->SetStreamSelection ((DWORD) MF_SOURCE_READER_ALL_STREAMS, FALSE);
            reader->SetStreamSelection (audioStream, TRUE);

            ComPtr<IMFMediaType> wanted;
            if (FAILED (MFCreateMediaType (&wanted)))
                return false;
            wanted->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
            wanted->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_Float);
            if (FAILED (reader->SetCurrentMediaType (audioStream, nullptr, wanted.Get())))
                return false;

            // Decodificar un primer bloque: HE-AAC puede cambiar el formato de salida aquí
            if (! fetch() || ! updateFormat())
                return false;

            PROPVARIANT v;
            PropVariantInit (&v);
            if (SUCCEEDED (reader->GetPresentationAttribute ((DWORD) MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &v)))
                length = (juce::int64) ((double) v.uhVal.QuadPart / 1.0e7 * rate);
            PropVariantClear (&v);
            return length > 0;
        }

        double sampleRate() const override       { return rate; }
        juce::int64 totalFrames() const override { return length; }

        void seek (juce::int64 frame) override
        {
            frame = juce::jlimit ((juce::int64) 0, length, frame);
            PROPVARIANT pos;
            PropVariantInit (&pos);
            pos.vt = VT_I8;
            pos.hVal.QuadPart = (LONGLONG) ((double) frame / rate * 1.0e7);
            reader->SetCurrentPosition (GUID_NULL, pos);
            PropVariantClear (&pos);
            pending.clear();
            pendingPos = 0;
            eof = false;
            seekTarget = frame;
        }

        int read (float* out, int maxFrames) override
        {
            while (pendingPos >= pending.size())
                if (eof || ! fetch())
                    return 0;

            const int n = (int) juce::jmin ((size_t) maxFrames, (pending.size() - pendingPos) / 2);
            std::copy_n (pending.data() + pendingPos, (size_t) n * 2, out);
            pendingPos += (size_t) n * 2;
            return n;
        }

    private:
        bool updateFormat()
        {
            ComPtr<IMFMediaType> type;
            if (FAILED (reader->GetCurrentMediaType (audioStream, &type)))
                return false;
            UINT32 ch = 0, sr = 0;
            type->GetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, &ch);
            type->GetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, &sr);
            channels = (int) ch;
            rate = (double) sr;
            return ch > 0 && sr > 0;
        }

        bool fetch()
        {
            pending.clear();
            pendingPos = 0;

            while (pending.empty())
            {
                DWORD flags = 0;
                LONGLONG time = 0;
                ComPtr<IMFSample> sample;
                if (FAILED (reader->ReadSample (audioStream, 0, nullptr, &flags, &time, &sample)))
                    return false;
                if ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) != 0 && ! updateFormat())
                    return false;
                if ((flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0)
                    eof = true;

                if (sample == nullptr)
                {
                    if (eof) return false;
                    continue;
                }
                if (channels <= 0 && ! updateFormat())
                    return false;

                ComPtr<IMFMediaBuffer> buffer;
                if (FAILED (sample->ConvertToContiguousBuffer (&buffer)))
                    return false;
                BYTE* data = nullptr;
                DWORD bytes = 0;
                if (FAILED (buffer->Lock (&data, nullptr, &bytes)))
                    return false;

                const auto* in = reinterpret_cast<const float*> (data);
                const int frames = (int) (bytes / sizeof (float)) / channels;

                // Tras un seek MF puede caer un poco antes: descartar hasta el objetivo
                int skip = 0;
                if (seekTarget >= 0)
                {
                    const auto first = (juce::int64) ((double) time / 1.0e7 * rate + 0.5);
                    skip = (int) juce::jlimit ((juce::int64) 0, (juce::int64) frames, seekTarget - first);
                    if (skip < frames)
                        seekTarget = -1;
                }

                for (int i = skip; i < frames; ++i)
                {
                    pending.push_back (in[i * channels]);
                    pending.push_back (in[i * channels + (channels > 1 ? 1 : 0)]);
                }
                buffer->Unlock();

                if (pending.empty() && eof)
                    return false;
            }
            return true;
        }

        ComPtr<IMFSourceReader> reader;
        std::vector<float> pending;
        size_t pendingPos = 0;
        juce::int64 length = 0, seekTarget = -1;
        double rate = 0.0;
        int channels = 0;
        bool eof = false;
    };
}

std::unique_ptr<Decoder> Decoder::open (const juce::File& file, juce::AudioFormatManager& formats)
{
    if (! file.existsAsFile())
        return nullptr;

    if (! file.hasFileExtension ("m4a"))
        if (auto* reader = formats.createReaderFor (file))
            return std::make_unique<JuceDecoder> (reader);

    auto mf = std::make_unique<MediaFoundationDecoder>();
    if (mf->openFile (file))
        return mf;
    return nullptr;
}
}
