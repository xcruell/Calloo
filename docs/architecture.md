# Architecture

App → Audio → Core. Core knows neither sound devices nor XAML, Audio knows no XAML. Windows, themes, dialogs, menus,
settings and languages come from Slipway, see its `docs/parts.md`.

## Calloo.Core

| Part | Responsible for |
|---|---|
| `Midi/MidiReader`, `MidiWriter` | Standard MIDI files. The reader repairs what it can and says what it repaired. |
| `Midi/Song` | The tracks as they are in the file, and the notes that they contain. Never changes. |
| `Midi/TempoMap` | The only conversion between ticks, time and seconds. Exact: a tick is a whole number of its units. |
| `Midi/NoteIndex` | Finding the notes of a time span quickly |
| `Midi/SongShape` | How many notes each part of the song has |
| `Midi/MidiCopy` | Saving a song safely, and finding the name of its copy |
| `Midi/MeterMap`, `KeySignatureMap` | Measures and beats, and whether a black key is written with a sharp or a flat |
| `Midi/PartList` | The parts one can hear, see and color separately: a track, or one channel of it |
| `Playback/Score` | The song as a list of messages in playing order |
| `Playback/Sequencer` | Which message belongs to which sample. Speed, loops, silent parts, counting in, and standing still for somebody who practices. |
| `Playback/Metronome` | The sound of the beats |
| `Playback/PartSwitches` | Which parts are silent, hidden or alone, and what follows from it |
| `Playback/PlaybackClock` | The only source for the position in the music |
| `Playback/CommandQueue`, `LatestValue` | Passing something between two threads without waiting |
| `Editing/SongEditor` | The states of a song that is being changed: undo, redo, and whether it is saved |
| `Editing/NoteChange` | Removing and adding notes in the events of a song. Joins notes that meet. |
| `Editing/NoteActions` | What one can do with selected notes, and the lines of the grid |
| `Editing/RangeFitter`, `HandSplitter`, `Simplifier` | Suggestions for the whole song. They change nothing themselves. |
| `Live/LiveInput` | The way of a struck key: at once to the audio thread, and with its time to the UI thread |
| `Live/OnScreenKeyboard` | Which piano key the mouse or a computer key holds |
| `Recording/Recorder` | Turning what somebody plays into a track. A new and empty song. |
| `Recording/RecordingBackup` | A file that grows while somebody records, and finding those that were left over |
| `Practice/PracticeSession` | Compares what is struck with the song. Says when the music may go on. |
| `Practice/PracticeHistory` | Which measures are difficult |
| `Practice/PracticeStore` | One small file for each song, named after its content |
| `Display/RollLayout` | Where the notes are in the editor, and which one is below the mouse |
| `Display/` | Places of the keys, names and colors of notes |
| `Platform/StartFiles` | The files of the command line |
| `Platform/ComputerKeys` | Where a computer key lies and what is written on it |
| `Language/` | All texts, one file per language |

## Calloo.Audio

| Part | Responsible for |
|---|---|
| `SoundFontCheck` | Whether every table of a SoundFont stays within the file |
| `SoundFont` | A sound that is ready to be played. Together with `Synthesizer` the only one that knows TinySoundFont. |
| `Synthesizer` | Turning messages into sound, taking the drums from a second SoundFont if necessary, and fading out when the SoundFont changes |
| `MidiInput` | The MIDI keyboard that is used: choosing it, losing it, and what its messages mean. `MidiPort` is Windows, or a test. |
| `DeviceChanges` | Notices when something is plugged in or out |
| `HandedOver` | Giving an object to the audio thread, and freeing it in the UI thread afterwards |
| `Limiter` | Loud chords stay below the maximum without distortion |
| `AudioOutput` | The device: opening it, losing it, changing to another one, and which frame is audible |
| `Player` | Connects them. The only class of this project that the app uses for playing. |

## Calloo.App

| Part | Responsible for |
|---|---|
| `Rendering/DrawingSurface` | The device, the swap chain and the texts. Everything is drawn on it. |
| `Rendering/NoteRenderer`, `PianoRollRenderer` | One picture of the falling notes, or of the editor. They ask no clock. |
| `Views/StageView` | When a picture is drawn, and for which moment. Playing on its keys with the mouse. |
| `Views/TransportBar` | Play button, time, and the buttons for what one sets while practicing |
| `Views/Timeline` | The line of the whole song, and marking the loop on it |
| `Views/PlaybackPanels` | What opens above these buttons |
| `Views/PianoRollView` | What the mouse does in the editor |
| `Views/EditBar` | The tools of the editor, and trying a suggestion before it is used |
| `Views/MainWindow` | Tabs, full screen, the question before something is lost. Commands and menu are in `MainWindowCommands.cpp`. |
| `Views/AreaSwitch`, `PracticeBar` | Playing, practicing or editing, and the tools and the overview for practicing |
| `Views/NewSongDialog` | Tempo and meter of an empty song |
| `Views/SettingsPage` | The settings that Slipway brings along |
| `ViewModels/PlaybackViewModel` | Open songs, and playing the active one |
| `ViewModels/SongEditing` | The selection and every change to the active song |
| `ViewModels/LivePlaying` | What the user plays, whatever it is played on, and the MIDI keyboard |
| `ViewModels/SongRecording` | Recording into the active song, its backup, and what a crash has left over |
| `ViewModels/Practicing` | Practicing the active song, from the struck key to the history |
| `ViewModels/SongSaver` | Saving a copy, and saving under another name |
| `Composition/UserSettings` | The settings of Calloo, their limits, and how they are stored |
| `Composition/Services` | Everything that lives as long as the program |

## Threads

| Thread | Owns | Must not |
|---|---|---|
| UI | Views, `PlaybackViewModel`, `NoteRenderer`, the outside of `Player` | wait for files or sound |
| Audio (one, in `AudioOutput`) | `Sequencer`, `Metronome`, `Synthesizer`, `Limiter` | allocate, lock, read files, write logs or throw while it renders |
| MIDI (one of Windows for each device) | Nothing. It hands messages to `LiveInput`. | wait or allocate |
| Devices, in `LivePlaying` | `MidiInput`, because some drivers take a while to open | touch the UI |
| Disk, one each in `SongRecording` and `Practicing` | The backup of a recording, the practice data | touch the UI |
| Pool | Reading a file, and waiting for the screen in `StageView` | touch anything else |

The UI thread sends commands through `CommandQueue`. The audio thread answers through `PlaybackClock` and `LatestValue`.
A `Score` lives until the audio thread has taken the next one; the UI thread frees it.

## Decisions

- **The sound is the clock.** The audio thread notes at which frame something starts, jumps or changes its speed. The
  picture asks which frame will be audible when it appears on the screen.
- **The swap chain says when the next picture is due.** `CompositionTarget::Rendering` does not keep pace with the
  screen. Measured on a screen with 60 Hz: 53.6 pictures a second with it, 60.0 without, also with 50,000 notes. On one
  with 240 Hz: 237.
- **The stage is opaque**, because WinUI shows black behind a `SwapChainPanel`. Glass and background pictures end at its
  edge.
- **Drawn only while something moves.** Paused or minimized, nothing is drawn. The device rests after 5 seconds.
- **TinySoundFont, not FluidSynth.** In a comparison by ear, both sounded the same with the piano that Calloo brings
  along. TinySoundFont has the MIT license and is a single file, FluidSynth is LGPL and needs three DLLs.
- **The full Upright Piano KW** (57 MB, CC0) instead of its small version, because it sounds better. GitHub warns about
  files above 50 MB, but accepts them up to 100 MB.
- **The synthesizer is optimized in debug builds too.** Otherwise it would be too slow for the audio thread.
- **The colors of the hands have a fixed luminance** instead of a fixed tone, so that they keep their contrast to the
  background and to each other in every color style.
- **The drums are a SoundFont of their own**, because the piano has none. `fluid-drums.sf2` contains the 31 drum kits of
  Fluid R3 GM (MIT), without its other instruments, which would need more than 85 MB. It also helps out if an own
  SoundFont has no drums.
- **SoundFonts are checked before TinySoundFont reads them**, because it trusts the numbers in the file. A test damages
  a SoundFont in 20,000 ways.
- **The names of the notes are arranged once.** Doing it in every picture took more time than all the rest together.
- **A struck key reaches the sound first.** The UI thread gets it with its time and works out later what was heard at that
  moment. A slow picture therefore changes neither the sound nor the judgement.
- **What is played live has its own channel** (`LiveChannel`), so that the song never cuts it off.
- **The audio thread itself stands still** at the times that it got beforehand, and the UI thread only lets it pass the next
  one. If the UI is late, the music waits a moment too long, but never runs past a note.
- **What the user practices are the visible parts.** They are silent, because the user plays them.
- **Every change makes a new `Song`,** and the audio thread gets it like any other command. The old one stays for undoing.
- **A track counts as one hand,** also if it uses several channels. Only a file with a single track is told apart by its
  channels.
- `NoteRenderer` keeps the keys in the proportions of a real piano and shows only the octaves that a song needs.
