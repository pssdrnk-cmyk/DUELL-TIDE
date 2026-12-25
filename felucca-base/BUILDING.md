# Building Felucca (TIDE)

> **TIDE.** This is Felucca's build guide, with DUELL's changes. TIDE is the firmware (the plain `DUELL_TIDE=0` build and `jam/check_off.sh` were retired in b10). The package is `build/tide-beta-<TIDE version>.fwsc` (b12; `build/duell-1.1.fwsc` before), named from the `TIDE_VERSION` file. `python3 tools/build.py` does the same as `./build.sh` where the toolchain is installed. On Windows, `. jam/env.sh` in Git Bash points the build at a local toolchain folder (no Docker or WSL); see [../CONTRIBUTING.md](../CONTRIBUTING.md).

The build makes three files in `build/`:

| File | What |
| --- | --- |
| `felucca.bin` | the firmware app |
| `loader/ota.bin` | the update loader |
| `tide-latest.fwsc` | the installable package (app + loader), also named `tide-beta-<TIDE version>.fwsc` or `tide-stable-<TIDE version>.fwsc` |

## Prerequisites (macOS)

- Python 3 with Pillow and fontTools: `pip3 install Pillow fonttools` (the UI font and icons are
  rasterised at build time)
- Docker Desktop. The JieLi toolchain is Linux x86-64 only; the build runs each tool in a
  `linux/amd64` `debian:bookworm-slim` container (Rosetta on Apple silicon). Keep the source
  tree in a folder Docker can share, e.g. under `/Users`.
- The JieLi Linux toolchain (clang 4.0.1 for pi32v2, from JieLi's package server):

  ```
  tools/get_toolchain.sh            # installs to ~/.jieli/toolchain
  ```

- TIDE (since 1.4.0-b17): the open pi32v2-llvm 23.1.8-5, which builds the app. JieLi's compiler builds the update loader,
  so both are needed (`FELUCCA_TOOLCHAIN=jieli` builds the app with JieLi's as well, as before b17):

  ```
  tools/get_open_toolchain.sh       # installs to ~/.jieli/open, one pinned version checked by its SHA-256
  ```

- The JieLi AC79 SDK (Apache-2.0). The package uses three of its files
  (`cpu/wl82/tools/uboot.boot`, `cfg_tool.bin`, `cfg/eq_cfg_hw.bin`); they are not part of this tree.

  ```
  git clone --depth 1 --branch AC79NN_SDK_V1.2.1_2023-12-13 \
      https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK.git ~/fw-AC79_AIoT_SDK
  ```

- Node.js (optional, for the web tests).
- Emscripten (optional, `emcc`: the browser emulator, `web/emu/`).

On Linux x86-64 the toolchain runs natively and Docker is not needed.

## Build

```
./build.sh
```

`JIELI_TOOLCHAIN`, `FELUCCA_OPEN_TC` (the open compiler's `bin`) and `AC79_SDK` override the default locations
(`~/.jieli/toolchain`, `~/.jieli/open/bin`, `~/fw-AC79_AIoT_SDK`).

The version comes from the `VERSION` file at the repository root (1.1, shown as "DUELL 1.1"; a `0.x.y` test version
is named `...-beta`); that is what the unit reports. The package is named from TIDE's own version (`TIDE_VERSION`): every build writes
`build/tide-beta-<TIDE version>.fwsc` for a beta (`tide-stable-<TIDE version>.fwsc` for a release; identity `FM-1_901`), `build/tide-latest.fwsc` and
`build/tide-version.json`. `./build.sh --release` also makes `build/release-tide-<TIDE version>/`, which holds what a
release ships: the package, the app (`tide-<TIDE version>-app.bin`), `SHA256SUMS`, `LICENSE`, `LICENSING.md` and
`LICENSES/` (the package contains Apache-2.0 SDK files, so the licence texts travel with it).

Build options (environment, `0` or `1`; defaults in `firmware/src/felucca.c`, `core.h` and `icons.c`):

| Flag | Default | |
| --- | --- | --- |
| `FELUCCA_FLASH` | 1 | settings, presets and projects in flash |
| `FELUCCA_OTA` | 1 | update entry (needs `FELUCCA_FLASH`) |
| `FELUCCA_CDC` | 1 in `DUELL_BENCH` / `DUELL_TEST_MODE` builds, else 0 | USB serial console (developer builds only since memory trim 1: the product has no console, no CDC function in the USB descriptors, no MENU > USB SERIAL row) |
| `FELUCCA_CDC_DEFAULT` | 1 | `0`: the console is built in but left out of USB from boot (as MENU > USB SERIAL OFF) |
| `FELUCCA_UAC` | 1 | USB audio input (the master output, stereo, 44.1 kHz; 48 kHz too with `FELUCCA_UAC_48K=1`) |
| `FELUCCA_UAC_48K` | 0 (TIDE B14; `firmware/src/usb.c` alone: 1) | `1`: the USB audio input offers 48 kHz too (the host picks; about 4.4 KB of flash). `tools/build.py` sets 0 since TIDE B14: 44.1 kHz only, as up to 1.0.5.2 |
| `FELUCCA_UART` | 1 | TRS MIDI IN |
| `FELUCCA_ICONS` | 1 | parameter icons on the knob cards |

`FELUCCA_USB_LAYOUT` (`0` to `3`, default `0`) picks other USB descriptor layouts for testing; see
`firmware/src/usb.c`.

## Samples

None (DUELL 0.2.9): the SAMPLE, GRAIN and SLICE engines are removed, and with them the built-in sample sets, their CC0
source files and their tools (`gen_samples.py`, `fetch_cc0.py`, `fm1_sample_upload.py`). A stored sound of a removed engine
plays silent and the screen says NO ENGINE.

## Browser emulator

```
./build.sh
web/emu/build.sh
python3 -m http.server -d build/emu 8790     # open http://localhost:8790/
```

`web/emu/felucca_web.c` builds the firmware's sources as the host tests do, against a simulated FM-1, and
Emscripten compiles it to WebAssembly (`build/emu/felucca.wasm`, with `index.html`, `worklet.js` and the font in `fonts/`). The page
keeps the flash's storage sectors (projects, user presets, settings) in the browser. Not emulated: USB (audio,
MIDI out, the editor, updates) and TRS MIDI. A build of it is on the site:
<https://hugelton.github.io/Felucca/webapp/try/>.

## Tests

> **TIDE.** This fork runs its host tests with `host_tests.sh` in the repository root (`sh host_tests.sh <group> ...`; see [../docs/DEVELOPING.md](../docs/DEVELOPING.md) for the prerequisites, Windows and what CI runs). `tests/run_tests.sh` below is upstream Felucca's runner and is not used by the fork.

```
tests/run_tests.sh
```

Runs the host tests and, with Node.js, the web page tests (and, with Emscripten too, the browser emulator's). Run it after `./build.sh`
(it uses `build/` and needs `AC79_SDK` set as for the build). The suites cover flash storage,
user presets, projects of every format, backup, the keys and knobs, MIDI (USB, TRS, clock,
control), USB audio, the update entry and loader, the command-line installer, the UI (the real
drawing code against stubs: every screen in every palette is rendered and checked for clipped or
overlapping text; PNGs land in `build/ui_new/`), every engine (DRUM, NOISE, PHYS, FM6, the
DIGITAL conversion), the chord keys, the modulation matrix, the FX layer, the reverbs, the SLICER
and swing. With `DAISYSP` pointing at a DaisySP checkout, the PHYS models are also compared with
their floating-point originals; without it that test is skipped.

The regression suite (`tests/regress.c`) renders every engine and preset and compares a
hash of each render with `tests/golden.txt`; it also checks levels, voices and the CPU
cost (`tests/cpu_baseline.txt`, counted on macOS only). After an intended change of the sound,
`GOLDEN_UPDATE=1 sh host_tests.sh regress` rewrites the hashes; `BUDGET_UPDATE=1` does the
same for the CPU baseline.

## Install

Use the web installer in Chrome or Edge:
<https://hugelton.github.io/Felucca/webapp/installer/>. It installs the released package.

From the command line (needs `pip3 install mido python-rtmidi`):

```
python3 tools/fm1_install.py build/tide-latest.fwsc
python3 tools/fm1_install.py --info          # identity of the connected FM-1
```

Or, to install your own build from the web installer, make a local copy of the site and open it from `localhost`
(Web MIDI needs a secure context):

```
python3 web/make_site.py build/tide-latest.fwsc dev /tmp/felucca-site
cd /tmp/felucca-site && python3 -m http.server 8000
# open http://localhost:8000/webapp/installer/
```

Installing firmware is at your own risk. If an install fails and the FM-1 no longer
starts, recovery needs [FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter).
