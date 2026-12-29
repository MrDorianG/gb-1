# GB-1

**English** · [Español](README.es.md)

**Electric pianos, pads and basses that move. Free.**

GB-1 is a synth with two 6-operator FM engines, side A and side B. Play one sound on each side, pan them apart, and shape both with macros, modulation and effects. It loads DX7 cartridges. VST3 and standalone, for 64-bit Windows.

![GB-1, Main tab](docs/imagenes/main.png)

## What's inside

- **Sounds ready to play.** 64 performances by Garyware with named macros, plus three cartridges with 96 voices: GB-1 Factory, GB-1 Digital 90 and GB-1 Oddities.
- **Two sides, 16 voices each.** Layer them with **Dual**, or divide the keyboard with **Split**. Each side has its own volume, pan, detune, transpose, mono and glide.
- **Modulation by drag and drop.** Four macros, four LFOs, two envelopes and two random generators, plus velocity, keyboard, per-note random, mod wheel and aftertouch. Drop a source on a knob, or use the Matrix.
- **LFOs you can draw.** Start from the basic shapes, use one of the 12 ready-made ones, or draw your own.
- **Six effect slots, eleven effects.** Chorus, Phaser, Flanger, Tremolo, Drive, EQ, Compressor, Filter, Delay, Reverb and Crush. Each slot can process A, B or both.
- **Full voice editing.** Every DX7 parameter on one page, with envelopes you can drag, undo, and copy from one side to the other.
- **Your own cartridges.** Create `.syx` banks of 32 voices and save into them.

![Edit tab: the six operators of one side](docs/imagenes/edit.png)

![Matrix tab: every modulation in one list](docs/imagenes/matrix.png)

![Effects tab](docs/imagenes/effects.png)

## Install

1. Download the ZIP from [Releases](../../releases) and extract it.
2. Close your DAW and copy `GB-1.vst3` to `C:\Program Files\Common Files\VST3`.
3. Open your DAW and rescan plugins. In FL Studio: **Options → Manage plugins → Find plugins**.

`GB-1.exe` is the standalone version and needs no installation. Choose your audio device and MIDI keyboard in **Options → Audio/MIDI Settings**.

GB-1 is not code-signed, so Windows may show a warning the first time you open it.

**Uninstall:** delete `GB-1.vst3` and `GB-1.exe`. Your sounds stay in the folders below.

## First steps

1. Click the cream-colored screen at the top to browse performances.
2. Move the four macros, at the bottom left. Their names tell you what they do.
3. Use **Presets**, under A or B, to change the voice on one side.
4. Press **Save** to keep your version.

| What | Where it is saved |
|---|---|
| Performances | `%APPDATA%\Garyware\GB-1 Performances` |
| Voices | `%APPDATA%\Garyware\GB-1 Voices` |
| LFO shapes | `%APPDATA%\Garyware\GB-1 Shapes` |
| New cartridges | The folder of the last cartridge you opened, or `Documents\GB-1 Cartridges` |

**Manual (PDF, 23 pages):** [English](https://github.com/MrDorianG/gb-1/releases/download/v0.9.0/GB-1-Manual-EN.pdf) · [Spanish](https://github.com/MrDorianG/gb-1/releases/download/v0.9.0/GB-1-Manual-ES.pdf). Every screen, every effect and every knob, with pictures.

## Good to know

- Tested on Windows 11 with FL Studio 20 and REAPER 7. Other DAWs may work but are untested. There is no macOS or Linux version.
- With no modulation or effects, each side is tested to match Dexed 1.1.1, with two deliberate differences. Feedback in algorithms 4, 6 and 32 goes all the way to noise, so it sounds rougher at the same setting. And with oscillator Sync on, every note starts its wave from zero, so repeated notes hit the same. It has not been compared with a real DX7.
- No microtuning, and no SysEx output to hardware.

Found a bug? [Open an issue](../../issues) with your DAW, your Windows version and the steps to repeat it.

## Build

You need Visual Studio 2022 with C++, CMake 3.22 or later, and Git. From the project folder:

```
git clone --branch 7.0.10 --depth 1 https://github.com/juce-framework/JUCE.git terceros/JUCE
cmake -S plugin -B build/plugin
cmake --build build/plugin --config Release --target GB1_VST3 GB1_Standalone
```

The engine builds and runs its tests without JUCE. With a copy of Dexed 1.1.1 (commit `c314161`) in `referencia/dexed`, the tests also compare both engines:

```
cmake -S motor -B build/motor
cmake --build build/motor --config Release
ctest --test-dir build/motor -C Release --output-on-failure
```

The code comments and the notes in [`docs/`](docs/) are in Spanish.

## Credits

Idea, design direction and testing by Gary. Sounds by Garyware. Built on top of the open-source work below.

- **FM engine:** [Dexed](https://github.com/asb2m10/dexed), by Pascal Gauthier and contributors, GPL v3. Its engine comes from Google's [music-synthesizer-for-android](https://github.com/google/music-synthesizer-for-android), [Apache 2.0](motor/dexed/LICENSE-APACHE.txt). [Changes](motor/dexed/LEEME.md).
- **Plugin framework:** [JUCE](https://juce.com) 7.0.10, used under GPL v3. The Phaser follows its design.
- **Chorus and Reverb:** adapted from [Rings and Clouds](https://github.com/pichenettes/eurorack), by Emilie Gillet (Mutable Instruments), MIT. Full notice in [`cadena.cpp`](motor/src/cadena.cpp).
- **Compressor:** adapted from [Vital](https://github.com/mtytel/vital), by Matt Tytel, GPL v3.
- **Flanger:** adapted from [sst-effects](https://github.com/surge-synthesizer/sst-effects), by the Surge Synth Team, GPL v3.
- **Drive and Filter:** [sst-waveshapers](https://github.com/surge-synthesizer/sst-waveshapers), [sst-filters](https://github.com/surge-synthesizer/sst-filters) and [sst-basic-blocks](https://github.com/surge-synthesizer/sst-basic-blocks), by the Surge Synth Team, GPL v3.
- **Typeface:** [Barlow](https://github.com/jpt/barlow), by Jeremy Tribby, [SIL OFL 1.1](plugin/fuentes/OFL.txt).

## License

GB-1 is free software under the [GNU GPL v3](LICENSE).

GB-1 is an independent Garyware project, not affiliated with or endorsed by Yamaha Corporation or the authors listed above. DX7 is mentioned only to describe the cartridge format and the type of synthesis.
