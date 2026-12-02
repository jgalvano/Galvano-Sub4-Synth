# Galvano Sub4 Synth

Sintetizador sustractivo VST3 (y AU en macOS) para Ableton Live, de 4 osciladores, inspirado en la arquitectura del Sylenth1. No usa su código, sus muestras ni su interfaz.

## Cómo obtener el plugin

Un VST3 es un binario compilado, distinto para Windows y macOS. Este proyecto está listo para compilarse solo en GitHub, sin instalar nada en tu computadora:

1. Crea un repositorio nuevo en GitHub y sube el contenido de esta carpeta (incluida `.github`).
2. Entra a la pestaña **Actions**. La compilación arranca sola con el primer envío y tarda unos 10 a 15 minutos.
3. Al terminar, abre la ejecución y descarga el artefacto de tu sistema:
   - `Galvano-Sub4-Synth-Windows`
   - `Galvano-Sub4-Synth-macOS`

Si prefieres compilar en tu máquina: instala CMake 3.22 o superior y un compilador (Visual Studio 2022 en Windows, Xcode en macOS) y corre

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

El plugin queda en `build/GalvanoSub4_artefacts/Release/VST3/`. JUCE se descarga solo la primera vez.

## Instalación

**Windows**: copia la carpeta `Galvano Sub4 Synth.vst3` a `C:\Program Files\Common Files\VST3\`.

**macOS**: copia `Galvano Sub4 Synth.vst3` a `/Library/Audio/Plug-Ins/VST3/` y, si quieres el formato AU, `Galvano Sub4 Synth.component` a `/Library/Audio/Plug-Ins/Components/`. Si macOS bloquea el plugin por venir de internet, ejecuta en Terminal:

```
xattr -cr "/Library/Audio/Plug-Ins/VST3/Galvano Sub4 Synth.vst3"
```

## Uso en Ableton Live

1. En **Preferencias > Plug-ins**, activa **Usar carpetas de plug-ins VST3** y pulsa **Rescan**. En Windows, la carpeta del sistema se lee sola.
2. Busca **Galvano Sub4 Synth** en **Plug-ins** del navegador y arrástralo a una pista MIDI.
3. Requiere Live 11 o posterior, que son las versiones con soporte VST3.

## Qué incluye

- 4 osciladores (A1, A2, B1, B2) con onda sierra, cuadrada, triángulo, seno o ruido, octava, semitono, afinación fina y unísono de hasta 8 voces con detune y apertura estéreo.
- 2 filtros (uno por parte) de paso bajo 12 y 24 dB, paso alto, paso banda y notch, con corte, resonancia, seguimiento de teclado y cantidad de envolvente.
- 2 envolventes ADSR (volumen y modulación) y 2 LFO que mueven corte, tono o volumen.
- Modo polifónico de 8 voces, mono y legato, con portamento.
- Arpegiador sincronizado al tempo del proyecto, con 5 patrones y hasta 4 octavas.
- Distorsión, phaser, chorus, ecualizador de 3 bandas, delay, reverb, compresor y limitador.
- 8 presets, pitch bend, rueda de modulación (CC1) y pedal de sustain (CC64).
- Los 88 parámetros se pueden automatizar desde Live.
- La ventana se puede redimensionar arrastrando la esquina.

## Estructura

- `Source/Sub4Engine.h`: motor de audio en C++ puro, sin dependencias.
- `Source/ParamDefs.h`: lista única de parámetros y presets.
- `Source/PluginProcessor.*` y `PluginEditor.*`: envoltura JUCE y interfaz.
- `Tests/`: pruebas del motor (`engine_test.cpp`) y del procesador completo (`processor_test.cpp`, con `-DSUB4_BUILD_TESTS=ON`).

## Licencia de JUCE

El proyecto usa JUCE 8. Si vas a distribuir o vender el plugin, revisa las condiciones de licencia de JUCE (AGPLv3 o licencia comercial) en https://juce.com/juce-8-licence/. Para uso propio no hay restricción.
