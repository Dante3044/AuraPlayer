#include "Panels.h"

namespace aura
{
Panel::Panel (const juce::String& title) : heading (title)
{
    addAndMakeVisible (closeButton);
    // El SafePointer se crea aquí: MSVC no resuelve bien "this" en una lambda anidada
    const juce::Component::SafePointer<Panel> safe (this);
    closeButton.onClick = [safe]
    {
        // Diferido: onClose destruye este panel
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr && safe->onClose)
                safe->onClose();
        });
    };
}

void Panel::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 14.f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 14.f, 1.f);
    g.setColour (colours::text);
    g.setFont (font (18.f, true));
    g.drawText (heading, 16, 12, getWidth() - 70, 28, juce::Justification::centredLeft, true);
}

void Panel::resized()
{
    closeButton.setBounds (getWidth() - 44, 12, 30, 28);
}

namespace
{
//==============================================================================
class QueuePanel final : public Panel, private juce::ListBoxModel
{
public:
    explicit QueuePanel (PlayerController& c) : Panel (T8 ("Cola de reproducción")), controller (c)
    {
        search.setTextToShowWhenEmpty (T8 ("Buscar en la cola…"), colours::textDim);
        search.onTextChange = [this] { queueChanged(); };
        addAndMakeVisible (search);
        list.setModel (this);
        list.setRowHeight (30);
        addAndMakeVisible (list);
        clear.onClick = [this] { controller.clearQueue(); };
        addAndMakeVisible (clear);
        queueChanged();
    }

    void queueChanged() override
    {
        rows.clear();
        const auto needle = search.getText().trim();
        for (int i = 0; i < controller.getQueue().size(); ++i)
            if (needle.isEmpty() || controller.getQueue()[i].getFileName().containsIgnoreCase (needle))
                rows.add (i);
        list.updateContent();
        list.repaint();
    }

    void resized() override
    {
        Panel::resized();
        auto area = content();
        search.setBounds (area.removeFromTop (30));
        clear.setBounds (area.removeFromBottom (30).removeFromRight (130));
        list.setBounds (area.reduced (0, 8));
    }

private:
    int getNumRows() override { return rows.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (! juce::isPositiveAndBelow (row, rows.size()))
            return;
        const int index = rows[row];
        if (selected)
        {
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRoundedRectangle (0.f, 1.f, (float) w, (float) h - 2.f, 6.f);
        }
        g.setColour (index == controller.getCurrentIndex() ? colours::accentLight : colours::text);
        g.setFont (font (14.f, index == controller.getCurrentIndex()));
        g.drawText (juce::String (index + 1) + ".  " + controller.getQueue()[index].getFileNameWithoutExtension(),
                    8, 0, w - 16, h, juce::Justification::centredLeft, true);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
    {
        if (juce::isPositiveAndBelow (row, rows.size()))
            controller.playIndex (rows[row]);
        list.repaint();
    }

    void deleteKeyPressed (int row) override
    {
        if (juce::isPositiveAndBelow (row, rows.size()))
            controller.removeIndex (rows[row]);
    }

    PlayerController& controller;
    juce::TextEditor search;
    juce::ListBox list;
    juce::TextButton clear { T8 ("Vaciar cola") };
    juce::Array<int> rows;
};

//==============================================================================
class EqualizerPanel final : public Panel
{
public:
    explicit EqualizerPanel (PlayerController& c) : Panel (T8 ("Ecualizador")), eq (c.engine.equalizer)
    {
        const char* names[] = { "31", "62", "125", "250", "500", "1k", "2k", "4k", "8k", "16k" };
        for (int i = 0; i < Equalizer::numBands; ++i)
        {
            auto& s = sliders[(size_t) i];
            s.setSliderStyle (juce::Slider::LinearVertical);
            s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s.setRange (-12.0, 12.0, 0.5);
            s.setValue (eq.getGain (i), juce::dontSendNotification);
            s.setDoubleClickReturnValue (true, 0.0);
            s.setPopupDisplayEnabled (true, true, this);
            s.setTextValueSuffix (" dB");
            s.onValueChange = [this, i] { eq.setGain (i, (float) sliders[(size_t) i].getValue()); };
            addAndMakeVisible (s);

            auto& l = labels[(size_t) i];
            l.setText (names[i], juce::dontSendNotification);
            l.setJustificationType (juce::Justification::centred);
            l.setFont (font (12.f));
            addAndMakeVisible (l);
        }

        presets.addItemList ({ "Plano", "Graves", "Agudos", "Voz", "Rock", T8 ("Electrónica") }, 1);
        presets.setTextWhenNothingSelected ("Presets");
        presets.onChange = [this] { applyPreset (presets.getSelectedItemIndex()); };
        addAndMakeVisible (presets);

        bypass.setToggleState (eq.isBypassed(), juce::dontSendNotification);
        bypass.onClick = [this] { eq.setBypass (bypass.getToggleState()); };
        addAndMakeVisible (bypass);
    }

    void resized() override
    {
        Panel::resized();
        auto area = content();
        auto top = area.removeFromTop (30);
        presets.setBounds (top.removeFromLeft (170));
        bypass.setBounds (top.removeFromRight (100));
        area.removeFromTop (16);
        auto names = area.removeFromBottom (22);
        const int w = area.getWidth() / Equalizer::numBands;
        for (int i = 0; i < Equalizer::numBands; ++i)
        {
            sliders[(size_t) i].setBounds (area.removeFromLeft (w));
            labels[(size_t) i].setBounds (names.removeFromLeft (w));
        }
    }

private:
    void applyPreset (int index)
    {
        static const float table[6][Equalizer::numBands] = {
            {  0,  0,  0,  0,  0,  0,  0,  0,  0,  0 },
            {  7,  6,  4,  2,  0,  0,  0,  0,  0,  0 },
            {  0,  0,  0,  0,  0,  1,  2,  4,  6,  7 },
            { -3, -2, -1,  1,  3,  4,  4,  2,  0, -1 },
            {  5,  4,  2, -1, -2, -1,  2,  4,  5,  5 },
            {  6,  5,  2,  0, -2,  1,  0,  2,  5,  6 } };
        if (index < 0 || index > 5)
            return;
        for (int i = 0; i < Equalizer::numBands; ++i)
            sliders[(size_t) i].setValue (table[index][i], juce::sendNotificationSync);
    }

    Equalizer& eq;
    std::array<juce::Slider, Equalizer::numBands> sliders;
    std::array<juce::Label, Equalizer::numBands> labels;
    juce::ComboBox presets;
    juce::ToggleButton bypass { "Bypass" };
};

//==============================================================================
class SpeedPanel final : public Panel
{
public:
    explicit SpeedPanel (PlayerController& c) : Panel (T8 ("Velocidad y tono")), engine (c.engine)
    {
        setup (speed, 0.5, 2.0, 0.05, engine.getSpeed(), "x");
        setup (pitch, -12.0, 12.0, 1.0, engine.getPitch(), " st");
        speed.setDoubleClickReturnValue (true, 1.0);
        pitch.setDoubleClickReturnValue (true, 0.0);
        speed.onValueChange = [this] { engine.setSpeed (speed.getValue()); };
        pitch.onValueChange = [this] { engine.setPitch (pitch.getValue()); };

        link.setToggleState (engine.getLinkPitch(), juce::dontSendNotification);
        link.onClick = [this] { engine.setLinkPitch (link.getToggleState()); };
        addAndMakeVisible (link);

        reset.onClick = [this]
        {
            speed.setValue (1.0);
            pitch.setValue (0.0);
            link.setToggleState (false, juce::sendNotificationSync);
            engine.setLinkPitch (false);
        };
        addAndMakeVisible (reset);
        speedLabel.setText ("Velocidad", juce::dontSendNotification);
        pitchLabel.setText ("Tono (semitonos)", juce::dontSendNotification);
        addAndMakeVisible (speedLabel);
        addAndMakeVisible (pitchLabel);
    }

    void resized() override
    {
        Panel::resized();
        auto area = content();
        speedLabel.setBounds (area.removeFromTop (26));
        speed.setBounds (area.removeFromTop (36));
        area.removeFromTop (18);
        pitchLabel.setBounds (area.removeFromTop (26));
        pitch.setBounds (area.removeFromTop (36));
        area.removeFromTop (18);
        link.setBounds (area.removeFromTop (30));
        area.removeFromTop (18);
        reset.setBounds (area.removeFromTop (32).removeFromLeft (130));
    }

private:
    void setup (juce::Slider& s, double lo, double hi, double step, double value, const juce::String& suffix)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, true, 64, 24);
        s.setColour (juce::Slider::textBoxTextColourId, colours::text);
        s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setRange (lo, hi, step);
        s.setValue (value, juce::dontSendNotification);
        s.setTextValueSuffix (suffix);
        s.updateText();
        addAndMakeVisible (s);
    }

    AudioEngine& engine;
    juce::Slider speed, pitch;
    juce::Label speedLabel, pitchLabel;
    juce::ToggleButton link { T8 ("Enlazar tono a la velocidad (tipo vinilo)") };
    juce::TextButton reset { "Restablecer" };
};

//==============================================================================
class PropertiesPanel final : public Panel
{
public:
    explicit PropertiesPanel (PlayerController& c) : Panel (T8 ("Propiedades")), controller (c)
    {
        text.setMultiLine (true);
        text.setReadOnly (true);
        text.setCaretVisible (false);
        addAndMakeVisible (text);
        queueChanged();
    }

    void queueChanged() override
    {
        const auto file = controller.getCurrentFile();
        const auto& i = controller.getInfo();
        if (! file.existsAsFile())
        {
            text.setText (T8 ("No hay ningún archivo cargado."));
            return;
        }
        juce::String s;
        s << T8 ("Ruta:\n") << file.getFullPathName() << "\n\n"
          << "Formato: " << file.getFileExtension().substring (1).toUpperCase() << "\n"
          << "Bitrate: " << i.bitrate << " kbps\n"
          << "Frecuencia de muestreo: " << i.sampleRate << " Hz\n"
          << "Canales: " << i.channels << "\n"
          << T8 ("Duración: ") << formatTime (i.duration) << "\n"
          << T8 ("Tamaño: ") << juce::File::descriptionOfSizeInBytes (file.getSize()) << "\n"
          << "Modificado: " << file.getLastModificationTime().toString (true, true) << "\n"
          << "Solo lectura: " << (file.hasWriteAccess() ? "No" : T8 ("Sí")) << "\n\n"
          << T8 ("Álbum: ") << i.album << "\n"
          << T8 ("Año: ") << i.year << "\n"
          << T8 ("Género: ") << i.genre << "\n";
        if (i.lyrics.isNotEmpty())
            s << "\nLetra:\n" << i.lyrics;
        text.setText (s);
    }

    void resized() override
    {
        Panel::resized();
        text.setBounds (content());
    }

private:
    PlayerController& controller;
    juce::TextEditor text;
};

//==============================================================================
class TagEditorPanel final : public Panel
{
public:
    explicit TagEditorPanel (PlayerController& c)
        : Panel (T8 ("Editar etiquetas")), controller (c), file (c.getCurrentFile())
    {
        const auto& i = c.getInfo();
        const auto raw = TagService::read (file);
        const juce::String values[] = { raw.hasTags ? raw.title : juce::String(), raw.hasTags ? i.artist : juce::String(),
                                        raw.album, raw.year, raw.genre };
        const char* names[] = { "Título", "Artista", "Álbum", "Año", "Género" };

        for (int n = 0; n < 5; ++n)
        {
            labels[(size_t) n].setText (T8 (names[n]), juce::dontSendNotification);
            fields[(size_t) n].setText (values[n], false);
            addAndMakeVisible (labels[(size_t) n]);
            addAndMakeVisible (fields[(size_t) n]);
        }
        if (fields[1].getText() == T8 ("Artista desconocido"))
            fields[1].clear();

        lyricsLabel.setText ("Letra", juce::dontSendNotification);
        lyrics.setMultiLine (true);
        lyrics.setReturnKeyStartsNewLine (true);
        lyrics.setText (raw.lyrics, false);
        addAndMakeVisible (lyricsLabel);
        addAndMakeVisible (lyrics);

        preview = juce::ImageFileFormat::loadFrom (raw.cover.getData(), raw.cover.getSize());
        changeImage.onClick = [this] { pickImage(); };
        removeImage.onClick = [this]
        {
            edit.changeCover = true;
            edit.cover.reset();
            preview = {};
            repaint();
        };
        save.onClick = [this] { commit(); };
        addAndMakeVisible (changeImage);
        addAndMakeVisible (removeImage);
        addAndMakeVisible (save);
    }

    void paint (juce::Graphics& g) override
    {
        Panel::paint (g);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (imageArea);
        if (preview.isValid())
            g.drawImage (preview, imageArea.toFloat(), juce::RectanglePlacement::centred);
        else
        {
            g.setColour (colours::textDim);
            g.setFont (font (13.f));
            g.drawText ("Sin portada", imageArea, juce::Justification::centred, false);
        }
    }

    void resized() override
    {
        Panel::resized();
        auto area = content();
        auto top = area.removeFromTop (84);
        imageArea = top.removeFromLeft (84);
        top.removeFromLeft (12);
        changeImage.setBounds (top.removeFromTop (36).removeFromLeft (170).reduced (0, 3));
        removeImage.setBounds (top.removeFromTop (36).removeFromLeft (170).reduced (0, 3));
        area.removeFromTop (10);
        for (size_t n = 0; n < 5; ++n)
        {
            auto row = area.removeFromTop (32);
            labels[n].setBounds (row.removeFromLeft (70));
            fields[n].setBounds (row.reduced (0, 2));
        }
        save.setBounds (area.removeFromBottom (34));
        area.removeFromBottom (8);
        lyricsLabel.setBounds (area.removeFromTop (22));
        lyrics.setBounds (area);
    }

private:
    void pickImage()
    {
        chooser = std::make_unique<juce::FileChooser> ("Elegir portada", juce::File(), "*.jpg;*.jpeg;*.png");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
        {
            const auto picked = fc.getResult();
            if (! picked.existsAsFile())
                return;
            juce::MemoryBlock data;
            if (picked.getSize() > 10 * 1024 * 1024 || ! picked.loadFileAsData (data))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Portada",
                                                        T8 ("La imagen no se puede leer o supera 10 MB."));
                return;
            }
            const auto image = juce::ImageFileFormat::loadFrom (data.getData(), data.getSize());
            if (! image.isValid())
                return;
            preview = image;
            edit.changeCover = true;
            edit.cover = data;
            edit.coverMime = picked.hasFileExtension ("png") ? "image/png" : "image/jpeg";
            repaint();
        });
    }

    void commit()
    {
        edit.title  = fields[0].getText().trim();
        edit.artist = fields[1].getText().trim();
        edit.album  = fields[2].getText().trim();
        edit.year   = fields[3].getText().trim();
        edit.genre  = fields[4].getText().trim();
        edit.lyrics = lyrics.getText();
        save.setEnabled (false);
        save.setButtonText (T8 ("Guardando…"));

        controller.saveTags (file, edit, [safe = juce::Component::SafePointer<TagEditorPanel> (this)] (SaveResult r)
        {
            if (! r.ok || r.message.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (r.ok ? juce::MessageBoxIconType::InfoIcon
                                                             : juce::MessageBoxIconType::WarningIcon,
                                                        r.ok ? "Guardado con avisos" : "No se pudo guardar", r.message);
            if (safe != nullptr)
            {
                safe->save.setEnabled (true);
                safe->save.setButtonText (r.ok ? T8 ("Guardado ✓") : T8 ("Guardar en el archivo"));
            }
        });
    }

    PlayerController& controller;
    const juce::File file;              // se edita este archivo aunque cambie la canción
    TagEdit edit;
    juce::Image preview;
    juce::Rectangle<int> imageArea;
    std::array<juce::Label, 5> labels;
    std::array<juce::TextEditor, 5> fields;
    juce::Label lyricsLabel;
    juce::TextEditor lyrics;
    juce::TextButton changeImage { T8 ("Cambiar portada…") }, removeImage { "Quitar portada" },
                     save { T8 ("Guardar en el archivo") };
    std::unique_ptr<juce::FileChooser> chooser;
};
}

std::unique_ptr<Panel> makeQueuePanel (PlayerController& c)      { return std::make_unique<QueuePanel> (c); }
std::unique_ptr<Panel> makeEqualizerPanel (PlayerController& c)  { return std::make_unique<EqualizerPanel> (c); }
std::unique_ptr<Panel> makeSpeedPanel (PlayerController& c)      { return std::make_unique<SpeedPanel> (c); }
std::unique_ptr<Panel> makePropertiesPanel (PlayerController& c) { return std::make_unique<PropertiesPanel> (c); }
std::unique_ptr<Panel> makeTagEditorPanel (PlayerController& c)  { return std::make_unique<TagEditorPanel> (c); }
}
