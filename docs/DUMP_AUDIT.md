# Dump Audit — Marvel Nemesis: Rise of the Imperfects (Original Xbox)

## 1. Source Image Verification

- **Source ISO**: `iso/Marvel Nemesis - Rise of the Imperfects (USA).iso` (read-only, unmodified)
- **ISO Size**: `3,249,930,240` bytes (~3.03 GB)
- **Filesystem**: XDVDFS (`MICROSOFT*XBOX*MEDIA` at offset `0x10000`, `root_sector=264`, `root_size=656`)
- **Total Files in ISO**: `12,129` files (`3,084.38 MB` total; `12,127` files / `3,026.44 MB` extracted after excluding Xbox Live dashboard updaters `DashUpdate.xbe` and `Update.xbe`)

## 2. Main Executable (`default.xbe`)

| Field | Value |
| --- | --- |
| File Size | `4,870,144` bytes |
| SHA-1 | `66481feb81d9a00a63f0d2f0a203a297b712cfb5` |
| SHA-256 | `f52938b5a150e841e1a31b7a90c3f25481b8cbde82c30ba9e0aaf7a5e5dde963` |
| Compatibility Check (`15Cyber/marvel-nemesis-recomp`) | **EXACT MATCH** |
| Title ID | `0x4541038A` (`Imperfects`) |
| Region | `0x00000001` (NTSC-U / USA) |
| XDK Version | `5849` |
| Architecture | x86-32 (Intel Pentium III / Celeron, SSE, x87) |
| Base Address / Image Size | `0x00010000` / `0x0055C380` |
| Entry Point (Retail XOR `0xA8FC57AB`) | `0x00113889` |
| Kernel Thunk Table | `0x0040A3E0` |
| Sections | 17 (`.text`, `D3D`, `XONLINE`, `XNET`, `D3DX`, `XGRPH`, `DSOUND`, `XPP`, `.rdata`, `.data`, `XON_RD`, `DOLBY`, `.data1`, `$$XTINFO`, `$$XTIMAGE`, `$$XSIMAGE`, `.XTLID`) |

### Static Recompilation Output (`xbe_recomp`)
- **Functions lifted**: `28,219`
- **x86 instructions lifted**: `1,249,814` (`3,984,703` of `4,166,612` code bytes)
- **Jump tables**: `499` | **Callbacks**: `25` | **`setjmp` resumes**: `3` (`0x3DC621`, `0x3DCF86`, `0x3E251D`)
- **Output partitions**: `128` portable C++ translation units (`x86_recomp.0.cpp` .. `x86_recomp.127.cpp`)

## 3. Asset Inventory

| Category | Extensions | Count | Size | Notes |
| --- | --- | ---: | ---: | --- |
| Audio (SFX / Streams / Voices) | `.asf`, `.ast`, `.abk`, `.abc`, `.mpf` | 1,291 | 1,144.4 MB | EA ASF/EACS & DirectSound banks + `dsstdfx.bin` |
| Music | `.mus` | 25 | 456.9 MB | EA interactive music streams |
| Video / Cutscenes | `.vp6`, `.cut` | 375 | 487.0 MB | On2 VP6 movies decoded in-game + scripted `.cut` scenes |
| Textures | `.xpr`, `.dds`, `.tga`, `.png` | 1,156 | 338.9 MB | Xbox XPR bundles + DXT1/DXT3/DXT5 DDS textures |
| Models / Worlds / Animations | `.nnb`, `.nmb`, `.nod`, `.nad`, `.nak`, `.big`, `.nil`, `.ncl`, `.nsd`, `.npd`, `.nlo` | 8,900+ | 590.0+ MB | EA/Nihilistic geometry, skeletons, animations, arena layouts |
| Shaders | `.xvu`, `.xpu`, `.ps`, `.xsh` | 705 | 6.0 MB | Xbox NV2A vertex shaders & pixel shader combiners |
| Config / Localization | `.ini`, `.cfg`, `.loc`, `.csv`, `.txt` | 70 | 2.2 MB | `Ini/common.ini`, `locale.ini`, `sku.ini`, `loc/` |

## 4. Save Data & Progression

- **Xbox Title ID**: `4541038a`
- **Switch Save Path**: `sdmc:/switch/MarvelNemesisNX/saves/E/UDATA/4541038a/`
- **Cache Path**: `sdmc:/switch/MarvelNemesisNX/cache/` (persistent SPIR-V + deko3d DKSH shader cache)
- **Logs Path**: `sdmc:/switch/MarvelNemesisNX/logs/` (`marvelnemesis_NNN.log` + `stderr.log`)
