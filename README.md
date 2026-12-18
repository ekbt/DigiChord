# DigiChord

**A DIY Omnichord-style electronic harp, by EK_Electronics ([@ekbt](https://github.com/ekbt)).**

84 chords on 36 buttons, a 12-string capacitive strum plate, and a wavetable synth, running on an ESP32.

## Try it online first: no hardware needed

Don't want to build it in real life? Play the DigiChord in your browser:

1. **[Download DigiChord-emulator.html](https://raw.githubusercontent.com/ekbt/DigiChord/main/emulator/DigiChord-emulator.html)**. On the page, right-click and choose "Save as", or use the download button on the [file page](emulator/DigiChord-emulator.html).
2. Open the file in Chrome, Edge, Firefox or Safari. It works offline, with nothing to install.
3. Tap **Power**, pick a sound (Harp, Piano, Guitar, Keytar, Music Box, Organ, Strings), then hold chord buttons with one hand and swipe the gold strips with the other.

It runs the **same chord and sound code as the real firmware**, compiled to WebAssembly, so it sounds like the real one. On iPhone, turn off silent mode to hear it.

> Tip: turn on GitHub Pages for this repo (Settings > Pages > Deploy from branch `main`) and the emulator also works as a website at `https://ekbt.github.io/DigiChord/emulator/DigiChord-emulator.html`.

## Sounds

DigiChord has 7 instrument sounds: **Harp, Piano, Guitar, Keytar, Music Box, Organ and Strings**. The real one and the online emulator use the same sound file, so they sound the same.

- **Real DigiChord:** press the **BOOT** button on the ESP32 board to step to the next sound. No extra wiring is needed. Set the power-on sound with `DEFAULT_SOUND` in `firmware/main/config.h`.
- **Online emulator:** tap a sound under the display. Your choice is remembered.
- **Make your own:** open `firmware/main/sounds.c`. Each sound is a few numbers:

| Setting | What it does |
|---|---|
| `bright` / `mellow` | Loudness of harmonics 1 to 8 when the note is struck, and as it rings out. More harmonics sound brighter; odd harmonics only sound hollow. |
| `attack_ms` | Fade-in time. 1 to 3 sounds plucked; 100 or more sounds soft, like a pad. |
| `decay_sec` | How long a note rings. |
| `tone_sec` | How fast the tone goes from bright to mellow. Short sounds like a guitar; long sounds like an organ. |
| `detune_cents` | Two slightly detuned oscillators for a thick, chorus-like sound. 0 turns it off. |
| `vibrato_hz` / `vibrato_cents` | Pitch wobble speed and depth. |
| `gain` | Volume of this sound. |

Copy one sound block, change the numbers, and give it a new `name`. It shows up on the BOOT button cycle automatically. If you also want the new sound in the emulator, rebuild it (see the end of this README).

## Credits

- **Original project:** [Omnichord-ESP32](https://github.com/sydneyyangg/Omnichord-ESP32) by **[sydneyyangg](https://github.com/sydneyyangg)**. The idea and the original ESP32 Omnichord design came from there: a softpot strum strip, chord buttons, and an I2S synth.
- **DigiChord:** modified and rewritten by **EK_Electronics ([@ekbt](https://github.com/ekbt))** for different hardware:
  - a capacitive strum plate: an **MPR121** with 12 copper or gold pads, instead of the softpot
  - a **12 × 3 chord button matrix**, giving 84 chords like the Suzuki OM-84, instead of 3 buttons and 4 chords
  - a new wavetable synth with 16 voices, plus a **PCM5102A** DAC and **PAM8403** amp
  - a 3D-printable case for the Bambu Lab P1S, and the browser emulator

Omnichord is a trademark of Suzuki. This is an independent fan project.

## What's in this repo

| Folder | What it is |
|---|---|
| `firmware/` | ESP-IDF project for the ESP32 (build with ESP-IDF v5.2 or newer) |
| `emulator/` | The online emulator: one HTML file you can download and open |
| `case/` | 3D-printable case: STL files and a ready-to-print Bambu Studio project |

## Parts

| Part | Qty |
|---|---|
| ESP32 DevKit (ESP32-WROOM-32, not WROVER) | 1 |
| MPR121 capacitive touch board | 1 |
| Copper foil tape, or the gold pads on a custom PCB | 12 strips |
| 12 mm tactile buttons + round caps | 36 |
| 1N4148 diodes | 36 |
| 10k resistors | 3 |
| PCM5102A I2S DAC board | 1 |
| PAM8403 amp board | 1 |
| 40 mm speaker (3W) | 1 |
| 9 mm panel-mount volume pot | 1 |
| M3 heat-set inserts + M3 × 16 mm screws | 4 + 4 |
| USB power bank | 1 |

## Wiring

**PCM5102A DAC:** BCK to GPIO 4, LCK to GPIO 5, DIN to GPIO 18. SCK, FMT, FLT and DEMP go to GND, XSMT to 3.3V, and VIN to 5V.
The line out goes to the PAM8403, and the PAM8403 goes to the speaker.

**MPR121 strum plate:** SDA to GPIO 21, SCL to GPIO 22, ADD to GND, VCC to 3.3V. ELE0 to ELE11 go to the 12 strips, with ELE0 as the lowest note.

**Chord matrix (12 columns × 3 rows):**

| Db | Ab | Eb | Bb | F | C | G | D | A | E | B | F# |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 13 | 14 | 15 | 16 | 17 | 19 | 23 | 25 | 26 | 27 | 32 | 33 |

- **Rows:** Major = GPIO 34, Minor = GPIO 35, 7th = GPIO 39. Each row also needs a 10k pull-up resistor to 3.3V.
- **Each button:** row → button → 1N4148 diode → column, with the diode's stripe toward the column.
- **Smaller build:** you can use only 6 columns (18 buttons) instead of 12. Wire the columns to GPIO 33, 32, 27, 26, 25 and 23, and set `CHORD_COLUMNS` to `6` in `firmware/main/config.h`. The 6 keys are F, C, G, D, A and E, and you can change them in the same file.
- **Combos:** pressing buttons in the same column together gives more chords. Major + Minor = dim, Major + 7th = maj7, Minor + 7th = m7, all three = aug.

All pins and settings (sensitivity, volume, note range) are in `firmware/main/config.h`.

## Build the firmware

```
cd firmware
idf.py set-target esp32
idf.py build flash monitor
```

## Print the case

Open `case/DigiChord case v2.3mf` in Bambu Studio. It's already set up with 0.24 mm layers, 3 walls, 15% infill and no supports. Print the bottom shell in PLA or PETG, not a CF/GF-filled filament. The case is about 217 × 157 mm, so it fits a 256 mm bed.

## Rebuild the emulator

The emulator's chord and synth engine is `firmware/main/chords.c` + `synth.c`, compiled with clang to WebAssembly. The glue code is in `emulator/wasm-build/`:

```
clang --target=wasm32 -O2 -ffreestanding -nostdlib -Iemulator/wasm-build/shim -Ifirmware/main \
  -Wl,--no-entry -Wl,--allow-undefined -Wl,--strip-all -o omnichord.wasm \
  emulator/wasm-build/glue.c firmware/main/chords.c firmware/main/synth.c firmware/main/sounds.c
python3 emulator/wasm-build/build.py omnichord.wasm
```

`engine.js` holds a JavaScript copy of the engine, used only in browsers that block WebAssembly. If you change `sounds.c`, copy the same numbers into the `SOUNDS` list there too.

## License

DigiChord is free for personal, hobby and educational use. **Selling it or using it commercially is not allowed.**

- **Code** (firmware, emulator): [PolyForm Noncommercial 1.0.0](LICENSE.md)
- **3D case files** (`case/`): [CC BY-NC-SA 4.0](case/LICENSE.md)

The original idea and design come from [Omnichord-ESP32](https://github.com/sydneyyangg/Omnichord-ESP32) by sydneyyangg. That project is credited here, and this license covers EK_Electronics' rewrite and additions only.

For commercial use, contact [@ekbt](https://github.com/ekbt).
