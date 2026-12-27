#include "Common.h"
#include "model/PlayerController.h"
#include "platform/TrayIcon.h"
#include "ui/MainComponent.h"

namespace aura
{
class Application final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return "AuraPlayer"; }
    const juce::String getApplicationVersion() override { return "1.0.0"; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String& commandLine) override
    {
        theme = std::make_unique<Theme>();
        juce::LookAndFeel::setDefaultLookAndFeel (theme.get());
        controller = std::make_unique<PlayerController>();
        controller->start();
        window = std::make_unique<MainComponent> (*controller);
        tray = std::make_unique<TrayIcon> (*controller,
                                           [this] { window->showWindow(); },
                                           [this] { window->toggleVisibility(); });
        openFromCommandLine (commandLine);
    }

    void shutdown() override
    {
        tray.reset();
        window.reset();
        controller.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        theme.reset();
    }

    void systemRequestedQuit() override
    {
        // No cerrar a mitad de una escritura de etiquetas
        if (controller != nullptr && controller->isSaving())
        {
            juce::Timer::callAfterDelay (200, [this] { systemRequestedQuit(); });
            return;
        }
        quit();
    }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        if (window != nullptr)
            window->showWindow();
        openFromCommandLine (commandLine);
    }

private:
    void openFromCommandLine (const juce::String& commandLine)
    {
        juce::StringArray paths;
        for (const auto& token : juce::StringArray::fromTokens (commandLine, true))
            if (token.unquoted().isNotEmpty())
                paths.add (token.unquoted());
        if (! paths.isEmpty() && controller != nullptr)
            controller->addPaths (paths, true);
    }

    std::unique_ptr<Theme> theme;
    std::unique_ptr<PlayerController> controller;
    std::unique_ptr<MainComponent> window;
    std::unique_ptr<TrayIcon> tray;
};
}

START_JUCE_APPLICATION (aura::Application)
