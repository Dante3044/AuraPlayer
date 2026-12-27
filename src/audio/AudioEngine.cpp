#include "AudioEngine.h"

#include <windows.h>
#include <mfapi.h>
#include <objbase.h>

namespace aura
{
AudioEngine::AudioEngine() : juce::Thread ("AuraDecode")
{
    formats.registerBasicFormats();
    stretcher.setChannels (2);
    stretcher.setSampleRate (44100);
    stretcher.setSetting (SETTING_USE_QUICKSEEK, 1);   // menos CPU
}

AudioEngine::~AudioEngine()
{
    deviceManager.removeAudioCallback (this);
    deviceManager.closeAudioDevice();
    stopThread (4000);
}

juce::String AudioEngine::start()
{
    const auto error = deviceManager.initialiseWithDefaultDevices (0, 2);
    deviceManager.addAudioCallback (this);
    startThread (juce::Thread::Priority::high);
    return error;
}

void AudioEngine::load (const juce::File& file, double startSeconds)
{
    {
        const juce::ScopedLock sl (commandLock);
        pendingFile = file;
        pendingStart = startSeconds;
        pendingSeek = -1.0;
        hasLoad = true;
        hasUnload = false;
    }
    position = startSeconds;
    duration = 0.0;
    notify();
}

bool AudioEngine::unload()
{
    unloadedEvent.reset();
    {
        const juce::ScopedLock sl (commandLock);
        hasUnload = true;
        hasLoad = false;
        pendingSeek = -1.0;
    }
    notify();
    return unloadedEvent.wait (4000);
}

void AudioEngine::seek (double seconds)
{
    seconds = juce::jlimit (0.0, juce::jmax (0.0, duration.load()), seconds);
    {
        const juce::ScopedLock sl (commandLock);
        if (hasLoad)
            pendingStart = seconds;
        else
            pendingSeek = seconds;
    }
    position = seconds;
    notify();
}

void AudioEngine::handleCommands()
{
    juce::File file;
    double startAt = 0.0, seekTo = -1.0;
    bool doLoad = false, doUnload = false;
    {
        const juce::ScopedLock sl (commandLock);
        std::swap (doLoad, hasLoad);
        std::swap (doUnload, hasUnload);
        std::swap (seekTo, pendingSeek);
        file = pendingFile;
        startAt = pendingStart;
    }

    if (doUnload)
    {
        decoder.reset();
        flushRequest = true;
        unloadedEvent.signal();
    }

    if (doLoad)
    {
        decoder = Decoder::open (file, formats);
        flushRequest = true;

        if (decoder == nullptr)
        {
            ++failedCount;
            return;
        }
        const double sr = decoder->sampleRate();
        duration = (double) decoder->totalFrames() / sr;
        stretcher.setSampleRate ((unsigned int) sr);
        const auto frame = (juce::int64) (startAt * sr);
        decoder->seek (frame);
        resetStream (frame);
        equalizer.reset();
    }
    else if (seekTo >= 0.0 && decoder != nullptr)
    {
        const auto frame = (juce::int64) (seekTo * decoder->sampleRate());
        decoder->seek (frame);
        resetStream (frame);
        flushRequest = true;
    }
}

void AudioEngine::resetStream (juce::int64 frame)
{
    stretcher.clear();
    framesConsumed = frame;
    inputEnded = streamEnded = finishedSent = false;
}

void AudioEngine::pushToFifo (const float* data, int frames)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite (frames, s1, n1, s2, n2);
    auto* l = fifoBuffer.getWritePointer (0);
    auto* r = fifoBuffer.getWritePointer (1);
    for (int i = 0; i < n1; ++i) { l[s1 + i] = data[2 * i];        r[s1 + i] = data[2 * i + 1]; }
    for (int i = 0; i < n2; ++i) { l[s2 + i] = data[2 * (n1 + i)]; r[s2 + i] = data[2 * (n1 + i) + 1]; }
    fifo.finishedWrite (n1 + n2);
}

void AudioEngine::produce (double outRate)
{
    const double srcRate = decoder->sampleRate();
    const double spd = speed, semis = pitch;
    const bool linked = linkPitch;
    const bool needStretch = std::abs (spd - 1.0) > 0.001 || std::abs (semis) > 0.001
                             || std::abs (srcRate - outRate) > 0.5;

    if (needStretch != stretching)
    {
        stretcher.clear();
        stretching = needStretch;
        inputEnded = false;
    }

    int produced = 0;

    if (! stretching)
    {
        inputPerOutput = 1.0;
        produced = decoder->read (inBlock.data(), blockFrames);
        framesConsumed += produced;
        if (produced == 0)
            streamEnded = true;
        else
            std::copy_n (inBlock.data(), produced * 2, outBlock.data());
    }
    else
    {
        // rate también convierte la frecuencia de muestreo archivo -> dispositivo.
        // Desenlazado: tempo cambia la velocidad sin tocar el tono.
        const double rate = (srcRate / outRate) * (linked ? spd : 1.0);
        const double tempo = linked ? 1.0 : spd;
        stretcher.setRate (rate);
        stretcher.setTempo (tempo);
        stretcher.setPitchSemiTones (semis);
        inputPerOutput = rate * tempo;

        produced = (int) stretcher.receiveSamples (outBlock.data(), blockFrames);

        if (produced == 0)
        {
            if (! inputEnded)
            {
                const int got = decoder->read (inBlock.data(), blockFrames);
                if (got > 0)
                {
                    stretcher.putSamples (inBlock.data(), (unsigned int) got);
                    framesConsumed += got;
                }
                else
                {
                    stretcher.flush();
                    inputEnded = true;
                }
            }
            else
            {
                streamEnded = true;
            }
        }
    }

    if (produced > 0)
    {
        equalizer.process (outBlock.data(), produced, outRate);
        pushToFifo (outBlock.data(), produced);
    }
}

void AudioEngine::updatePosition (double outRate)
{
    juce::ignoreUnused (outRate);
    double buffered = fifo.getNumReady() * inputPerOutput;
    if (stretching)
        buffered += stretcher.numSamples() * inputPerOutput + stretcher.numUnprocessedSamples();

    const double seconds = ((double) framesConsumed - buffered) / decoder->sampleRate();

    const juce::ScopedLock sl (commandLock);
    if (! hasLoad && pendingSeek < 0.0)
        position = juce::jlimit (0.0, duration.load(), seconds);
}

void AudioEngine::run()
{
    CoInitializeEx (nullptr, COINIT_MULTITHREADED);
    MFStartup (MF_VERSION);

    while (! threadShouldExit())
    {
        handleCommands();
        const double outRate = deviceRate;

        // Mientras el hilo de audio no vacíe la FIFO no se escribe nada nuevo
        if (flushRequest || decoder == nullptr || outRate <= 0.0)
        {
            wait (5);
            continue;
        }

        if (streamEnded)
        {
            if (! finishedSent && fifo.getNumReady() == 0)
            {
                const juce::ScopedLock sl (commandLock);
                if (! hasLoad && pendingSeek < 0.0)
                {
                    position = duration.load();
                    finishedSent = true;
                    ++finishedCount;
                }
            }
            else if (! finishedSent)
            {
                updatePosition (outRate);
            }
            wait (10);
            continue;
        }

        const int target = juce::jmin ((int) (outRate * 0.15), fifoFrames - 2 * blockFrames);
        if (fifo.getNumReady() >= target)
        {
            updatePosition (outRate);
            wait (10);
            continue;
        }
        produce (outRate);
    }

    decoder.reset();
    MFShutdown();
    CoUninitialize();
}

void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
{
    deviceRate = device->getCurrentSampleRate();
}

void AudioEngine::audioDeviceIOCallbackWithContext (const float* const*, int, float* const* out, int numOut,
                                                    int numSamples, const juce::AudioIODeviceCallbackContext&)
{
    for (int c = 0; c < numOut; ++c)
        if (out[c] != nullptr)
            juce::FloatVectorOperations::clear (out[c], numSamples);

    if (flushRequest)
    {
        fifo.finishedRead (fifo.getNumReady());
        flushRequest = false;
        return;
    }

    const float target = playing ? volume.load() : 0.f;
    if (numOut < 1 || out[0] == nullptr || (! playing && currentGain <= 0.f))
        return;

    int s1, n1, s2, n2;
    fifo.prepareToRead (numSamples, s1, n1, s2, n2);
    const int total = n1 + n2;
    const float step = total > 0 ? (target - currentGain) / (float) total : 0.f;
    const float* l = fifoBuffer.getReadPointer (0);
    const float* r = fifoBuffer.getReadPointer (1);
    float* right = numOut > 1 ? out[1] : nullptr;

    for (int i = 0; i < total; ++i)
    {
        const int src = i < n1 ? s1 + i : s2 + (i - n1);
        const float g = currentGain + step * (float) (i + 1);
        if (right != nullptr)
        {
            out[0][i] = l[src] * g;
            right[i]  = r[src] * g;
        }
        else
        {
            out[0][i] = 0.5f * (l[src] + r[src]) * g;
        }
    }
    currentGain = target;
    fifo.finishedRead (total);
}
}
