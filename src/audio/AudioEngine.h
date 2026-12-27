#pragma once
#include <juce_audio_devices/juce_audio_devices.h>
#include <SoundTouch.h>
#include <array>
#include "Decoder.h"
#include "Equalizer.h"

namespace aura
{
    /*  Tres hilos:
          UI     -> solo envía órdenes (load / seek / parámetros)
          Worker -> decodifica, aplica SoundTouch + EQ y llena una FIFO sin bloqueos
          Audio  -> copia de la FIFO y aplica volumen (sin locks ni reservas de memoria) */
    class AudioEngine final : private juce::AudioIODeviceCallback,
                              private juce::Thread
    {
    public:
        AudioEngine();
        ~AudioEngine() override;

        juce::String start();                       // devuelve el error del dispositivo, si lo hay
        void load (const juce::File& file, double startSeconds);
        bool unload();                              // síncrono: libera el archivo para escribir en él
        void seek (double seconds);

        void setPlaying (bool shouldPlay)   { playing = shouldPlay; }
        bool isPlaying() const              { return playing; }
        void setVolume (float v)            { volume = v; }
        void setSpeed (double s)            { speed = s; }
        double getSpeed() const             { return speed; }
        void setPitch (double semitones)    { pitch = semitones; }
        double getPitch() const             { return pitch; }
        void setLinkPitch (bool linked)     { linkPitch = linked; }
        bool getLinkPitch() const           { return linkPitch; }

        double getPosition() const          { return position; }
        double getDuration() const          { return duration; }
        int getFinishedCount() const        { return finishedCount; }
        int getFailedCount() const          { return failedCount; }

        Equalizer equalizer;

    private:
        void run() override;
        void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int,
                                               const juce::AudioIODeviceCallbackContext&) override;
        void audioDeviceAboutToStart (juce::AudioIODevice*) override;
        void audioDeviceStopped() override {}

        void handleCommands();
        void produce (double outRate);
        void pushToFifo (const float* data, int frames);
        void resetStream (juce::int64 frame);
        void updatePosition (double outRate);

        static constexpr int blockFrames = 1024;
        static constexpr int fifoFrames = 1 << 16;

        juce::AudioDeviceManager deviceManager;
        juce::AudioFormatManager formats;

        juce::AbstractFifo fifo { fifoFrames };
        juce::AudioBuffer<float> fifoBuffer { 2, fifoFrames };

        juce::CriticalSection commandLock;          // nunca se toma en el hilo de audio
        juce::File pendingFile;
        double pendingStart = 0.0, pendingSeek = -1.0;
        bool hasLoad = false, hasUnload = false;
        juce::WaitableEvent unloadedEvent;

        std::atomic<bool> playing { false }, flushRequest { false }, linkPitch { false };
        std::atomic<float> volume { 0.8f };
        std::atomic<double> speed { 1.0 }, pitch { 0.0 }, position { 0.0 }, duration { 0.0 }, deviceRate { 0.0 };
        std::atomic<int> finishedCount { 0 }, failedCount { 0 };

        // Propiedad exclusiva del worker
        std::unique_ptr<Decoder> decoder;
        soundtouch::SoundTouch stretcher;
        std::array<float, blockFrames * 2> inBlock {}, outBlock {};
        juce::int64 framesConsumed = 0;
        double inputPerOutput = 1.0;
        bool stretching = false, inputEnded = false, streamEnded = false, finishedSent = false;

        float currentGain = 0.f;                    // solo hilo de audio
    };
}
