#pragma once
#include "Common.h"
#include "TagService.h"
#include "audio/AudioEngine.h"
#include <vector>

namespace aura
{
    enum class RepeatMode { off = 0, once, forever };

    // Cola, reproducción y ajustes. Vive en el hilo de mensajes y funciona aunque la ventana esté oculta.
    class PlayerController final : private juce::Timer
    {
    public:
        PlayerController();
        ~PlayerController() override;

        std::function<void()> onTrackChanged, onStateChanged, onQueueChanged;

        void start();
        void addPaths (const juce::StringArray& paths, bool playFirstNew);   // archivos o carpetas
        void playIndex (int index);
        void removeIndex (int index);
        void clearQueue();

        void togglePlay();
        void next()                        { advance (true); }
        void previous();
        void seekTo (double seconds)       { engine.seek (seconds); }
        void skip (double seconds)         { engine.seek (engine.getPosition() + seconds); }

        void cycleRepeat();
        RepeatMode getRepeat() const       { return repeat; }
        void toggleShuffle();
        bool isShuffle() const             { return shuffle; }

        float getVolume() const            { return volume; }
        void setVolume (float v);
        bool isMuted() const               { return muted; }
        void toggleMute();

        const juce::Array<juce::File>& getQueue() const { return queue; }
        int getCurrentIndex() const        { return current; }
        juce::File getCurrentFile() const  { return current >= 0 ? queue[current] : juce::File(); }
        const TrackInfo& getInfo() const   { return info; }
        bool justSaved() const             { return saved; }
        bool isSaving() const              { return saving; }

        void saveTags (const juce::File& file, const TagEdit& edit, std::function<void (SaveResult)> done);
        void saveSettings();

        AudioEngine engine;

    private:
        void timerCallback() override;
        void advance (bool userAction);
        void loadCurrent (double start, bool play);
        void rebuildOrder();
        void appendFiles (const juce::Array<juce::File>& files, bool playFirstNew);
        void changed()                     { if (onStateChanged) onStateChanged(); }

        juce::Array<juce::File> queue;
        std::vector<int> order;            // orden de reproducción (mezclado o no)
        int current = -1;
        TrackInfo info;
        RepeatMode repeat = RepeatMode::off;
        bool shuffle = false, muted = false, saved = false, saving = false, repeatedOnce = false;
        float volume = 0.8f;
        int seenFinished = 0, seenFailed = 0, consecutiveFailures = 0;
        juce::ApplicationProperties properties;
        juce::Random random;

        JUCE_DECLARE_WEAK_REFERENCEABLE (PlayerController)
    };
}
