# Calloo

A MIDI player for Windows 10 and 11 that shows the music as notes falling onto a piano. It belongs to the family of
[Skerry](https://github.com/xcruell/Skerry) and is built on [Slipway](https://github.com/xcruell/Slipway).
A calloo is a long-tailed duck, named after its melodious call.

> **In development.** There is no release yet.

## What works

- Opens `.mid` and `.midi` files, also damaged ones as far as possible. Your files are never changed.
- Falling notes in step with the sound, colored by track or by hand, with note names if you like
- A piano with the octaves that the song needs, or with all 88 keys
- Playing, pausing and jumping, with a line that shows where the song is dense
- For practicing: speed from 25 to 200 %, loops that get faster, metronome, and each track silent, hidden or alone
- Editing: move, lengthen, add and delete notes, transpose, change the velocity, undo without a limit
- Fits a song to a smaller keyboard, splits it into two hands, or makes it easier, with a preview you can hear
- Saving a copy. The original stays as it is.
- Playing along with a MIDI keyboard, the mouse or the computer keyboard, and recording it as a new track
- Practicing: the music waits for the right keys, shows what was right, early, late or wrong, and remembers difficult spots
- Full screen, tabs, recently used files, dragging files into the window
- A real piano sound is built in, and you can use your own SoundFonts (`.sf2`)
- Themes, color styles, own shortcuts and 22 languages. All translations were made by AI.

Calloo does not use the network. Only a click on "Check for updates" asks GitHub.

## Building

You need Visual Studio 2026 with "WinUI application development" and "C++ WinUI app development tools".

```powershell
git clone --recurse-submodules https://github.com/xcruell/Calloo
cd Calloo
powershell -ExecutionPolicy Bypass -File run.ps1
```

`test.ps1` runs the tests, `package.ps1` makes a program folder and a zip file. [docs/architecture.md](docs/architecture.md) explains the code.

## License

[MIT](LICENSE). [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) names the works of others, above all TinySoundFont and
the piano of the FreePats project.
