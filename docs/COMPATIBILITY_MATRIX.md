# Compatibility & Testing Matrix — Marvel Nemesis NX

> **Honesty Policy**: No level, mode, or feature is marked as compatible without verified execution on real Nintendo Switch OLED hardware at stock clocks. Everything below starts as **UNVERIFIED ON HARDWARE** until tested on a physical console and updated with FPS, memory, and log evidence.

## 1. Core Subsystems

| Subsystem | Implementation Status | Hardware Verification | Notes |
| --- | --- | --- | --- |
| XBE Static Recompilation (`default.xbe`, XDK 5849) | Implemented (`28,219` functions) | UNVERIFIED | Exact SHA-1 match (`66481feb81d9a00a63f0d2f0a203a297b712cfb5`) |
| ARM64 / Horizon OS Kernel & Memory | Implemented (`libnx`, 64 MB guest + HLE) | UNVERIFIED | Requires Title Takeover (hold R launching a game) |
| Graphics Backend (`deko3d` + `uamlib`) | Implemented (`PORT_RENDERER=dk`, threaded) | UNVERIFIED | Includes `RunPushBuffer`, Daily Bugle fog fix, 3D DXT fix |
| Graphics Fallback (`OpenGL` / `switch-mesa`) | Available (`-DPORT_RENDERER=gl`) | UNVERIFIED | Secondary diagnostic backend |
| Audio (`audren` 48 kHz + DSound HLE + 5.1->Stereo) | Implemented | UNVERIFIED | Includes `SetEG`/`Pause` hooks for host DSound safety |
| Controls (Handheld, Joy-Con Pair/Single, Pro, Rumble) | Implemented (`libnx` HID + HD Rumble) | UNVERIFIED | 4-port support |
| Saves (`sdmc:/switch/MarvelNemesisNX/saves/`) | Implemented | UNVERIFIED | Mapped to `E:\UDATA\4541038a\` |
| Stock Clocks Enforcement (No Overclock) | Implemented (`cpu=0, gpu=0, mem=0`) | UNVERIFIED | `fps_cap=30`, V-Sync swap interval 2 |
| Crash Handler & Logging | Implemented (`logs/marvelnemesis_NNN.log`) | UNVERIFIED | Captures ARM64 PC/LR/GPRs + guest stack + stall detector |

## 2. Menus, Video & Progression

| Flow | Level / Asset | Status | FPS (Stock) | Notes |
| --- | --- | --- | --- | --- |
| Boot & Intro Logos | `EAG.vp6`, `Marvel.vp6`, `Attract.vp6` | UNVERIFIED | — | VP6 software decode via recompiled x86 |
| Main Menu & Options | `UI/`, `HUD/`, `Apt/` | UNVERIFIED | — | |
| Character Select | `Models/`, `Anims/` | UNVERIFIED | — | |
| Save / Load Cycle | `saves/E/UDATA/4541038a/` | UNVERIFIED | — | |
| Ending & Credits | `MOV_48.vp6`, `MOV_49.vp6`, `MOV_49_5.vp6` | UNVERIFIED | — | |

## 3. Campaign Chapters (All Extracted Levels)

| Character Arc | Missions (`Levels/*.ncl` / `.nsd`) | Status | FPS (Stock) | Notes |
| --- | --- | --- | --- | --- |
| **Thing** | `Thing_1`, `Thing_2`, `Thing_3`, `Thing_B1`, `Thing_B2`, `Thing_SAC` | UNVERIFIED | — | |
| **Wolverine** | `Wolverine_1`, `Wolverine_2`, `Wolverine_3`, `Wolverine_B1`, `Wolverine_B2`, `Wolverine_SAC` | UNVERIFIED | — | |
| **Spider-Man** | `Spiderman_1`, `Spiderman_2`, `Spiderman_3`, `SpiderMan_B1`, `SpiderMan_B2`, `Spiderman_SAC` | UNVERIFIED | — | |
| **Elektra** | `Elektra_1`, `Elektra_2`, `Elektra_3`, `Elektra_B1`, `Elektra_B2`, `Elektra_SAC` | UNVERIFIED | — | |
| **Iron Man** | `IronMan_1`, `IronMan_2`, `IronMan_3`, `IronMan_B1`, `IronMan_B2`, `IronMan_SAC` | UNVERIFIED | — | |
| **Human Torch** | `HumanTorch_1`, `HumanTorch_2`, `HumanTorch_3`, `HumanTorch_B1`, `HumanTorch_B2`, `HumanTorch_SAC` | UNVERIFIED | — | |
| **Daredevil** | `Daredevil_1`, `Daredevil_2`, `Daredevil_3`, `Daredevil_B1`, `Daredevil_B2`, `Daredevil_SAC` | UNVERIFIED | — | |
| **Storm** | `Storm_1`, `Storm_2`, `Storm_3`, `Storm_B1`, `Storm_B2`, `Storm_SAC` | UNVERIFIED | — | |
| **Venom** | `Venom_1`, `Venom_2`, `Venom_3`, `Venom_B1`, `Venom_B2`, `Venom_SAC` | UNVERIFIED | — | |
| **Magneto** | `Magneto_1`, `Magneto_2`, `Magneto_3`, `Magneto_SAC` | UNVERIFIED | — | |
| **Defcon / Finale** | `Defcon_1`, `Defcon_2`, `Defcon_3`, `Defcon_4`, `RoekelsLab` | UNVERIFIED | — | |

## 4. Versus / Multiplayer Arenas

| Arena | Files | Status | FPS (Stock) | Notes |
| --- | --- | --- | --- | --- |
| Avengers Mansion | `AvengersMansion.nil` / `AvengersMansion_MP` | UNVERIFIED | — | |
| Brooklyn Bridge | `BrooklynBridge.nil` / `BrooklynBridge_MP` | UNVERIFIED | — | |
| Daily Bugle | `DailyBugle.nil` / `DailyBugle_MP` | UNVERIFIED | — | Negative EXP fog NaN fix applied in `shaders.cpp` |
| Grand Central Station | `GrandCentral.nil` / `GrandCentral_MP` | UNVERIFIED | — | |
| NYC Streets | `NYCStreets.nil` / `NYCStreets2.nil` / `NYCStreets_MP` | UNVERIFIED | — | `RunPushBuffer` world geometry hook applied |
| Power Plant | `PowerPlant.nil` / `PowerPlant_MP` | UNVERIFIED | — | |
| Roekel Facility | `RoekelFacility.nil` / `RoekelFacility_MP` | UNVERIFIED | — | |
| Roekel's Lab | `RoekelsLab.nil` | UNVERIFIED | — | |
