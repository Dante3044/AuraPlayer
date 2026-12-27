#include "MainComponent.h"
#include "platform/WindowEffects.h"

namespace aura
{
namespace
{
    constexpr int windowW = 420, windowH = 596, cornerRadius = 14;
    const juce::Rectangle<float> coverBounds { 92.f, 69.f, 236.f, 236.f };

    // Portada por defecto: olas púrpura dibujadas por código
    juce::Image makeDefaultCover (int size)
    {
        juce::Image image (juce::Image::ARGB, size, size, true);
        juce::Graphics g (image);
        const float s = (float) size;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1b45), 0.f, 0.f,
                                                 juce::Colour (0xffc39bd8), 0.f, s * 0.6f, false));
        g.fillAll();

        auto wave = [&g, s] (float y0, float c1, float c2, float y1, juce::Colour top, juce::Colour bottom)
        {
            juce::Path p;
            p.startNewSubPath (0.f, y0 * s);
            p.cubicTo (0.3f * s, c1 * s, 0.6f * s, c2 * s, s, y1 * s);
            p.lineTo (s, s);
            p.lineTo (0.f, s);
            p.closeSubPath();
            g.setGradientFill (juce::ColourGradient (top, 0.f, y1 * s, bottom, 0.f, s, false));
            g.fillPath (p);
        };
        wave (0.52f, 0.44f, 0.80f, 0.40f, juce::Colour (0xff7a5aa8), juce::Colour (0xff1c1940));
        wave (0.66f, 0.55f, 0.90f, 0.62f, juce::Colour (0xff4a3b7c), juce::Colour (0xff121030));
        wave (0.86f, 0.70f, 0.75f, 0.86f, juce::Colour (0xff2b2458), juce::Colour (0xff0e0c25));
        return image;
    }

    void setupSlider (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        s.setWantsKeyboardFocus (false);
        s.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
}

MainComponent::MainComponent (PlayerController& c) : controller (c)
{
    setOpaque (false);
    setWantsKeyboardFocus (true);

    for (auto* b : { &closeButton, &minimiseButton, &trayButton, &searchButton, &menuButton, &backButton,
                     &prevButton, &playButton, &nextButton, &forwardButton, &muteButton, &repeatButton, &shuffleButton })
        addAndMakeVisible (b);

    closeButton.onClick    = [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); };
    minimiseButton.onClick = [this] { if (auto* peer = getPeer()) peer->setMinimised (true); };
    trayButton.onClick     = [this] { hideToTray(); };
    searchButton.onClick   = [this] { showOpenMenu(); };
    menuButton.onClick     = [this] { showMainMenu(); };
    backButton.onClick     = [this] { controller.skip (-10.0); };
    prevButton.onClick     = [this] { controller.previous(); };
    playButton.onClick     = [this] { if (controller.getCurrentIndex() < 0) chooseFiles (false); else controller.togglePlay(); };
    nextButton.onClick     = [this] { controller.next(); };
    forwardButton.onClick  = [this] { controller.skip (10.0); };
    muteButton.onClick     = [this] { controller.toggleMute(); };
    repeatButton.onClick   = [this] { controller.cycleRepeat(); };
    shuffleButton.onClick  = [this] { controller.toggleShuffle(); };

    setupSlider (progress);
    setupSlider (volume);
    progress.setRange (0.0, 1.0);
    progress.onDragEnd = [this] { controller.seekTo (progress.getValue() * controller.engine.getDuration()); };
    progress.onValueChange = [this]
    {
        if (! progress.isMouseButtonDown())
            controller.seekTo (progress.getValue() * controller.engine.getDuration());
    };
    volume.setRange (0.0, 1.0);
    volume.setValue (controller.getVolume(), juce::dontSendNotification);
    volume.onValueChange = [this] { controller.setVolume ((float) volume.getValue()); };
    addAndMakeVisible (progress);
    addAndMakeVisible (volume);

    controller.onStateChanged = [this] { refreshState(); };
    controller.onTrackChanged = [this] { refreshTrack(); };
    controller.onQueueChanged = [this] { if (panel != nullptr) panel->queueChanged(); };

    setSize (windowW, windowH);
    setCentreRelative (0.5f, 0.5f);
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        setTopLeftPosition (display->userArea.getCentreX() - windowW / 2, display->userArea.getCentreY() - windowH / 2);

    addToDesktop (juce::ComponentPeer::windowAppearsOnTaskbar);
    if (auto* peer = getPeer())
    {
        peer->setCurrentRenderingEngine (0);       // software: ventana con alfa por píxel
        applyBackdrop (peer->getNativeHandle());
        applyRoundedRegion (peer->getNativeHandle(), cornerRadius);
    }
    setVisible (true);
    refreshTrack();
    refreshState();
    startTimerHz (10);
}

MainComponent::~MainComponent()
{
    controller.onStateChanged = nullptr;
    controller.onTrackChanged = nullptr;
    controller.onQueueChanged = nullptr;
}

void MainComponent::showWindow()
{
    setVisible (true);
    if (auto* peer = getPeer())
    {
        peer->setMinimised (false);
        applyBackdrop (peer->getNativeHandle());
        applyRoundedRegion (peer->getNativeHandle(), cornerRadius);
    }
    toFront (true);
    startTimerHz (10);
    timerCallback();
}

void MainComponent::hideToTray()
{
    setVisible (false);
    stopTimer();                                    // oculto = cero repintados
}

void MainComponent::toggleVisibility()
{
    const auto* peer = getPeer();
    if (isVisible() && peer != nullptr && ! peer->isMinimised())
        hideToTray();
    else
        showWindow();
}

void MainComponent::userTriedToCloseWindow()
{
    juce::JUCEApplication::getInstance()->systemRequestedQuit();
}

void MainComponent::resized()
{
    auto place = [] (juce::Component& c, int cx, int cy, int w, int h) { c.setBounds (cx - w / 2, cy - h / 2, w, h); };

    place (closeButton, 22, 22, 18, 18);
    place (minimiseButton, 42, 22, 18, 18);
    place (trayButton, 62, 22, 18, 18);
    place (searchButton, 364, 22, 30, 30);
    place (menuButton, 398, 22, 24, 30);

    progress.setBounds (19, 385, 381, 20);          // pista visible de x=26 a x=393

    place (backButton, 81, 465, 41, 41);
    place (prevButton, 138, 465, 45, 45);
    place (playButton, 210, 465, 72, 72);
    place (nextButton, 281, 465, 45, 45);
    place (forwardButton, 338, 465, 41, 41);

    place (muteButton, 39, 531, 30, 30);
    volume.setBounds (52, 521, 100, 20);
    place (repeatButton, 324, 531, 72, 28);
    place (shuffleButton, 381, 531, 30, 30);
}

void MainComponent::rebuildStaticLayer()
{
    float scale = 1.f;
    if (auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
        scale = (float) display->scale;

    staticLayer = juce::Image (juce::Image::ARGB, juce::roundToInt (windowW * scale), juce::roundToInt (windowH * scale), true);
    juce::Graphics g (staticLayer);
    g.addTransform (juce::AffineTransform::scale (scale));

    const juce::Rectangle<float> window (0.f, 0.f, (float) windowW, (float) windowH);
    juce::Path shape;
    shape.addRoundedRectangle (window, (float) cornerRadius);
    g.reduceClipRegion (shape);

    // Cristal oscuro: la transparencia deja ver el blur de Windows
    g.fillAll (juce::Colour (0xc41e1d25));
    auto glow = [&g] (float x, float y, float r, juce::Colour colour)
    {
        g.setGradientFill (juce::ColourGradient (colour, x, y, colour.withAlpha (0.f), x + r, y, true));
        g.fillEllipse (x - r, y - r, 2.f * r, 2.f * r);
    };
    glow (40.f, 340.f, 170.f, juce::Colour (0x2a2f8a80));
    glow (310.f, 390.f, 170.f, juce::Colour (0x268a4a3a));
    glow (370.f, 190.f, 160.f, juce::Colour (0x265b4a9a));

    // Barra superior "Título — Artista"
    const bool has = controller.getCurrentIndex() >= 0;
    const auto& info = controller.getInfo();
    const juce::String title = has ? info.title : juce::String ("AuraPlayer");
    const juce::String artist = has ? info.artist : T8 ("Abre o arrastra tu música");

    juce::AttributedString header;
    header.setJustification (juce::Justification::centred);
    header.setWordWrap (juce::AttributedString::none);
    header.append (title.substring (0, 28), font (14.f), colours::text);
    header.append (T8 (" — ") + artist.substring (0, 18), font (14.f), colours::textDim);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (juce::Rectangle<int> (76, 8, 268, 28));
        header.draw (g, { 76.f, 8.f, 268.f, 28.f });
    }

    // Portada con resplandor lavanda
    juce::Path coverShape;
    coverShape.addRoundedRectangle (coverBounds, 16.f);
    juce::DropShadow (colours::accent.withAlpha (0.45f), 24, {}).drawForPath (g, coverShape);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (coverShape);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (cover, coverBounds, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
    }
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.strokePath (coverShape, juce::PathStrokeType (1.5f));

    g.setColour (colours::text);
    g.setFont (font (20.f, true));
    g.drawText (title, 24, 324, windowW - 48, 28, juce::Justification::centred, true);
    g.setColour (colours::textDim);
    g.setFont (font (14.f));
    g.drawText (artist, 24, 352, windowW - 48, 22, juce::Justification::centred, true);

    // Pie
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRect (0, 564, windowW, windowH - 564);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (0, 564, windowW, 1);

    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawRoundedRectangle (window.reduced (0.5f), (float) cornerRadius, 1.f);
}

juce::String MainComponent::footerText() const
{
    if (controller.getCurrentIndex() < 0)
        return T8 ("MP3 • FLAC • WAV • OGG • M4A");

    const auto& i = controller.getInfo();
    const auto dot = T8 ("   •   ");
    juce::String s = controller.getCurrentFile().getFileExtension().substring (1).toUpperCase();
    if (i.bitrate > 0)    s << dot << i.bitrate << "kbps";
    if (i.sampleRate > 0) s << dot << juce::String (i.sampleRate / 1000.0, 1) << " kHz";
    s << dot << (controller.isSaving() ? T8 ("Guardando…")
                 : controller.justSaved() ? T8 ("Guardado ✓")
                 : i.hasTags ? juce::String ("Saved Tags") : T8 ("Sin etiquetas"));
    return s;
}

void MainComponent::paint (juce::Graphics& g)
{
    g.drawImage (staticLayer, getLocalBounds().toFloat());

    const double duration = controller.engine.getDuration();
    g.setColour (colours::textDim);
    g.setFont (font (12.f));
    g.drawText (formatTime (progress.getValue() * duration), 26, 403, 80, 18, juce::Justification::centredLeft, false);
    g.drawText (formatTime (duration), 313, 403, 80, 18, juce::Justification::centredRight, false);
    g.drawText (footerText(), 10, 565, windowW - 20, 30, juce::Justification::centred, true);
}

void MainComponent::refreshTrack()
{
    const auto& info = controller.getInfo();
    cover = {};
    if (controller.getCurrentIndex() >= 0 && ! info.cover.isEmpty())
        cover = juce::ImageFileFormat::loadFrom (info.cover.getData(), info.cover.getSize());

    if (! cover.isValid())
        cover = makeDefaultCover (472);
    else if (cover.getWidth() > 800 || cover.getHeight() > 800)
    {
        const double k = 800.0 / juce::jmax (cover.getWidth(), cover.getHeight());
        cover = cover.rescaled (juce::roundToInt (cover.getWidth() * k), juce::roundToInt (cover.getHeight() * k),
                                juce::Graphics::highResamplingQuality);
    }

    progress.setValue (0.0, juce::dontSendNotification);
    rebuildStaticLayer();
    repaint();
    if (panel != nullptr)
        panel->queueChanged();
}

void MainComponent::refreshState()
{
    playButton.setIcon (controller.engine.isPlaying() ? Icon::pause : Icon::play);
    muteButton.setIcon (controller.isMuted() || controller.getVolume() <= 0.f ? Icon::muted : Icon::speaker);
    shuffleButton.setActive (controller.isShuffle());

    const auto mode = controller.getRepeat();
    repeatButton.setActive (mode != RepeatMode::off);
    repeatButton.setLabel (mode == RepeatMode::off ? T8 ("1 / ∞")
                           : mode == RepeatMode::once ? T8 ("1×") : T8 ("∞"));
    repaint (0, 564, windowW, windowH - 564);
}

void MainComponent::timerCallback()
{
    if (! isVisible())
        return;
    if (auto* peer = getPeer())
        if (peer->isMinimised())
            return;

    const double duration = controller.engine.getDuration();
    if (! progress.isMouseButtonDown() && duration > 0.0)
        progress.setValue (controller.engine.getPosition() / duration, juce::dontSendNotification);

    // Repintar solo cuando cambia el texto del tiempo
    const auto time = formatTime (progress.getValue() * duration) + formatTime (duration);
    if (time != shownTime)
    {
        shownTime = time;
        repaint (20, 403, windowW - 40, 18);
    }
}

void MainComponent::mouseDown (const juce::MouseEvent& e)
{
    dragging = e.y < 56;
    if (dragging)
        dragger.startDraggingComponent (this, e);
    grabKeyboardFocus();
}

void MainComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging)
        dragger.dragComponent (this, e, nullptr);
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && panel != nullptr) { closePanel(); return true; }
    if (key == juce::KeyPress::spaceKey) { controller.togglePlay(); return true; }
    if (key == juce::KeyPress::leftKey)  { controller.skip (-10.0); return true; }
    if (key == juce::KeyPress::rightKey) { controller.skip (10.0); return true; }
    if (key == juce::KeyPress ('o', juce::ModifierKeys::ctrlModifier, 0)) { chooseFiles (false); return true; }
    return false;
}

void MainComponent::filesDropped (const juce::StringArray& files, int, int)
{
    controller.addPaths (files, true);
}

void MainComponent::chooseFiles (bool folder)
{
    using Flags = juce::FileBrowserComponent;
    chooser = std::make_unique<juce::FileChooser> (folder ? T8 ("Elegir carpeta") : T8 ("Elegir canciones"),
                                                   juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   folder ? juce::String() : juce::String (supportedWildcard));
    const int flags = Flags::openMode | (folder ? Flags::canSelectDirectories
                                                : Flags::canSelectFiles | Flags::canSelectMultipleItems);
    chooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        juce::StringArray paths;
        for (const auto& f : fc.getResults())
            paths.add (f.getFullPathName());
        if (! paths.isEmpty())
            controller.addPaths (paths, true);
    });
}

void MainComponent::showOpenMenu()
{
    juce::PopupMenu menu;
    menu.addItem (T8 ("Abrir canciones…  (Ctrl+O)"), [this] { chooseFiles (false); });
    menu.addItem (T8 ("Abrir carpeta…"), [this] { chooseFiles (true); });
    menu.addSeparator();
    menu.addItem (T8 ("Buscar en la cola"), [this] { openPanel (makeQueuePanel (controller)); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&searchButton));
}

void MainComponent::showMainMenu()
{
    const bool has = controller.getCurrentIndex() >= 0;

    juce::PopupMenu speed;
    for (double v : { 0.5, 0.75, 1.0, 1.25, 1.5, 2.0 })
        speed.addItem (juce::String (v, 2) + "x", true, std::abs (controller.engine.getSpeed() - v) < 0.001,
                       [this, v] { controller.engine.setSpeed (v); if (panel != nullptr) closePanel(); });
    speed.addSeparator();
    speed.addItem (T8 ("Ajuste fino…"), [this] { openPanel (makeSpeedPanel (controller)); });

    juce::PopupMenu pitch;
    for (int v = 12; v >= -12; --v)
        pitch.addItem ((v > 0 ? "+" : "") + juce::String (v) + " st", true,
                       juce::roundToInt (controller.engine.getPitch()) == v,
                       [this, v] { controller.engine.setPitch (v); if (panel != nullptr) closePanel(); });

    juce::PopupMenu menu;
    menu.addSubMenu ("Velocidad", speed);
    menu.addSubMenu ("Pitch", pitch);
    menu.addItem ("Ecualizador", [this] { openPanel (makeEqualizerPanel (controller)); });
    menu.addSeparator();
    menu.addItem (T8 ("Editar etiquetas…"), has, false, [this] { openPanel (makeTagEditorPanel (controller)); });
    menu.addItem ("Propiedades", has, false, [this] { openPanel (makePropertiesPanel (controller)); });
    menu.addItem (T8 ("Cola de reproducción"), [this] { openPanel (makeQueuePanel (controller)); });
    menu.addSeparator();
    menu.addItem ("Ocultar en la bandeja", [this] { hideToTray(); });
    menu.addItem ("Salir", [] { juce::JUCEApplication::getInstance()->systemRequestedQuit(); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&menuButton));
}

void MainComponent::openPanel (std::unique_ptr<Panel> newPanel)
{
    panel = std::move (newPanel);
    panel->onClose = [this] { closePanel(); };
    addAndMakeVisible (*panel);
    panel->setBounds (10, 44, windowW - 20, windowH - 54);
}

void MainComponent::closePanel()
{
    panel.reset();
    grabKeyboardFocus();
}
}
