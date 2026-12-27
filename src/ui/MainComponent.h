#pragma once
#include "Common.h"
#include "Panels.h"
#include "Theme.h"
#include "model/PlayerController.h"

namespace aura
{
    // La ventana: un componente sin marco, semitransparente, de 420 x 596
    class MainComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                private juce::Timer
    {
    public:
        explicit MainComponent (PlayerController&);
        ~MainComponent() override;

        void showWindow();
        void hideToTray();
        void toggleVisibility();

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        void userTriedToCloseWindow() override;
        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void filesDropped (const juce::StringArray& files, int, int) override;

    private:
        void timerCallback() override;
        void refreshState();
        void refreshTrack();
        void rebuildStaticLayer();
        void showOpenMenu();
        void showMainMenu();
        void chooseFiles (bool folder);
        void openPanel (std::unique_ptr<Panel>);
        void closePanel();
        juce::String footerText() const;

        PlayerController& controller;
        juce::ComponentDragger dragger;
        bool dragging = false;

        IconButton closeButton { Icon::closeDot }, minimiseButton { Icon::minimiseDot }, trayButton { Icon::trayDot },
                   searchButton { Icon::search }, menuButton { Icon::more },
                   backButton { Icon::back10 }, prevButton { Icon::previous }, playButton { Icon::play },
                   nextButton { Icon::next }, forwardButton { Icon::forward10 },
                   muteButton { Icon::speaker }, repeatButton { Icon::repeat }, shuffleButton { Icon::shuffle };
        juce::Slider progress, volume;

        juce::Image cover, staticLayer;     // capa cacheada: fondo + portada + textos
        std::unique_ptr<Panel> panel;
        std::unique_ptr<juce::FileChooser> chooser;
        juce::String shownTime;
    };
}
