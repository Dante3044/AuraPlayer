#pragma once
#include "Common.h"
#include "model/PlayerController.h"
#include "ui/Theme.h"

namespace aura
{
    class TrayIcon final : public juce::SystemTrayIconComponent
    {
    public:
        TrayIcon (PlayerController& c, std::function<void()> show, std::function<void()> toggle)
            : controller (c), showWindow (std::move (show)), toggleWindow (std::move (toggle))
        {
            const auto image = makeAppIcon (32);
            setIconImage (image, image);
            setIconTooltip ("AuraPlayer");
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu())
            {
                juce::Process::makeForegroundProcess();   // para que el menú se cierre al hacer clic fuera
                juce::PopupMenu menu;
                menu.addItem (T8 ("Mostrar / Ocultar reproductor"), [this] { toggleWindow(); });
                menu.addSeparator();
                menu.addItem (T8 ("Play / Pause"), [this] { controller.togglePlay(); });
                menu.addItem (T8 ("Siguiente"), [this] { controller.next(); });
                menu.addItem (T8 ("Anterior"), [this] { controller.previous(); });
                menu.addSeparator();
                menu.addItem (T8 ("Salir"), [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); });
                menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
            }
            else
            {
                showWindow();
            }
        }

        void mouseDoubleClick (const juce::MouseEvent&) override { showWindow(); }

    private:
        PlayerController& controller;
        std::function<void()> showWindow, toggleWindow;
    };
}
