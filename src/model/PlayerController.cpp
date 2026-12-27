#include "PlayerController.h"
#include <algorithm>

namespace aura
{
PlayerController::PlayerController()
{
    juce::PropertiesFile::Options options;
    options.applicationName = "AuraPlayer";
    options.filenameSuffix = "settings";
    options.folderName = "AuraPlayer";
    properties.setStorageParameters (options);
}

PlayerController::~PlayerController()
{
    stopTimer();
    saveSettings();
}

void PlayerController::start()
{
    auto* s = properties.getUserSettings();
    volume = (float) s->getDoubleValue ("volume", 0.8);
    repeat = (RepeatMode) juce::jlimit (0, 2, s->getIntValue ("repeat", 0));
    shuffle = s->getBoolValue ("shuffle", false);
    engine.setSpeed (s->getDoubleValue ("speed", 1.0));
    engine.setPitch (s->getDoubleValue ("pitch", 0.0));
    engine.setLinkPitch (s->getBoolValue ("linkPitch", false));
    engine.equalizer.setBypass (s->getBoolValue ("eqBypass", false));
    for (int i = 0; i < Equalizer::numBands; ++i)
        engine.equalizer.setGain (i, (float) s->getDoubleValue ("eq" + juce::String (i), 0.0));
    engine.setVolume (volume);

    const auto error = engine.start();
    if (error.isNotEmpty())
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Audio", error);

    for (const auto& path : juce::StringArray::fromLines (s->getValue ("queue")))
        if (path.isNotEmpty() && juce::File (path).existsAsFile())
            queue.add (juce::File (path));

    if (! queue.isEmpty())
    {
        current = juce::jlimit (0, queue.size() - 1, s->getIntValue ("current", 0));
        rebuildOrder();
        loadCurrent (0.0, false);
    }
    startTimerHz (10);
}

void PlayerController::saveSettings()
{
    auto* s = properties.getUserSettings();
    s->setValue ("volume", (double) volume);
    s->setValue ("repeat", (int) repeat);
    s->setValue ("shuffle", shuffle);
    s->setValue ("speed", engine.getSpeed());
    s->setValue ("pitch", engine.getPitch());
    s->setValue ("linkPitch", engine.getLinkPitch());
    s->setValue ("eqBypass", engine.equalizer.isBypassed());
    for (int i = 0; i < Equalizer::numBands; ++i)
        s->setValue ("eq" + juce::String (i), (double) engine.equalizer.getGain (i));

    juce::StringArray paths;
    for (const auto& f : queue)
        paths.add (f.getFullPathName());
    s->setValue ("queue", paths.joinIntoString ("\n"));
    s->setValue ("current", current);
    s->saveIfNeeded();
}

void PlayerController::addPaths (const juce::StringArray& paths, bool playFirstNew)
{
    // El escaneo de carpetas grandes se hace fuera del hilo de UI
    juce::WeakReference<PlayerController> weak (this);
    juce::Thread::launch ([weak, paths, playFirstNew]
    {
        juce::Array<juce::File> found;
        for (const auto& path : paths)
        {
            if (! juce::File::isAbsolutePath (path))
                continue;
            const juce::File file (path);
            if (file.isDirectory())
            {
                auto children = file.findChildFiles (juce::File::findFiles, true, "*");
                std::sort (children.begin(), children.end(), [] (const juce::File& a, const juce::File& b)
                {
                    return a.getFullPathName().compareNatural (b.getFullPathName()) < 0;
                });
                for (const auto& child : children)
                    if (isSupported (child) && ! child.getFileName().startsWith ("aura_tmp_"))
                        found.add (child);
            }
            else if (file.existsAsFile() && isSupported (file))
            {
                found.add (file);
            }
        }
        juce::MessageManager::callAsync ([weak, found, playFirstNew]
        {
            if (weak != nullptr)
                weak->appendFiles (found, playFirstNew);
        });
    });
}

void PlayerController::appendFiles (const juce::Array<juce::File>& files, bool playFirstNew)
{
    if (files.isEmpty())
        return;

    int first = -1;
    for (const auto& f : files)
    {
        int index = queue.indexOf (f);
        if (index < 0)
        {
            index = queue.size();
            queue.add (f);
        }
        if (first < 0)
            first = index;
    }

    const bool wasEmpty = current < 0;
    if (playFirstNew || wasEmpty)
    {
        current = first;
        rebuildOrder();
        loadCurrent (0.0, playFirstNew);
    }
    else
    {
        rebuildOrder();
    }
    if (onQueueChanged) onQueueChanged();
}

void PlayerController::rebuildOrder()
{
    order.clear();
    for (int i = 0; i < queue.size(); ++i)
        order.push_back (i);

    if (shuffle && order.size() > 1)
    {
        for (int i = (int) order.size() - 1; i > 0; --i)
            std::swap (order[(size_t) i], order[(size_t) random.nextInt (i + 1)]);
        if (current >= 0)
            std::iter_swap (order.begin(), std::find (order.begin(), order.end(), current));
    }
}

void PlayerController::loadCurrent (double startAt, bool play)
{
    if (current < 0)
        return;

    const auto file = queue[current];
    info = TagService::read (file);
    saved = false;
    repeatedOnce = false;
    seenFinished = engine.getFinishedCount();
    engine.load (file, startAt);
    engine.setPlaying (play);
    if (onTrackChanged) onTrackChanged();
    changed();
}

void PlayerController::playIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, queue.size()))
        return;
    current = index;
    if (shuffle)
        rebuildOrder();
    loadCurrent (0.0, true);
}

void PlayerController::removeIndex (int index)
{
    if (! juce::isPositiveAndBelow (index, queue.size()))
        return;

    const bool wasCurrent = index == current;
    const bool wasPlaying = engine.isPlaying();
    queue.remove (index);
    if (index < current)
        --current;

    if (queue.isEmpty())
    {
        clearQueue();
        return;
    }
    if (wasCurrent)
        current = juce::jmin (current, queue.size() - 1);
    rebuildOrder();
    if (wasCurrent)
        loadCurrent (0.0, wasPlaying);
    if (onQueueChanged) onQueueChanged();
}

void PlayerController::clearQueue()
{
    engine.setPlaying (false);
    engine.unload();
    queue.clear();
    order.clear();
    current = -1;
    info = {};
    if (onTrackChanged) onTrackChanged();
    if (onQueueChanged) onQueueChanged();
    changed();
}

void PlayerController::togglePlay()
{
    if (current < 0)
        return;

    if (! engine.isPlaying() && engine.getDuration() > 0.0 && engine.getPosition() >= engine.getDuration() - 0.05)
        engine.seek (0.0);

    engine.setPlaying (! engine.isPlaying());
    changed();
}

void PlayerController::advance (bool userAction)
{
    if (current < 0)
        return;

    const auto it = std::find (order.begin(), order.end(), current);
    const bool atEnd = it == order.end() || std::next (it) == order.end();
    const bool play = userAction ? engine.isPlaying() : true;

    if (atEnd && ! userAction)
    {
        engine.setPlaying (false);
        engine.seek (0.0);
        changed();
        return;
    }
    current = atEnd ? order.front() : *std::next (it);
    loadCurrent (0.0, play);
    if (onQueueChanged) onQueueChanged();
}

void PlayerController::previous()
{
    if (current < 0)
        return;

    const auto it = std::find (order.begin(), order.end(), current);
    if (engine.getPosition() > 3.0 || it == order.begin() || it == order.end())
    {
        engine.seek (0.0);
        return;
    }
    current = *std::prev (it);
    loadCurrent (0.0, engine.isPlaying());
    if (onQueueChanged) onQueueChanged();
}

void PlayerController::cycleRepeat()
{
    repeat = (RepeatMode) (((int) repeat + 1) % 3);
    repeatedOnce = false;
    changed();
}

void PlayerController::toggleShuffle()
{
    shuffle = ! shuffle;
    rebuildOrder();
    changed();
}

void PlayerController::setVolume (float v)
{
    volume = juce::jlimit (0.f, 1.f, v);
    muted = false;
    engine.setVolume (volume);
    changed();
}

void PlayerController::toggleMute()
{
    muted = ! muted;
    engine.setVolume (muted ? 0.f : volume);
    changed();
}

void PlayerController::timerCallback()
{
    if (engine.getFailedCount() != seenFailed)
    {
        seenFailed = engine.getFailedCount();
        const bool play = engine.isPlaying();

        if (play && ++consecutiveFailures < queue.size())
        {
            advance (false);
        }
        else
        {
            engine.setPlaying (false);
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "AuraPlayer",
                T8 ("No se pudo abrir el archivo:\n") + getCurrentFile().getFullPathName());
            changed();
        }
        return;
    }

    if (engine.getPosition() > 0.5)
        consecutiveFailures = 0;

    if (engine.getFinishedCount() != seenFinished)
    {
        seenFinished = engine.getFinishedCount();

        if (repeat == RepeatMode::forever || (repeat == RepeatMode::once && ! repeatedOnce))
        {
            repeatedOnce = true;
            engine.seek (0.0);
        }
        else
        {
            advance (false);
        }
    }
}

void PlayerController::saveTags (const juce::File& file, const TagEdit& edit, std::function<void (SaveResult)> done)
{
    if (saving)
    {
        done ({ false, T8 ("Ya hay un guardado en curso.") });
        return;
    }

    const bool isCurrent = file == getCurrentFile();
    const double resumeAt = engine.getPosition();
    const bool wasPlaying = engine.isPlaying();

    if (isCurrent && ! engine.unload())
    {
        done ({ false, T8 ("No se pudo liberar el archivo. Inténtalo de nuevo.") });
        return;
    }

    saving = true;
    juce::WeakReference<PlayerController> weak (this);
    juce::Thread::launch ([weak, file, edit, done, isCurrent, resumeAt, wasPlaying]
    {
        const auto result = TagService::write (file, edit);
        juce::MessageManager::callAsync ([weak, file, done, isCurrent, resumeAt, wasPlaying, result]
        {
            if (weak == nullptr)
                return;
            weak->saving = false;
            if (isCurrent && weak->getCurrentFile() == file)
            {
                weak->loadCurrent (resumeAt, wasPlaying);
                weak->saved = result.ok;
                weak->changed();
                if (weak->onQueueChanged) weak->onQueueChanged();
            }
            done (result);
        });
    });
}
}
