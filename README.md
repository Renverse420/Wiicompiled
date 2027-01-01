# WiiCompiled for Luminous Redux and CTGP Classic

This is a fork of [WiiCompiled](https://github.com/patchzyy/Wiicompiled), patchzyy's native PC port of Mario Kart Wii.
The [Luminous & Classic Launcher](https://github.com/Renverse420/Luminous-Classic-Launcher) uses it to build the Windows
and Mac versions of two custom track packs, [Luminous Redux and CTGP Classic](https://github.com/Renverse420/CTGP-C-Luminous-Pulsar).

> [!IMPORTANT]
> **You only want to play?** Get the [launcher](https://github.com/Renverse420/Luminous-Classic-Launcher/releases/latest).
> It downloads what it needs from here by itself. The setups on this fork's Releases page are not meant to be run by hand.
>
> **You want the original game or Retro Rewind?** Use the original [WiiCompiled](https://github.com/patchzyy/Wiicompiled)
> with [Wheel Wizard](https://github.com/TeamWheelWizard/WheelWizard). This fork is only tested with the two packs. Please
> report its problems [here](https://github.com/Renverse420/Luminous-Classic-Launcher/issues) and not to patchzyy.

| Luminous Redux as a Windows program | NVIDIA's models for DLSS in the F10 bar |
| :---: | :---: |
| ![Luminous Redux as a Windows program](https://raw.githubusercontent.com/Renverse420/Luminous-Classic-Launcher/dad2ebc2/docs/images/native-luminous.jpg) | ![The list of NVIDIA's models](https://raw.githubusercontent.com/Renverse420/Luminous-Classic-Launcher/dad2ebc2/docs/images/dlss-models.jpg) |

## What is different here

The changes are in the branch `luminous-classic`, on top of WiiCompiled 0.9.14, commit by commit. `main` is patchzyy's
own. What changes in the renderer is in a fork of its own, [aurora-wiicompiled](https://github.com/Renverse420/aurora-wiicompiled).

For everything that is built with it:

- **Enhanced Frame Interpolation:** as many pictures a second as the monitor shows, or any number from 61 to 1000. Karts,
  wheels, characters, items, effects, moving textures and the HUD are all where they belong in the pictures in between, and
  a shorter delay can be picked. patchzyy merged this into WiiCompiled itself on 2026-12-29
  ([#530](https://github.com/patchzyy/Wiicompiled/pull/530)).
- **NVIDIA DLSS** on Windows with a GeForce RTX card: Super Resolution (DLAA down to Ultra Performance), Frame Generation
  from the RTX 40 series on, and a list of NVIDIA's models, all in the F10 bar. Nothing of NVIDIA's is in this repository or
  its releases. The launcher gets NVIDIA's files by itself. For a build of your own, take `nvngx_dlss.dll` and
  `nvngx_dlssg.dll` from [NVIDIA's DLSS repository](https://github.com/NVIDIA/DLSS/tree/main/lib/Windows_x86_64/rel), where
  their license is too, and put them next to the game or into the folder that `dlss_root` under `[paths]` in `Config.toml`
  names. The first start with them compiles all shaders once more, even while DLSS is off.
- **The Korean disc** (`RMCK01`) as a fourth release, next to PAL, NTSC-U and NTSC-J. Retro Rewind has no code for it, so
  that disc gives the plain game, or a mod that has.
- **Discord never holds the game up.** Without an answer from it, the game used to stand still for a second at every
  loading screen where a mod says what the player is doing.
- **The mouse in the menus.** It moves the hand that a Wii Remote has there, with A on the left button and B on the right
  one, also while the player holds a gamepad. Whatever was used last has the selection. In the races the mouse's buttons
  stay what the player has set. F10 > Controller settings has a switch for it.
- **Typing friend codes:** Enter and Escape are OK and Back on the game's number pad now. What is typed there is no longer a
  button of the controller as well.

For mods:

- Every function that a mod reaches through a pointer is translated. The translator guessed some of them, and a call to one
  that it missed ended the game.
- A mod that writes into the game's instructions no longer ends the game, where the translator can tell the address from the
  code in front of the write. Such a write has no effect in a translated game.
- Without Retro WFC's login code (its "payload") a mod can still be built. It then shows the game's own connection error on
  Retro WFC. Before, going online ended the game.
- That code also stays out of the way of consoles that connect to each other directly, without a server.
- A keyboard or number pad that a mod has in the game can take what is typed on the computer's keyboard: command `0x102` of
  `/dev/dolphin` (see `runtime/src/hle/storage/nand_isfs.cpp`).
- The name and the icon of a mod's program are build options: `MKW_MOD_NAME` and `MKW_MOD_ICON`.

Each commit says more about what it does and why.

## Credits and license of this fork

WiiCompiled is patchzyy's and its contributors' work, and under the [GNU General Public License v3.0](LICENSE). This fork
changes it since December 2026 and is under the same license. The renderer is
[aurora](https://github.com/encounter/aurora) by Luke Street (encounter) and contributors, in patchzyy's version, under the
MIT License. Everything else that is used is in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md), and the launcher's README
[names the sources](https://github.com/Renverse420/Luminous-Classic-Launcher#credits) that the changes are built on.

**What follows is WiiCompiled's own README, unchanged.** "This repository" and the downloads in it are patchzyy's.

---

<img width="4190" height="1232" alt="wiicomplogofinalfinalfinalev2MADEBY_INKWRECK_plzcredit" src="https://github.com/user-attachments/assets/df7a3f2e-5336-479a-b4c0-968dd578726d" />

# WiiCompiled

<p align="center">
  <a href="https://github.com/patchzyy/Wiicompiled/releases"><img alt="Windows 10 / 11, x64" src="https://img.shields.io/badge/Windows-10%20%2F%2011%20%C2%B7%20x64-0078D4"></a>
  <a href="https://github.com/patchzyy/Wiicompiled/releases"><img alt="Linux, x64 / ARM64" src="https://img.shields.io/badge/Linux-x64%20%2F%20ARM64-FCC624?logo=linux&amp;logoColor=white"></a>
  <a href="https://github.com/patchzyy/Wiicompiled/releases"><img alt="macOS 14+, Apple Silicon" src="https://img.shields.io/badge/macOS-14%2B%20%C2%B7%20Apple%20Silicon-0A84FF?logo=apple&amp;logoColor=white"></a>
</p>
<p align="center">
  <a href="#building-from-source"><img alt="PowerPC static recompilation" src="https://img.shields.io/badge/PowerPC-static%20recompilation-FF9F0A"></a>
  <a href="#retro-rewind"><img alt="Retro Rewind supported" src="https://img.shields.io/badge/Retro%20Rewind-supported-FF375F"></a>
  <a href="https://github.com/TeamWheelWizard/WheelWizard/releases"><img alt="Install with Wheel Wizard" src="https://img.shields.io/badge/install%20with-Wheel%20Wizard-8B5CF6"></a>
  <a href="https://github.com/patchzyy/Wiicompiled/releases"><img alt="Total downloads" src="https://img.shields.io/github/downloads/patchzyy/Wiicompiled/total?color=00B8D9&amp;logo=github"></a>
  <a href="LICENSE"><img alt="License: GPLv3" src="https://img.shields.io/badge/license-GPLv3-2EA44F?logo=gnu&amp;logoColor=white"></a>
</p>

A native PC port of Mario Kart Wii, made with static recompilation.

There's no emulator in the loop, no interpreter, no JIT, no PowerPC
anywhere at runtime.

> [!IMPORTANT]
> There is no Nintendo code, no assets and no game data anywhere in this project or its releases.
> You need your own legally dumped copy of the PAL, NTSC-U, or NTSC-J version of the game. Setup only ships the
> toolchain, the translation runs on your machine against your disc image, and nothing ever gets
> uploaded.

[What is a github, I just want to play](https://github.com/TeamWheelWizard/WheelWizard/releases/latest)

---

## What it does

**Unlocked framerate with interpolation.** 
The original game is hard-locked to 60 fps. The runtime can generate interpolated frames in between, so on a
120/144 Hz monitor things genuinely look smoother.

> [!WARNING]
> Interpolation is experimental right now and will show artifacts in specific scenarios.

**Any aspect ratio you want.** 
Drag the window bigger, wider, whatever, the camera adjusts
live.

**Native rendering via aurora.** 
The graphics layer is built on
[aurora](https://github.com/encounter/aurora). Aurora is a source-level GameCube & Wii compatibility layer.

**High internal resolution.** 
Play at several times the console's resolution.

**Music ducking.** 
Start playing something else, Spotify, a YouTube video, and
the game automatically mutes its own music until the other audio stops. Optional, if you'd
rather it didn't. Windows uses system media controls and Linux uses MPRIS players.
On macOS 14.2 or later, this detects other apps with active audio output and excludes
the game's own audio. Apps that keep an output stream running silently can keep
game music muted even when nothing is audible.

**An in-game settings bar.** 
Press **F10** while the game window has focus:
- Internal resolution
- FPS counter
- MetalFX spatial upscaling on supported macOS GPUs
- Controller assignment for all four ports
- Full per-controller button mapping, including the bumpers
- Dolphin-syntax input expressions and GCPadNew.ini import
- Controller vibration on/off
- Volume, instant mute, and the music ducking toggle

Everything you change is saved to `Config.toml` on the spot and restored next launch.

**Dolphin-compatible input expressions.** 
Each GameCube control can carry an expression in Dolphin's input syntax, with the same operators
and the same functions.
A Dolphin `GCPadNew.ini` can be imported directly from the F10 bar.

**Vibration toggle.** 
Force feedback can be turned off for every port at once.
The official Wii U / Switch GameCube adapter (WUP-028) works too; as with Dolphin, on Windows the
adapter must be switched to the WinUSB driver once (Zadig).

**Real Wii Remotes over Bluetooth.**
Pair a Wii Remote with Windows (Settings > Bluetooth > Add device, press 1+2 or SYNC, leave the
PIN empty)

Known limitations of the Wii Remote path:
- No IR pointer yet: menus are navigated with the D-pad and A (the game treats the remote as
  pointing away from the screen).
- Battery level is not reported to the game and the remote's speaker is not implemented.
- Only the Wii Remote's own accelerometer is calibrated; the Nunchuk's uses SDL's fixed zero point.
- The Classic Controller's L/R triggers reach the game as digital (full pull on click): SDL does not
  expose their analog travel.
- Turn the Wii Remote support off in that menu if you use a Mayflash DolphinBar, which already
  presents the remote as a regular gamepad.

## Requirements

- Windows 10 or 11, 64-bit
- GPU: GTX 1650 / RX 6400 / Arc A310 or higher
- CPU: Intel Core i5-8400 / AMD Ryzen 5 2600 (4c/6c, ~3.5GHz+) or higher
- About 20 GB of free disk space during installation (Final game size ~5 GB)
- macOS 12 (Monterey) or later on Apple Silicon (`arm64`) or Intel (`x86_64-v3`); pre-Haswell Intel CPUs are unsupported
- On macOS, a Metal-capable GPU and Apple Xcode Command Line Tools (Setup opens Apple's installer when they are missing)
- A clean, unmodified **PAL `RMCP01`**, **NTSC-U `RMCE01`**, or **NTSC-J `RMCJ01`** disc image of Mario Kart Wii, dumped by you. ISO, GCM,
  GCZ, CISO, WBFS, WIA and RVZ are accepted.

> [!NOTE]
> GPU/CPU minimums are set by driver support and D3D12/Vulkan feature requirements, not by the game's actual demands.

Only the clean PAL, NTSC-U, and NTSC-J revisions will work. Anything else (NTSC-K, patched executables) is rejected outright.

> [!NOTE]
> Nobody here will tell you where to get the game. Dumping your own disc is on you, and links to
> game files won't be provided or tolerated.

## Installing

For an easy experience, use [Wheel Wizard](https://github.com/TeamWheelWizard/WheelWizard). Pick your clean PAL `RMCP01`, NTSC-U `RMCE01`, or NTSC-J `RMCJ01`
image under Settings, turn on **WiiCompiled (beta)**, and hit install from the Home page.
Wheel Wizard downloads the setup tool from this repo and walks you through install, updates and
launching. The backend itself is deliberately command-line only, Wheel Wizard is a wrapper around it.

### macOS

Download `WiiCompiled-Setup.pkg` from this repository's Releases page and open it. The universal
package selects the appropriate bundled tools for the host architecture, supporting both Apple Silicon (`arm64`)
and Intel (`x86_64`) Macs. It installs **WiiCompiled Setup** in Applications; open that app, choose
your clean PAL `RMCP01`, NTSC-U `RMCE01`, or NTSC-J `RMCJ01` disc image, and select either the base game or Retro Rewind. For Retro Rewind, choose the `RetroRewind6` folder
or its parent folder.

Setup verifies and extracts the image locally, then translates and compiles the native app on your
Mac. On a first run it may ask macOS to install Xcode Command Line Tools; complete Apple's installer,
then open Setup again. When the build completes, Setup asks for administrator approval once to install
`WiiCompiled.app` (and, if selected, `RetroRewind.app`) in `/Applications`.

Setup opens Terminal while it works, so the extraction and build progress—and any error that needs
reporting—remain visible.

> [!CAUTION]
> Only take builds from this repository's
> [Releases](https://github.com/patchzyy/Wiicompiled/releases) page. If someone's sharing an
> installer through Discord or some random download site, don't touch it!!

## A note on related projects

WiiCompiled, Wheel Wizard, Retro rewind and other related projects are developed
**independently** and each has its **own** contribution rules and all have their own
rules. What applies here does not automatically apply there,
and vice versa. Check each project's own CONTRIBUTING and README files.

## Retro Rewind

[Retro Rewind](https://wiki.tockdom.com/wiki/Retro_Rewind), ZPL's Mario Kart Wii mod distribution,
can be built as its **own static profile**: instead of applying `Code.pul` as runtime patches,
the Kamek/Pulsar code is statically translated together with the base game into a separate native
executable.

Wheel Wizard drives this too.

## Building from source

Owning the game is still required even if you compile everything yourself.

You'll need: .NET 8 SDK, CMake, Ninja, and LLVM/Clang (the shipped build uses LLVM-MinGW targeting
`x86-64-v3`).

Build the translator:

```powershell
dotnet build translator/Translator.sln -c Release
```

The default test suite needs no binaries and no host C++ compiler, so you can hack on the
translator without any game data around.

For everything beyond that, feeding in your own `main.dol`/`StaticR.rel`, running the
translation, generating the manifest and build graph, and compiling, see [`translator/README.md`](translator/README.md).

For a step-by-step guide on compiling both WiiCompiled and Retro Rewind from source on macOS (Apple Silicon), see the [macOS Build Guide](docs/building-macos.md).

## FAQ

**Is this an emulator?**
No. Everything is compiled to native code before you ever press play. At runtime there's nothing
emulating a Wii CPU or GPU.

**Do you provide the game?**
No. Don't ask. Nothing in this repo or any release contains Nintendo code or assets.

**Why does setup take so long?**
Because we **don't** ship the translated binary, most other recomp projects do, but we
don't want to risk it right now, setup has to run a static recompiler over the whole game
and then throw a C++ compiler at the result. It's a **one-time cost** on your machine.

**Which game version works?**
Clean PAL `RMCP01`, NTSC-U `RMCE01`, and NTSC-J `RMCJ01`. NTSC-K `RMCK01` and modified executables are **rejected**. Translating
them against the wrong manifest would give you a subtly broken game that's miserable to debug for us.

**Can I recompile other GameCube/Wii games with it?**
The translator itself handles DOLs and RELs generically, see
`projects/examples/generic-dol.yml`. The catch is that a *playable* port also needs a runtime:
audio, input, GX, everything the game touches.

**The game crashed / stopped with an error.**
Errors are deliberately loud instead of quietly swallowed. Send a report along with the run log
from `%LOCALAPPDATA%\WiiCompiled\Logs`.

**Will you fix original bugs?**
Not in the base game, behavior identical to real hardware is the goal. Only report things where this port differs
from the original game. As for Retro Rewind, some base-game behavior **is** patched, so if it differs from the
base game, that's normal. If Retro Rewind behavior differs between Dolphin/Wii and WiiCompiled, open an issue on GitHub.

**How accurate are the physics?**
100% - this is proven by in-game ghosts. Since ghosts are replay files based on inputs rather
than tracked positions, matching ghosts prove the physics match across Dolphin/Wii/WiiCompiled.

**Is it done?**
Not fully. The game is in a state where everything should be playable and the physics do match
100% with the original game, but compatibility, rendering, networking and performance are all
actively being worked on. If you do find an issue, we strongly encourage you to open one on
GitHub so we can take a look at it.

## AI usage
AI coding tools were used during development of this project. 
All translated output is verified against real hardware behavior and most importantly, physics accuracy is proven synced across Wii, Dolphin, and WiiCompiled (see FAQ). 

## Credits
- **inkwreck** - making the logo
- **[aurora](https://github.com/encounter/aurora)** - the GX rendering/windowing backend this
  project's whole graphics layer sits on. MIT licensed.
- **[Dawn](https://dawn.googlesource.com/dawn)** - Google's WebGPU implementation, powering
  aurora's Direct3D, Vulkan and OpenGL backends.
- **[Dolphin Emulator](https://github.com/dolphin-emu/dolphin)** - an invaluable reference for Wii
  hardware behavior during development, plus the source of the free DSP coefficient ROM and the
  unmodified default WiiConnect24 bootstrap tree bundled with the runtime.
- **[Retro Rewind](https://wiki.tockdom.com/wiki/Retro_Rewind)** by ZPL and team - the mod
  distribution this project supports.
- **[Wheel Wizard](https://github.com/TeamWheelWizard/WheelWizard)** - the mod manager this
  project integrates with as a launch backend.
- Everyone in the static recompilation community.

Bundled third-party components and their licenses live in
[`THIRD-PARTY-NOTICES.md`](THIRD-PARTY-NOTICES.md).


## License

WiiCompiled is free software: you can redistribute it and/or modify it under the terms of the
[GNU General Public License, version 3](LICENSE) as published by the Free Software Foundation.

WiiCompiled is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without
even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
General Public License for more details.

Any mkwii distribution making use of WiiCompiled must be licensed under GPL v3.0 or a more permissable license

Not affiliated with, endorsed by, or associated with Nintendo. Mario Kart Wii is a trademark of
Nintendo. No Nintendo intellectual property is contained in, distributed with, or obtainable
through this project.
