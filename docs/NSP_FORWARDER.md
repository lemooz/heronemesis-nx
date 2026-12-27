# NSP Forwarder Guide — Marvel Nemesis NX

## Why no fake/prebuilt NSP is bundled

A legitimate Nintendo Switch installable `.nsp` forwarder (pointing the Horizon Home Menu directly to `sdmc:/switch/MarvelNemesisNX/MarvelNemesisNX.nro` with full application memory) requires **console-derived encryption keys** (`prod.keys` dumped from your own Switch via Lockpick_RCM) to sign and encrypt the NCA/PFS0 container.

This project does **not** include Nintendo keys, does **not** fabricate an empty/renamed `.nro`, and does **not** bundle any copyrighted game data.

## Recommended Launch Method (No NSP Required)

1. Copy the local `switch/MarvelNemesisNX/` folder to the root of your Switch SD card (`sdmc:/switch/MarvelNemesisNX/`).
2. Hold **R** while launching any installed game to open the Homebrew Menu in **Title Takeover** mode (full application RAM; do NOT use Applet/Album mode).
3. Launch **Marvel Nemesis NX** (`MarvelNemesisNX.nro`).

## Generating a Legitimate Forwarder NSP Locally (Optional)

If you want a Home Menu tile on your own Atmosphère console:

1. Dump your own console's `prod.keys` using **Lockpick_RCM**.
2. Use **nspForwarder** (`https://nsp-forwarder.n8.io/`) or **SAK (Switch Army Knife)** / **hacBrewPack** with:
   - **NRO Path**: `/switch/MarvelNemesisNX/MarvelNemesisNX.nro`
   - **Title Name**: `Marvel Nemesis NX`
   - **Author**: `MarvelNemesisNX`
   - **Version**: `0.1.0`
   - **Icon**: 256×256 JPEG (optional)
   - **Keys**: your own `prod.keys`
3. Install the resulting `.nsp` via DBI or Tinfoil on your Switch, keeping `sdmc:/switch/MarvelNemesisNX/` on the SD card (the forwarder only launches the NRO and reads your local `game/`, `saves/`, `cache/`, and `logs/` folders).
