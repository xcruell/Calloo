<div align="center">

<img src="assets/icons/app/calloo.svg" width="112" alt="Calloo logo">

# Calloo

**Watch, practice and edit MIDI files as notes that fall onto a piano.**

[![Release](https://img.shields.io/github/v/release/xcruell/Calloo?style=for-the-badge&color=3A9BF5)](https://github.com/xcruell/Calloo/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/xcruell/Calloo/total?style=for-the-badge&color=2CC9B5)](https://github.com/xcruell/Calloo/releases)
![Windows 10 | 11](https://img.shields.io/badge/Windows-10%20%7C%2011-0078D4?style=for-the-badge)
![C++20](https://img.shields.io/badge/C%2B%2B-20-9A6BF5?style=for-the-badge)
[![License](https://img.shields.io/github/license/xcruell/Calloo?style=for-the-badge&color=F2793A)](LICENSE)

[**Download**](https://github.com/xcruell/Calloo/releases/latest) · [What it can do](#what-it-can-do) · [Screenshots](#screenshots) · [Build](#build-it-yourself) · [Translations](#translations)

<img src="docs/screenshots/play.png" width="900" alt="Notes in three colors falling onto a piano, with the pressed keys lit up">

</div>

Open a MIDI file and it plays: the notes fall, the keys light up, and it sounds like a real piano. From there you can slow it down, learn it with your own keyboard, or change it.

A calloo is a long-tailed duck, named after its melodious call.

> [!NOTE]
> Calloo is new. If a file sounds wrong or something breaks, please [tell me](https://github.com/xcruell/Calloo/issues).

## Install

Get the newest version from the [releases](https://github.com/xcruell/Calloo/releases/latest). There are two downloads with the same program inside:

- **`Calloo-<version>-x64.zip`** is the one I recommend. Unpack all of it and start `Calloo.exe`.
- **`Calloo-<version>-x64.exe`** is a single file. At the first start it unpacks itself to `%LOCALAPPDATA%\Programs\Calloo`, which a few virus scanners wrongly find suspicious. A newer one replaces the version there.

No administrator rights are needed. Calloo runs on 64-bit Windows 10 22H2 and Windows 11.

Calloo is not signed, so Windows may show a blue warning at the first start. **More info**, then **Run anyway** gets you past it.

To get rid of Calloo, delete its folder. Your settings are in `%APPDATA%\Calloo`, everything else it has stored in `%LOCALAPPDATA%\Calloo`.

## What it can do

### Listen

- Notes colored by track or by hand, with their names if you like
- A piano as wide as the song needs, or all 88 keys
- Piano and drum sounds are built in. You can also load a SoundFont (`.sf2`) of your own. Without one, the other instruments sound like a piano too
- Mute, hide or solo every track
- Full screen, tabs and recently used files

### Practice

- Play along with a MIDI keyboard, the mouse or the keys of your computer
- The music waits until you press the right keys, then shows what was right, early, late or wrong
- Calloo remembers the spots that give you trouble
- Any speed from 25 to 200 %, a metronome, and loops that get faster by themselves

### Edit

- Move, lengthen, add and delete notes, transpose them, change how loud they are
- Fit a song to a smaller keyboard, split it into two hands, or make it easier. You can hear the result before you keep it
- Record what you play as a new track
- Undo as far back as you like

Your files stay untouched. Calloo always saves a copy, and it can even open many damaged files.

## Screenshots

| Practice | Edit |
|:---:|:---:|
| <img src="docs/screenshots/practice.png" alt="The practice mode in light with the color style Coral"> | <img src="docs/screenshots/edit.png" alt="The notes of a song on a grid, ready to be moved"> |

## Privacy

Calloo works offline. The only request it ever makes is the one to GitHub when you click **Check for updates**, and it downloads a new version only after you confirm it. There is no telemetry and no account. It never downloads songs or sounds.

## Build it yourself

You need Windows 10 22H2 or later and Visual Studio 2026 with the workload **WinUI application development**, including **C++ WinUI app development tools** and **Windows 11 SDK (10.0.26100)**.

```powershell
git clone --recurse-submodules https://github.com/xcruell/Calloo
cd Calloo
powershell -ExecutionPolicy Bypass -File run.ps1
```

Clone it with Git, because the source code downloads of GitHub leave out the submodule. If there is a folder `Slipway` beside the one of Calloo, the build uses that one instead. `test.ps1` runs the tests, and [docs/architecture.md](docs/architecture.md) explains how the code is organized.

## More from me

- [Skerry](https://github.com/xcruell/Skerry): a file manager with tabs, split view and a start page of your own
- [Tystie](https://github.com/xcruell/Tystie): a text editor that takes good care of your text

All three are built on [Slipway](https://github.com/xcruell/Slipway), which brings the window, the themes and the settings.

## Credits

Calloo would be silent without [TinySoundFont](https://github.com/schellingb/TinySoundFont), the piano of the FreePats project and the drums of Fluid R3. [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) lists everything with its license.

Calloo itself is under the [MIT license](LICENSE).

## Translations

Calloo comes in 22 languages: English, Chinese (simplified), Czech, Dutch, Finnish, French, German, Hungarian, Indonesian, Italian, Japanese, Korean, Norwegian, Polish, Portuguese (Brazil), Romanian, Russian, Spanish, Swedish, Turkish, Ukrainian and Vietnamese.

**All of them were translated by AI, and no native speaker has read them yet.** Some sentences will sound odd, and some may be plain wrong.

If you spot something in your language, I would be glad about your help. [Open an issue](https://github.com/xcruell/Calloo/issues) with the better wording, or send a pull request if you prefer. Even a single word helps, and I will credit you here for it.

The texts are in [`src/Calloo.Core/Language`](src/Calloo.Core/Language), one file per language. The ones that all my programs share, such as the settings page, are in [Slipway](https://github.com/xcruell/Slipway/tree/main/src/Slipway.Core/Language).
