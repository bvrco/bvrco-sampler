# bvrco sampler (VST3, JUCE)

Por [bvrco](https://bvrco.netlify.app). Interfaz en negro y rojo con la identidad de bvrco.

Plugin VST3 para Windows 10/11 con tres funciones: descargar audio desde un enlace, detectar BPM y tonalidad, y arrastrar el WAV al Playlist de FL Studio.

## Estado honesto

El código está completo, pero **no ha sido compilado ni probado en Windows/FL Studio** (se escribió en un entorno Linux sin red). Compílalo con los pasos de abajo y prueba cada función. Si algo falla al compilar o al arrastrar, pásame el error exacto y lo corrijo.

## Compilar

Requisitos: Windows 10/11, Visual Studio 2022 (carga de trabajo "Desarrollo para escritorio con C++"), CMake 3.22+, Git.

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target BvrcoSampler_VST3
```

JUCE 8.0.4 se descarga solo. El resultado queda en:
`build\BvrcoSampler_artefacts\Release\VST3\bvrco sampler.vst3`

Sin Visual Studio: sube la carpeta a un repositorio de GitHub; el workflow `.github/workflows/build.yml` compila el VST3 y lo ofrece como artefacto descargable.

## Instalar

1. Copia `bvrco sampler.vst3` a `C:\Program Files\Common Files\VST3\`.
2. Ejecuta `scripts\install_dependencies.ps1` (PowerShell). Descarga `yt-dlp.exe` y `ffmpeg.exe` a `%APPDATA%\bvrcoSampler\bin`.
3. En FL Studio: Options > Manage plugins > Find installed plugins. Búscalo como efecto (Mixer) en "bvrco" > "bvrco sampler".

## Uso

1. Pega el enlace (botón PASTE si Ctrl+V no funciona dentro de FL) y pulsa DOWNLOAD.
2. Se descarga, se convierte a WAV y se analiza automáticamente (BPM, Key, Scale, confianza).
3. RE-ANALYZE repite el análisis.
4. Arrastra el área DRAG TO FL STUDIO hasta el Playlist. Alternativa: clic derecho en el área para abrir la carpeta del archivo y arrastrarlo desde el Explorador.

Los WAV se guardan en `%APPDATA%\bvrcoSampler\Downloads\<fecha>\` y el plugin **nunca los borra**, de modo que siguen existiendo al reabrir el proyecto. La ruta, el BPM y la Key se guardan dentro del proyecto de FL.

## Aviso legal

El plugin usa yt-dlp y no evade DRM ni protecciones. Las condiciones de servicio de YouTube y otras plataformas restringen descargar contenido fuera de las funciones que ofrecen. Úsalo solo con material propio, con licencia, dominio público o Creative Commons.

## Notas técnicas

- BPM: flujo espectral + autocorrelación con peine armónico (60-200 BPM). Puede haber confusión de mitad/doble tempo en algunas pistas.
- Key: cromagrama + perfiles Krumhansl-Schmuckler. Mayor y su relativa menor se confunden con facilidad; revisa la confianza.
- Descarga: yt-dlp en un hilo aparte, con progreso en vivo.
- Arrastre: `DragAndDropContainer::performExternalDragDropOfFiles` (arrastre nativo de archivos de Windows).
- Calidad: 16-bit/44.1, 24-bit/44.1 o 24-bit/48.

## Interfaz

- `Source/BvrcoLookAndFeel.h`: paleta de marca (negro `#09090c` + rojo `#e5132b`), tipografías y estilo de botones, menús y campos. Para cambiar un color, edita el bloque `namespace bvr` al inicio.
- `Source/PluginEditor.h`: diseño de la ventana (600 × 600).
- `Resources/fonts/`: Space Grotesk y JetBrains Mono, incrustadas en el plugin (licencia SIL OFL, ver `OFL-*.txt`).
