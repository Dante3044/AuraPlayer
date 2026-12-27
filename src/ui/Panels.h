#pragma once
#include "Common.h"
#include "Theme.h"
#include "model/PlayerController.h"

namespace aura
{
    // Hoja superpuesta dentro de la ventana (más ligera que abrir ventanas nuevas)
    class Panel : public juce::Component
    {
    public:
        explicit Panel (const juce::String& title);
        std::function<void()> onClose;
        virtual void queueChanged() {}
        void paint (juce::Graphics&) override;
        void resized() override;

    protected:
        juce::Rectangle<int> content() const { return getLocalBounds().reduced (16).withTrimmedTop (36); }

    private:
        juce::String heading;
        juce::TextButton closeButton { T8 ("✕") };
    };

    std::unique_ptr<Panel> makeQueuePanel (PlayerController&);
    std::unique_ptr<Panel> makeEqualizerPanel (PlayerController&);
    std::unique_ptr<Panel> makeSpeedPanel (PlayerController&);
    std::unique_ptr<Panel> makePropertiesPanel (PlayerController&);
    std::unique_ptr<Panel> makeTagEditorPanel (PlayerController&);
}
