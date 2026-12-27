#include "TagService.h"

#include <fileref.h>
#include <tpropertymap.h>
#include <tvariant.h>
#include <windows.h>

namespace aura
{
namespace
{
    juce::String toJuce (const TagLib::String& s) { return juce::String::fromUTF8 (s.to8Bit (true).c_str()); }
    TagLib::String toTag (const juce::String& s)  { return TagLib::String (s.toRawUTF8(), TagLib::String::UTF8); }

    void setProperty (TagLib::PropertyMap& map, const char* key, const juce::String& value)
    {
        if (value.isEmpty())
            map.erase (key);
        else
            map.replace (key, TagLib::StringList (toTag (value)));
    }
}

TrackInfo TagService::read (const juce::File& file)
{
    TrackInfo info;
    const auto path = file.getFullPathName();
    TagLib::FileRef ref (path.toWideCharPointer());

    if (! ref.isNull())
    {
        info.readable = true;
        const auto props = ref.properties();
        auto get = [&props] (const char* key) { return toJuce (props.value (key).toString (", ")); };

        info.title  = get ("TITLE");
        info.artist = get ("ARTIST");
        info.album  = get ("ALBUM");
        info.year   = get ("DATE");
        info.genre  = get ("GENRE");
        info.lyrics = get ("LYRICS");
        info.hasTags = ! props.isEmpty();

        for (const auto& picture : ref.complexProperties ("PICTURE"))
        {
            const auto data = picture.value ("data").toByteVector();
            if (data.isEmpty())
                continue;
            const bool front = toJuce (picture.value ("pictureType").toString()) == "Front Cover";
            if (info.cover.isEmpty() || front)
            {
                info.cover.replaceAll (data.data(), data.size());
                info.coverMime = toJuce (picture.value ("mimeType").toString());
            }
            info.hasTags = true;
            if (front)
                break;
        }

        if (auto* audio = ref.audioProperties())
        {
            info.bitrate = audio->bitrate();
            info.sampleRate = audio->sampleRate();
            info.channels = audio->channels();
            info.duration = audio->lengthInMilliseconds() / 1000.0;
        }
    }

    if (info.title.isEmpty())  info.title = file.getFileNameWithoutExtension();
    if (info.artist.isEmpty()) info.artist = T8 ("Artista desconocido");
    return info;
}

SaveResult TagService::write (const juce::File& file, const TagEdit& edit)
{
    if (! file.existsAsFile())
        return { false, T8 ("El archivo ya no existe.") };

    const auto path = file.getFullPathName();
    const DWORD attributes = GetFileAttributesW (path.toWideCharPointer());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_READONLY) != 0)
        return { false, T8 ("El archivo es de solo lectura. Quita esa propiedad y vuelve a intentarlo.") };

    const auto temp = file.getSiblingFile ("aura_tmp_" + juce::Uuid().toString() + file.getFileExtension());
    struct Cleanup { juce::File f; ~Cleanup() { if (f.existsAsFile()) f.deleteFile(); } } cleanup { temp };

    if (! file.copyFileTo (temp))
        return { false, T8 ("No se pudo crear la copia de seguridad (¿carpeta protegida o disco lleno?).") };

    juce::StringArray warnings;
    int originalLength = 0;
    const auto tempPath = temp.getFullPathName();
    {
        TagLib::FileRef ref (tempPath.toWideCharPointer());
        if (ref.isNull())
            return { false, T8 ("El formato no se reconoce o el archivo está dañado. No se modificó nada.") };
        if (ref.audioProperties() != nullptr)
            originalLength = ref.audioProperties()->lengthInMilliseconds();

        auto props = ref.properties();
        setProperty (props, "TITLE", edit.title);
        setProperty (props, "ARTIST", edit.artist);
        setProperty (props, "ALBUM", edit.album);
        setProperty (props, "DATE", edit.year);
        setProperty (props, "GENRE", edit.genre);
        setProperty (props, "LYRICS", edit.lyrics);
        const auto rejected = ref.setProperties (props);

        for (const char* key : { "TITLE", "ARTIST", "ALBUM", "DATE", "GENRE", "LYRICS" })
            if (rejected.contains (key))
                warnings.add (T8 ("Este formato no admite el campo ") + key + ".");

        if (edit.changeCover)
        {
            TagLib::List<TagLib::VariantMap> pictures;
            if (! edit.cover.isEmpty())
            {
                TagLib::VariantMap picture;
                picture.insert ("data", TagLib::ByteVector (static_cast<const char*> (edit.cover.getData()),
                                                            (unsigned int) edit.cover.getSize()));
                picture.insert ("mimeType", toTag (edit.coverMime));
                picture.insert ("pictureType", TagLib::String ("Front Cover"));
                picture.insert ("description", TagLib::String());
                pictures.append (picture);
            }
            if (! ref.setComplexProperties ("PICTURE", pictures) && ! edit.cover.isEmpty())
                warnings.add (T8 ("Este formato no admite portada incrustada."));
        }

        if (! ref.save())
            return { false, T8 ("TagLib no pudo guardar. El archivo original está intacto.") };
    }

    {
        TagLib::FileRef check (tempPath.toWideCharPointer());
        if (check.isNull() || check.audioProperties() == nullptr
            || std::abs (check.audioProperties()->lengthInMilliseconds() - originalLength) > 1000)
            return { false, T8 ("La verificación falló. El archivo original está intacto.") };
    }

    if (! ReplaceFileW (path.toWideCharPointer(), tempPath.toWideCharPointer(), nullptr,
                        REPLACEFILE_IGNORE_MERGE_ERRORS, nullptr, nullptr))
        return { false, T8 ("Otro programa está usando el archivo. No se modificó nada.") };

    if (file.hasFileExtension ("wav"))
        warnings.add (T8 ("Aviso WAV: las etiquetas se guardaron, pero muchos programas ignoran la portada y la letra en WAV."));

    return { true, warnings.joinIntoString ("\n") };
}
}
