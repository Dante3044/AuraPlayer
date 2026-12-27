# AuraPlayer

Reproductor de música para Windows 10/11 (x64) en C++17 + JUCE, compilado en GitHub Actions.

## Árbol del proyecto

```
AuraPlayer/
├── .github/workflows/build.yml
├── .gitignore
├── CMakeLists.txt
├── README.md
└── src/
    ├── Main.cpp                  Arranque, instancia única
    ├── Common.h
    ├── audio/
    │   ├── Decoder.h/.cpp        JUCE (MP3/FLAC/WAV/OGG) y Media Foundation (M4A)
    │   ├── Equalizer.h           10 bandas + bypass
    │   └── AudioEngine.h/.cpp    Hilo DSP, FIFO y salida de audio
    ├── model/
    │   ├── PlayerController.h/.cpp  Cola, repetición, shuffle, ajustes
    │   └── TagService.h/.cpp        Lectura y escritura segura con TagLib
    ├── platform/
    │   ├── WindowEffects.h/.cpp  Blur / Acrylic y esquinas redondeadas
    │   └── TrayIcon.h            Bandeja del sistema
    └── ui/
        ├── Theme.h/.cpp          Colores, iconos vectoriales, sliders
        ├── Panels.h/.cpp         Cola, EQ, velocidad/tono, propiedades, etiquetas
        └── MainComponent.h/.cpp  Ventana principal
```

## Librerías

| Función | Librería |
|---|---|
| UI, salida de audio, bandeja | JUCE 8.0.14 |
| Decodificación M4A/AAC | Media Foundation (incluida en Windows) |
| Velocidad y pitch independientes | SoundTouch 2.4.1 |
| Etiquetas, portada, letra | TagLib 2.3.2 |
| Blur | `SetWindowCompositionAttribute` (user32) |

Sobre el blur: en Windows 11 se usa Acrylic y en Windows 10 Blur Behind. No se usa Mica,
porque no funciona con ventanas sin marco y transparencia por píxel. La API es no
documentada: si Windows la cambia o "Efectos de transparencia" está desactivado, la
ventana se ve oscura sin desenfoque.

## Compilar en GitHub

1. Crea un repositorio nuevo en https://github.com/new (vacío, sin README).
2. Descomprime el ZIP. En el repositorio pulsa **uploading an existing file** y arrastra
   el CONTENIDO de la carpeta `AuraPlayer` (no la carpeta en sí). **Commit changes**.
3. Comprueba que existe `.github/workflows/build.yml`. Si no subió, usa **Add file →
   Create new file**, escribe esa ruta como nombre y pega el contenido del archivo.
4. Pestaña **Actions → Build AuraPlayer (Windows)**. Arranca sola con el commit; si no,
   **Run workflow**.
5. Al terminar en verde, abre la ejecución y descarga **AuraPlayer-windows-x64** en
   **Artifacts**. Descomprime y ejecuta `AuraPlayer.exe`.

El `.exe` no está firmado: SmartScreen puede avisar (**Más información → Ejecutar de todas formas**).
Si la compilación falla, copia las líneas con `error` del paso en rojo.

## Uso

- Puntos de la izquierda: cerrar, minimizar, ocultar en la bandeja.
- Repetición: apagado → **1×** (la canción actual se repite una vez) → **∞** (la canción actual en bucle).
- Cola: doble clic reproduce, `Supr` quita.
- Teclado: `Espacio` play/pausa, `←/→` ±10 s, `Ctrl+O` abrir, `Esc` cerrar panel.
- Doble clic en un slider de EQ, velocidad o tono lo restablece.

## Licencias

JUCE (AGPLv3 o licencia comercial/gratuita de JUCE), TagLib (LGPL/MPL) y SoundTouch (LGPL 2.1).
Para uso personal no hay que hacer nada; si distribuyes el programa, revisa sus condiciones.
