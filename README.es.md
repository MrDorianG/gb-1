# GB-1

[English](README.md) · **Español**

**Pianos eléctricos, pads y bajos con movimiento. Gratis.**

GB-1 es un sinte con dos motores FM de seis operadores, lado A y lado B. Tocás un sonido en cada lado, los separás con el paneo y les das forma con macros, modulación y efectos. Abre cartuchos de DX7. VST3 y programa independiente, para Windows de 64 bits.

![GB-1, pestaña Main](docs/imagenes/main.png)

## Qué trae

- **Sonidos listos para tocar.** 64 performances de Garyware, con macros con nombre, y tres cartuchos con 96 voces: GB-1 Factory, GB-1 Digital 90 y GB-1 Oddities.
- **Dos lados de 16 voces cada uno.** Con **Dual** suenan juntos; con **Split** se reparten el teclado. Cada lado tiene su volumen, paneo, desafinación, transposición, mono y glide.
- **Modulación que se arrastra.** Cuatro macros, cuatro LFO, dos envolventes y dos generadores al azar, además de velocity, teclado, azar por nota, rueda de modulación y aftertouch. Soltás una fuente sobre una perilla, o usás la Matrix.
- **LFO que se dibujan.** Empezás con las formas básicas, usás una de las 12 ya hechas o dibujás la tuya.
- **Seis lugares y once efectos.** Chorus, Phaser, Flanger, Tremolo, Drive, EQ, Compressor, Filter, Delay, Reverb y Crush. Cada lugar procesa A, B o los dos.
- **Edición completa de la voz.** Todos los parámetros del DX7 en una página, con envolventes que se arrastran, deshacer y copiar de un lado al otro.
- **Tus propios cartuchos.** Creás bancos `.syx` de 32 voces y guardás en ellos.

![Pestaña Edit: los seis operadores de un lado](docs/imagenes/edit.png)

![Pestaña Matrix: todas las modulaciones en una lista](docs/imagenes/matrix.png)

![Pestaña Effects](docs/imagenes/effects.png)

## Instalar

1. Bajá el ZIP desde [Releases](../../releases) y descomprimilo.
2. Cerrá tu DAW y copiá `GB-1.vst3` a `C:\Program Files\Common Files\VST3`.
3. Abrí tu DAW y volvé a buscar plugins. En FL Studio: **Options → Manage plugins → Find plugins**.

`GB-1.exe` es el programa independiente y no necesita instalación. La placa de sonido y el teclado MIDI se eligen en **Options → Audio/MIDI Settings**.

GB-1 no está firmado, así que Windows puede mostrar un aviso la primera vez que lo abrís.

**Desinstalar:** borrá `GB-1.vst3` y `GB-1.exe`. Tus sonidos quedan en las carpetas de abajo.

## Primeros pasos

1. Tocá la pantalla crema de arriba para ver las performances.
2. Mové los cuatro macros, abajo a la izquierda. El nombre dice qué hace cada uno.
3. Con **Presets**, debajo de A o de B, cambiás la voz de ese lado.
4. Con **Save** guardás tu versión.

| Qué | Dónde se guarda |
|---|---|
| Performances | `%APPDATA%\Garyware\GB-1 Performances` |
| Voces | `%APPDATA%\Garyware\GB-1 Voices` |
| Formas de LFO | `%APPDATA%\Garyware\GB-1 Shapes` |
| Cartuchos nuevos | La carpeta del último cartucho que abriste, o `GB-1 Cartridges` en Documentos |

**Manual (PDF, 23 páginas):** [español](https://github.com/MrDorianG/gb-1/releases/download/v0.9.0/GB-1-Manual-ES.pdf) · [inglés](https://github.com/MrDorianG/gb-1/releases/download/v0.9.0/GB-1-Manual-EN.pdf). Cada pantalla, cada efecto y cada perilla, con fotos.

## Para tener en cuenta

- Probado en Windows 11 con FL Studio 20 y REAPER 7. Puede andar en otros DAW, pero no se probó. No hay versión para macOS ni Linux.
- Sin modulación ni efectos, las pruebas comprueban que cada lado suene igual que Dexed 1.1.1, con dos diferencias a propósito. El feedback de los algoritmos 4, 6 y 32 llega hasta ruido, así que con el mismo valor suena más áspero. Y con el Sync de los osciladores prendido, cada nota arranca la onda de cero, así que las notas repetidas pegan igual. No se comparó con un DX7 real.
- Sin microafinación ni envío de SysEx a equipos.

¿Encontraste una falla? [Abrí un issue](../../issues) con tu DAW, tu versión de Windows y los pasos para repetirla.

## Compilar

Hace falta Visual Studio 2022 con C++, CMake 3.22 o posterior y Git. Desde la carpeta del proyecto:

```
git clone --branch 7.0.10 --depth 1 https://github.com/juce-framework/JUCE.git terceros/JUCE
cmake -S plugin -B build/plugin
cmake --build build/plugin --config Release --target GB1_VST3 GB1_Standalone
```

El motor se compila y se prueba sin JUCE. Con una copia de Dexed 1.1.1 (commit `c314161`) en `referencia/dexed`, las pruebas también comparan los dos motores:

```
cmake -S motor -B build/motor
cmake --build build/motor --config Release
ctest --test-dir build/motor -C Release --output-on-failure
```

Lo aprendido en cada etapa está en [`docs/`](docs/).

## Créditos

Idea, dirección del diseño y pruebas de Gary. Sonidos de Garyware. Hecho sobre el trabajo de código abierto de abajo.

- **Motor FM:** [Dexed](https://github.com/asb2m10/dexed), de Pascal Gauthier y colaboradores, GPL v3. Su motor sale de [music-synthesizer-for-android](https://github.com/google/music-synthesizer-for-android), de Google, [Apache 2.0](motor/dexed/LICENSE-APACHE.txt). [Cambios](motor/dexed/LEEME.md).
- **Base del plugin:** [JUCE](https://juce.com) 7.0.10, usado bajo GPL v3. El Phaser sigue su diseño.
- **Chorus y Reverb:** adaptados de [Rings y Clouds](https://github.com/pichenettes/eurorack), de Emilie Gillet (Mutable Instruments), MIT. El aviso completo está en [`cadena.cpp`](motor/src/cadena.cpp).
- **Compressor:** adaptado de [Vital](https://github.com/mtytel/vital), de Matt Tytel, GPL v3.
- **Flanger:** adaptado de [sst-effects](https://github.com/surge-synthesizer/sst-effects), del equipo de Surge Synth, GPL v3.
- **Drive y Filter:** [sst-waveshapers](https://github.com/surge-synthesizer/sst-waveshapers), [sst-filters](https://github.com/surge-synthesizer/sst-filters) y [sst-basic-blocks](https://github.com/surge-synthesizer/sst-basic-blocks), del equipo de Surge Synth, GPL v3.
- **Letra:** [Barlow](https://github.com/jpt/barlow), de Jeremy Tribby, [SIL OFL 1.1](plugin/fuentes/OFL.txt).

## Licencia

GB-1 es software libre bajo la [GNU GPL v3](LICENSE).

GB-1 es un proyecto independiente de Garyware, sin relación con Yamaha Corporation ni con los autores nombrados arriba, y sin su respaldo. DX7 se nombra sólo para describir el formato de los cartuchos y el tipo de síntesis.
