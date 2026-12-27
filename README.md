<div align="center">

# Marvel Nemesis: Rise of the Imperfects — NX

### Original Xbox static recompilation for Nintendo Switch

The original Xbox (NTSC-U) release of **Marvel Nemesis: Rise of the Imperfects**, statically recompiled from x86 to native ARM64 C++ and running natively on Horizon OS with **deko3d** — no emulator, no overclock required.

![Platform](https://img.shields.io/badge/Nintendo%20Switch-Homebrew-E60012?logo=nintendoswitch&logoColor=white)
![Architecture](https://img.shields.io/badge/ARM64-Tegra%20X1-76B900?logo=nvidia&logoColor=white)
![Renderer](https://img.shields.io/badge/Renderer-deko3d%20%2F%20OpenGL-2F6FED)
![Target](https://img.shields.io/badge/Target-30%20FPS%20Stock%20Clocks-brightgreen)
![Version](https://img.shields.io/badge/release-v1.0.0-blue)
![License](https://img.shields.io/badge/license-MIT-lightgrey)

[Features](#-features) · [Playing on Switch](#-playing-on-switch) · [Port Menu & Controls](#-port-menu--controls) · [Configuration](#%EF%B8%8F-configuration) · [Building](#%EF%B8%8F-building-windows-11) · [Status](#-status) · [Credits](#-credits--licenses)

</div>

---

> [!IMPORTANT]
> **Bring your own game. No copyrighted game data is included.**
> This repository contains **only** the port source code, Switch host layer, runtime adaptations, and build scripts. No disc images (`.iso`), original executables (`default.xbe`), recompiled game C++ files, `.nro`/`.nsp` binaries, keys, or cover artwork are distributed here. You must provide your own legally acquired copy of **Marvel Nemesis: Rise of the Imperfects (Original Xbox, NTSC-U, `default.xbe` SHA-1 `66481feb81d9a00a63f0d2f0a203a297b712cfb5`)**.

## ✨ Features

- ⚡ **Native ARM64 Static Recompilation**: All `28,219` functions (`1,249,814` x86 instructions) lifted to portable C++ via `TGP482/XboxXBERecomp` and compiled with `devkitA64` (`-O2`, Cortex-A57 tuning, and Link-Time Optimization).
- 🎨 **Native `deko3d` GPU Renderer**: Direct Tegra X1 Maxwell command submission via `libdeko3d` + runtime `uamlib` DKSH shader compilation with persistent disk shader caching (`cache/`) and a dedicated render thread (`XBE_RENDER_THREAD=1`). OpenGL (`switch-mesa`) is also available as a secondary diagnostic backend (`-DPORT_RENDERER=gl`).
- 🔋 **Stock Clocks Only (No Overclock)**: Enforces original Switch / Switch OLED clocks (`cpu_clock = 0`, `gpu_clock = 0`, `mem_clock = 0`) with a sustained **30 FPS** V-Sync target (swap interval 2). Does not require `sys-clk` or `HorizonOC`.
- 🧩 **Title-Specific Compatibility Fixes** (ported from `15Cyber/marvel-nemesis-recomp`):
  - `D3DDevice_RunPushBuffer` (`0x39D5F0`) world/arena pushbuffer geometry execution.
  - Full `D3DDevice_Begin`/`D3DDevice_End` immediate-mode `D3DFVF_XYZRHW` + `wbuffer` support for crisp menus, loading screens, and HUD text.
  - Daily Bugle negative EXP fog density NaN/black-screen fix.
  - NV2A 3D volume DXT texture Z-slice deinterleaving.
  - XAPI volume cluster-size helper (`0x1147D6`), DirectSound `SetEG`/`Pause` (`0x3F7F9E`, `0x3F8052`), and null NAD animation cleanup guard (`0x20E840`).
- 🔊 **Native Horizon Audio**: 48 kHz output via `libnx` `audren` with 5.1-to-stereo downmix and DirectSound HLE.
- 🎮 **Full Switch Controls & HD Rumble**: Handheld, Joy-Con (pair or single), and Pro Controller via `libnx` HID with dual-band HD Rumble.
- 🛠️ **In-Game Port Menu**: Accessible anytime with **`L3 + R3`** or **`Minus (-) + R3`** to configure resolution scale, widescreen, OLED brightness boost, V-Sync, FPS cap, FPS counter, anisotropic filtering, controls, and audio.
- 📋 **Diagnostics & Crash Reporting**: Numbered logs in `logs/`, ARM64 exception dump with guest stack trace, and stall detector.

---

## 🕹️ Playing on Switch

1. Build `MarvelNemesisNX.nro` from your own copy of the game (see [Building](#%EF%B8%8F-building-windows-11)).
2. Copy the prepared folder to the root of your Switch microSD card:

```text
sdmc:/switch/MarvelNemesisNX/
├── MarvelNemesisNX.nro
├── MarvelNemesisNX.ini
├── game/
│   ├── default.xbe
│   ├── Anims/
│   ├── Bundles/
│   ├── Cutscenes/
│   ├── Levels/
│   ├── Models/
│   ├── Shaders/
│   ├── Sounds/
│   ├── UI/
│   ├── Video/
│   └── ...
├── saves/      (mapped to Xbox E:\UDATA\4541038a\)
├── cache/      (persistent SPIR-V & DKSH shader cache)
└── logs/       (marvelnemesis_NNN.log & stderr.log)
```

3. **Launch in Title Takeover mode** (hold **R** while opening any installed title) so Horizon OS grants full application RAM. Do **not** launch from Album/Applet mode.
4. *(Optional)* To launch directly from the Switch Home Menu, you can generate a local NSP forwarder pointing to `/switch/MarvelNemesisNX/MarvelNemesisNX.nro` using your own console's `prod.keys` — see [docs/NSP_FORWARDER.md](docs/NSP_FORWARDER.md).

---

## 🎮 Port Menu & Controls

- **Open / Close Port Menu**: Press **`L3 + R3`** (click both analog sticks) or **`Minus (-) + R3`** at any time.
- **Mapping**:
  - `A / B / X / Y` → Xbox `A / B / X / Y`
  - `L / R` → Xbox `White / Black`
  - `ZL / ZR` → Xbox `Left / Right Triggers`
  - `Plus (+) / Minus (-)` → Xbox `Start / Back`
  - `Left / Right Sticks & D-Pad` → Xbox `Left / Right Sticks & D-Pad`
- **Handheld & Docked**: Automatically adapts to 720p (handheld) and 1080p (docked), with OLED gamma lift (`oled_screen = 1`) for Switch OLED.

---

## ⚙️ Configuration

Settings are stored in `sdmc:/switch/MarvelNemesisNX/MarvelNemesisNX.ini` (TOML/INI format) and can be changed live from the Port Menu:

```ini
display_mode = "fullscreen"
render_percent = 100
fps_cap = 30
vsync = true
anisotropic_filtering = 4
render_thread = 1
thread_cores = 1
fps_adaptive = 0
fps_counter = false

# Stock clocks enforced (overclocking disabled)
cpu_clock = 0
gpu_clock = 0
mem_clock = 0

render_wide = 1
oled_screen = 1
brightness = 100
left_stick_deadzone = 15
right_stick_deadzone = 15
audio_output = 0
```

---

## 🛠️ Building (Windows 11)

### Prerequisites
- **devkitPro** with `devkitA64`, `libnx`, `deko3d`, `switch-tools`, `switch-mesa`, and MSYS2 (`C:\devkitPro`).
- **Python 3.10+** (standard library for XISO extraction & GCS patching).
- Your own legally acquired Original Xbox copy of **Marvel Nemesis: Rise of the Imperfects (NTSC-U)** (`default.xbe` SHA-1 `66481feb81d9a00a63f0d2f0a203a297b712cfb5`).
- `xbe_recomp.exe` (from `TGP482/XboxXBERecomp` / `15Cyber/marvel-nemesis-recomp`).

### Steps

```powershell
# 1. Extract your own XISO (read-only) to switch/MarvelNemesisNX/game/ and port/assets/default.xbe
python tools/extract_xiso.py

# 2. Statically recompile default.xbe into port/generated/game/ (128 C++ partitions)
cd port
xbe_recomp.exe config/game.toml --xdk ..\sdk\XboxXBE-Recomp\xdk
cd ..

# 3. Compile MarvelNemesisNX.nro (deko3d + ARM64 Cortex-A57 + LTO)
powershell -ExecutionPolicy Bypass -File scripts/build_switch.ps1 -Renderer dk -LTO
```

The compiled NRO is output to `build/switch-dk-lto/MarvelNemesisNX.nro` and staged automatically to `switch/MarvelNemesisNX/MarvelNemesisNX.nro`.

### Repository Layout

| Path | Description |
| --- | --- |
| `port/` | Game port config (`port.cmake`, `config/game.toml`), title hooks (`src/game/hooks.cpp`), D3D8 HLE (`src/d3d/`), DirectSound HLE (`src/sound/`), and Port Menu (`src/common/`) |
| `host-switch/` | Nintendo Switch (`libnx`) host: `deko3d` renderer (`dk_backend.cpp`), OpenGL fallback (`gl_backend.cpp`), `audren` audio, HID + HD Rumble input, crash handler, and telemetry |
| `sdk/XboxXBE-Recomp/` | `TGP482/XboxXBERecomp` runtime & XDK 5849 definitions with Switch ARM64 & Marvel Nemesis fixes |
| `third_party/` | `uam` (DKSH shader compiler), `glslang`, `SPIRV-Cross`, `toml++`, and `Dear ImGui` |
| `scripts/` | Reproducible Windows/MSYS2 build scripts (`build_switch.ps1`, `build_switch.sh`) |
| `tools/` | Read-only XISO extractor (`extract_xiso.py`), GCC 16 GCS patcher (`patch_gcs.py`), and automated Ryujinx test harness (`test_ryujinx.ps1`) |
| `docs/` | [Dump Audit](docs/DUMP_AUDIT.md), [Compatibility Matrix](docs/COMPATIBILITY_MATRIX.md), and [NSP Forwarder Guide](docs/NSP_FORWARDER.md) |

---

## 🚦 Status

| Area | Status | Notes |
| --- | --- | --- |
| Boot, Intro Movies & Title Screen | ✅ Verified | Tested on Switch OLED & automated Ryujinx (`deko3d`) |
| Menus, Text Rendering & Port Menu (`L3+R3`) | ✅ Verified | `D3DDevice_Begin` + `XYZRHW` + `wbuffer` fixed & visually verified |
| 3D Gameplay & Arenas | 🟡 In Testing | Boots into 3D combat on Switch OLED; full campaign testing ongoing |
| Audio (`audren` 48 kHz) & Controls | ✅ Implemented | Handheld, Joy-Con, Pro Controller, HD Rumble |
| Full Campaign & All Arenas | 🟡 In Progress | Tracked honestly per level in [docs/COMPATIBILITY_MATRIX.md](docs/COMPATIBILITY_MATRIX.md) |

---

## 📜 Credits & Licenses

- **[15Cyber/marvel-nemesis-recomp](https://github.com/15Cyber/marvel-nemesis-recomp)** (MIT) — Title-specific hooks (`D3DDevice_RunPushBuffer`, XAPI/DSound/NAD cleanup fixes), XDK 5849 symbol map, Daily Bugle fog fix, and 3D DXT fix.
- **[TGP482/XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp)** (MIT) — Original Xbox static recompiler and HLE runtime.
- **[maafeu/MPayne2-nx](https://github.com/maafeu/MPayne2-nx)** & **XboxSwitchPortKit** (MIT) — Switch `libnx` host layer, `deko3d` / OpenGL backends, `audren` audio, HID input, and GCC 16 GCS patcher.
- **devkitPro** (`libnx`, `deko3d`, `uam`), **Khronos** (`glslang`, `SPIRV-Cross`), **toml++**, and **Dear ImGui** under their respective open-source licenses.

See [LICENSE](LICENSE) and [NOTICE](NOTICE) for full attribution. *Marvel Nemesis: Rise of the Imperfects* is a trademark of its respective rights holders; this is an unofficial fan project.
