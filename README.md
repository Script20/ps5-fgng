<p align="center">
  <img src="docs/readme/banner.png" alt="FGNG, FrameGen NextGeneration, fixed by Script: 30 to 60, 40 to 120 and 60 to 120 frames a second" width="100%">
</p>

<p align="center"><b>English</b>
<p align="center">
  <a href="https://github.com/Script20/ps5-fgng/releases/latest"><img src="https://img.shields.io/github/v/release/Script20/ps5-fgng?style=flat-square&color=0000ff&label=release" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0-3a3a40?style=flat-square" alt="License: GPL-3.0"></a>
  <img src="https://img.shields.io/badge/firmware-up%20to%2014.42-3a3a40?style=flat-square" alt="Firmware up to 14.42">
  <img src="https://img.shields.io/badge/game-01.002.001%20%C2%B7%2001.003.001-3a3a40?style=flat-square" alt="Game 01.002.001 and 01.003.001">
</p>

<p align="center">
  <b>Frame generation for GTA VI on a jailbroken PS5 or PS5 Pro.</b><br>
  30 → 60 on a 60 Hz screen, 40 → 120 or 60 → 120 on a 120 Hz one. Set it from the game's own menu, or from your phone.
</p>

<p align="center">
  <a href="https://github.com/thanhsondev/ps5-fgng/releases/latest"><b>Download</b></a> ·
  <a href="#getting-started"><b>Getting started</b></a> ·
  <a href="#lossless-scaling-lsfg-40"><b>LSFG 4.0</b></a> ·
  <a href="docs/REFERENCE.md"><b>Reference</b></a>
</p>

> [!NOTE]
> **This is a fork, fixed by Script.** Original folk by: [PSVIETHOA](https://github.com/thanhsondev/ps5-fgng). It adds firmware 14.42, the game's 01.003.001 beside
> 01.002.001, and repacked and translated copies. FGNG itself is by bsk193 and Sword:
> [Swordpdf/ps5-fgng](https://github.com/Swordpdf/ps5-fgng). What changed: [docs/PSVIETHOA.md](docs/PSVIETHOA.md).

## Settings

<p align="center"><img src="docs/readme/settings.png" alt="The settings page on a PC and on a phone: a live view of the frame rate at 30 to 60, sections on the side, search, and the Preset, Frame Generation and Frame Rates settings" width="100%"></p>

- **In the game:** pause, then Settings > **FGNG Settings**. **FGNG Graphics** beside it is the game's hidden Graphics page.
- **On a phone or PC:** scan the QR code in the game's menus. The page shows the live frame rate and has every setting,
  with search.
- **Also there:** an FPS counter and frame-time graph, PSSR 35 % or 50 % on a Pro, no motion blur, vignette or lens flare,
  field of view, and your own XML patches.
- **Read only** on the page means it is locked. Enter the 6-digit key shown on the TV under the QR code.

## How it works

<p align="center"><img src="docs/readme/how-it-works.png" alt="Three modes on one time line. 30 to 60: one added frame between two frames of the game. 40 to 120: two added frames. 60 to 120: one added frame. Every frame is an even step apart" width="100%"></p>

1. **Read.** Each finished frame of the game, with its motion vectors and depth (MOTION) or by optical flow (FSR 3.1, LSFG 4.0).
2. **Build.** One or two frames in between, on the PS5's GPU. With MOTION and FSR3 the HUD comes from the real frame,
   through masks of the game's own UI layer.
3. **Pace.** Every frame goes to the screen at an even step, or at the game's own pace on a VRR screen.

## Download

| File | What it is |
|---|---|
| [**ps5-fg-ng-1.0.0-psvh1.elf**](https://github.com/thanhsondev/ps5-fgng/releases/download/v1.0.0-psvh1/ps5-fg-ng-1.0.0-psvh1.elf) | **FGNG**, with MOTION and FSR3 |
| [**ps5-fg-ng-1.0.0-psvh1-lsfg4.elf**](https://github.com/thanhsondev/ps5-fgng/releases/download/v1.0.0-psvh1/ps5-fg-ng-1.0.0-psvh1-lsfg4.elf) | FGNG with LSFG 4.0 in MOTION's place. Needs [a pack you make yourself](#lossless-scaling-lsfg-40) |

Send one of the two, not both. The [release page](https://github.com/thanhsondev/ps5-fgng/releases/latest) has the checksums and says what has run on a console.

## Getting started

You need a jailbroken PS5 or PS5 Pro with an ELF loader on port 9021, **ShadowMount+** running, and the game at
01.002.001 (PPSA38500) or 01.003.001 (PPSA01547 or PPSA38500).

1. Close the game and send the `.elf` to port 9021, or put it in your payload manager's autoload after ShadowMount+.
2. Wait for the message that ends in **Fixed by PSVIETHOA**, then start the game.
3. Pause: Settings > **FGNG Settings**. The **Auto** preset picks the frame rates for your console and screen.

Send the file again after the console restarts. **Updating**, also from the official FGNG: close the game and send the new
file; your settings are kept. **Coming from ps5-mvfg:** take it out of your autoload and restart the console first.

On a base PS5 or Slim, start with **30 to 60** and **Launch Render Size 1080p**, then raise the size step by step. On a Pro,
for 4K at 60 FPS: **30 to 60**, **PSSR 50 %** and **Graphics PS5 Pro**.

## Lossless Scaling (LSFG 4.0)

FGNG ships nothing of Lossless Scaling. You make one file, `lsfg4.ngp`, from your own copy. `Lossless.dll` itself never
goes on the console.

1. Open the [pack builder](https://swordpdf.github.io/ps5-fgng/builder/) on a PC. It works in the browser and uploads nothing.
2. Choose the resolution your PS5 sends to the screen, and a **flow scale**: 25 % on a base PS5 or Slim, 50 % on a Pro.
3. Drop in `Lossless.dll` 3.3.0.0 (Steam: Manage > Browse local files) and download `lsfg4.ngp`.
4. Close the game and copy the file by FTP to `/data/ps5-fg-ng/lsfg4.ngp`.
5. Send the **lsfg4** `.elf` and set **Generator** to **MOTION**: LSFG 4.0 runs in its place.

`status.txt` in that folder says `lsfg4=state 3` when it runs. LSFG 4.0 has no UI masks, so the HUD can smear, and
it is heavy on the GPU; FSR3 stays one setting away. Measurements: [docs/LSFG4.md](docs/LSFG4.md). Do not share `Lossless.dll` or the pack.

## Problems

`/data/ps5-fg-ng/status.txt` says what FGNG did and why. `report.zip` beside it is what a report needs; it holds no account
name, IP address or console id. See the [known issues](docs/REFERENCE.md#known-issues) first.

Problems with this fork go to [PSVIETHOA](https://psviethoa.com), not to the original authors.

## Building and the source

`make all` builds everything and runs the tests on a PC; the [reference](docs/REFERENCE.md#build) lists the tools.
`loader/` is the file you send, `core/` runs in the game, `shaders/` holds the generators' GPU code.

`main` is the source of the LSFG 4.0 file. The source of the file without it is the tag
[v1.0.0-psvh1](https://github.com/thanhsondev/ps5-fgng/tree/v1.0.0-psvh1).

## Credits

FGNG is written by [bsk193](https://github.com/bsk193) and [Sword](https://github.com/Swordpdf). It follows
[ps5-mvfg](https://github.com/Swordpdf/ps5-fgng/tree/v0.9) (this repository, named ps5-mvfg, up to v0.9) and its
[contributors](https://github.com/Swordpdf/ps5-fgng/tree/v0.9#contributors): arctco's FSR3 and Anti-Lag pacer and
VibePorter's exact UI masks are carried here. FSR 3.1 comes from the AMD FidelityFX SDK (MIT). The game patches and
their authors, and VI-Patch (ZiZc3), the method of the menu tab: [reference, Credits](docs/REFERENCE.md#credits).
FGNG contains nothing of Lossless Scaling.

This fork: Script. The profiles of 01.003.001 are jamesst20's
([PR #281](https://github.com/Swordpdf/ps5-fgng/pull/281)). The settings page's design pass used the
[unslop](https://github.com/heydamir/unslop) skill by Damir Sokolovsky (CC BY 4.0).

## License

GPL-3.0-or-later ([LICENSE](LICENSE)). The settings card's letters are Ubuntu Sans, under the Ubuntu Font Licence 1.0
(`assets/card_glyphs.LICENCE.txt`).
