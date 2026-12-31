# huz-c62emu

[日本語](./README_jp.md)

Huz on HuC62 chipset Emulation System

An emulator of the PC-FXGA board, which carries the HuC62 chipset and a V810 CPU.

This is an unofficial project made by fans. It is not affiliated with, endorsed by, or supported by the rights holders of the original hardware and software. Company and product names belong to their respective owners. No original ROM, SDK binary or manual is included.

## Repositories
| Repository | Contents | License |
|---|---|---|
| **huz-c62emu** | The emulator, `huz` | GPLv3 or later |
| [huz-c62manip](https://github.com/nekonekotaiyaki/huz-c62manip) | GUI application for settings and launching | GPLv3 or later |
| [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env) | ROMs, configuration templates, and `make_huz.sh`, which collects everything | GPLv3 or later |
| [huz-c62dev](https://github.com/nekonekotaiyaki/huz-c62dev) | Development tools (compiler, assembler, linker, debugger) | GPLv3 or later |
| [huz-c62sdk](https://github.com/nekonekotaiyaki/huz-c62sdk) | Libraries, headers and sample games that go into your game | zlib |
| [huz-c62tool](https://github.com/nekonekotaiyaki/huz-c62tool) | Image, audio and movie converters, and the CD image builder | GPLv3 or later |

To play or to write a game, start from [huz-c62env](https://github.com/nekonekotaiyaki/huz-c62env): its `make_huz.sh` collects the output of every repository into one `huz/` folder that is ready to use.

## Mission

**To hand the HuC62 chipset down to the future.**
We restore the original design as faithfully as we can from the documents at hand, to entrust it to someone, somewhere, some day.
The block structure, signals and timing found in the documents are kept in the structure and names of the code, so that reading this code shows how the chipset was built.

### How we restore

- This is a restoration of **what can be read from the documents at hand**, not official design information.
- Parts that the documents do not confirm are filled in by guesswork. Such places are marked `CAUTION` in the comments.
- Verification on real hardware will be done together at the end, and the code will be updated with the results.
- If you find a mistake or something missing, please fix it.

Comments in the source and the documents in `docs/` are in Japanese.

## Design policy

### 1. Follow the structure of the real hardware

- Class names follow the names in the hardware documents (e.g. the VD bus selector is `c6261::VdcBusSelector`).
- Each chip can be used on its own. For example, `c6270` (shared with the PC Engine) knows nothing about the buses and selectors on the PC-FX side. The connecting parts belong to the side that connects (`c6261`).
- Public interfaces correspond to the "pins" of the real block.
- Comments say which signal in the documents' figures each one corresponds to.

### 2. Separate "the original design" from "shortcuts for display"

| Layer | Examples | Policy |
|---|---|---|
| Keeps the original design | Chips, buses, selectors, interrupt lines, registers, timing | Matches the structure, names and signals of the hardware. A basis for an FPGA version |
| Shortcuts for display | Dot buffer rendering on the GPU (`SupRasterizer`, `AurRasterizer`, `NtVdcSelector`, `NtVce`) | A shortcut to show the picture, plainly different from the hardware's dot clock behaviour |

### 3. Directories and dependencies

The code is layered to keep the emulator itself apart from platforms and graphics APIs.

| Directory | Role |
|---|---|
| `emu/` | The emulator itself: chip logic and timing. Depends on neither platform nor graphics API |
| `interface/` | Interfaces between `emu` and the other layers |
| `devices/` | Implementations of the emulator's devices. Kept apart from `emu` because they use the platform and the graphics API |
| `render/` | Rendering. Currently Direct3D 12 |
| `platform/` | Window, input, audio output and so on. Currently SDL2 |
| `huz/` | The application: the top level logic that puts the layers together (`huzApp`). Rework this to change the application without touching `emu` |

```
huz (application)
  | assembles
  v
emu -> interface <- devices
                      |
                      +-> render   (d3d12)
                      +-> platform (SDL2)
```

- `emu` knows only `interface`. It knows no d3d12 or SDL2 types.
- `devices` implements `interface`, using `render` and `platform`.
- `huzApp` creates the d3d12 objects and hands them to `emu` (`emu` never creates them).
- To replace the graphics API or the platform, change only `render`, `platform`, `devices` and the assembling code in `huz`, not `emu`.

### 4. Names and roles

- A name states its role. The same method is not reused with a different meaning.
- Things with similar names but different roles (such as `Selector` and `Bus`) get names that cannot be confused.

### 5. Timing and constants

- Timing constants are kept in one place.
- Guesses that the documents do not confirm are marked `CAUTION`.
- Final tuning against real hardware will be done together at the end.

## Video pipeline

```
70A / 70B  -(dot buffer 256x240, 9bit)-+
                                       +-> VD bus selector -> NtVdcSelector -+
73 (Aurora) -(dot buffer)--------------+                                     +-> VCE (61) -> screen
72 (King) backgrounds -------------------------------------------------------+
71 (Rainbow) movies and still pictures --------------------------------------+
```

- A dot of the 70 and the 73 is 9 bits (bit 8: SPB/BGB, bits 4-7: bank, bits 0-3: colour; 0 is transparent).
- `IAuroraSelect::selected()` decides whether 70B or 73 is used.

## Status

| Block | State |
|---|---|
| V810 | Works. Clock counts come from the tables in the documents. Pipeline interference and cache hit/miss differences are not reproduced |
| HuC6261 (VCE) | Works |
| HuC6270 x2 (sprites and tiles) | Works |
| HuC6271 (movies and still pictures) | Works |
| HuC6272 (KRAM, backgrounds, SCSI, ADPCM transfer) | Works |
| HuC6273 (3D and sprites) | Works |
| HuC6230 (PSG, ADPCM, CD-DA volume) | Works |
| CD-ROM drive | Works. Disc images are `.cde` files made by `cdmake` in huz-c62tool. `.iso` and `.cue` are not supported |
| Backup memory (internal and card) | Works |
| K-PORT (pad, mouse, multitap) | The pad works. The mouse and the multitap are implemented but not yet tested with software |
| PIO and debugger connection | Works. See [`docs/debug-protocol.md`](./docs/debug-protocol.md) |

- Places that the documents do not confirm are marked `CAUTION`.
- No ROM is included. The emulator runs ROMs written from scratch by this project (`bios.bin`, `rom.bin`), built in huz-c62env.

## Build (Windows / MSYS2)

In the UCRT64 shell of MSYS2:

    pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-SDL2 mingw-w64-ucrt-x86_64-libsamplerate mingw-w64-ucrt-x86_64-directxmath
    tools/rebuild.sh            # Debug
    tools/rebuild.sh Release    # Release

Add `-v` to show the compiler commands. This makes `bin/huz.exe`. Run the tests with `tools/test.sh`.

It uses DirectX 12, so it runs on Windows only.
To port it to another system, replace `src/render/d3d12/` and `src/devices/d3d12/`, and adjust `src/huz/`, which puts them together.

## Usage

    bin/huz                     # reads c62emu.cfg in the current folder
    bin/huz play.cfg            # reads the given configuration file

With two configuration files you can switch between playing (`bios.bin`) and developing (`rom.bin` and the debugger).
Relative paths in a configuration file count from the folder where you run `huz`, not from the location of the file.

Discs can be changed and the machine can be reset while it runs. The protocol is in [`docs/control-protocol.md`](./docs/control-protocol.md); the GUI for it is huz-c62manip.

## License

GNU General Public License v3.0 or later (GPL-3.0-or-later). You may use this under the terms of version 3, or, at your option, any later version. It comes with no warranty.
See [`LICENSE`](./LICENSE) for the full text.

The licenses of third-party software are in [`THIRD_PARTY_LICENSES.txt`](./THIRD_PARTY_LICENSES.txt).

(C)2026 Huz Project

---
*This document is an English translation of [README_jp.md](./README_jp.md). In case of any discrepancy, the Japanese version takes precedence.*
