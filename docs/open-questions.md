# Open questions

What waits for a decision or for somebody who listens and looks.

## Decided along the way

Easy to change if they are not right.

- **Colors by track** stay the default, because that is the look that was approved. By hand can be chosen.
- **Dragging over the notes in the timeline marks the loop,** a click there jumps, and the slider below still moves
  through the song. A loop always covers whole measures.
- **Speed, loop and tracks belong to the song** and are gone when its tab closes. The metronome and the options of the
  loop belong to the program.
- **The metronome is a short tone,** and not a drum of the SoundFont, because the piano has no drums.
- **Counting in** takes one measure, at every start and before every round of the loop.
- **"Only this one"** makes the others silent and hides them as well.
- **Keys:** Up and Down change the speed, L turns the loop on, A and B set its ends, M turns on the metronome. All of
  them can be changed in the settings.
- **Note names** follow the language: German uses H and B. This can be changed.
- **Editing** has its own bar above the player, and Ctrl+E opens it. The mouse wheel moves through the song, with Ctrl it
  zooms, and with Shift it moves up and down.
- **A new note** goes to the first track that is not a drum, is as long as the grid, and has a velocity of 80.
- **Hands are corrected by painting:** choose a hand in the bar, then drag over the notes.
- **What was undone and saved** counts as unsaved again, so that nothing is lost by accident.
- **Practicing (Ctrl+U)** is an area of its own, next to playing and editing. The visible tracks are silent there, because
  one plays them oneself. W turns waiting on and off.
- **The time window** is 0.25 seconds to each side, and the inner 40 % of it count as right. While the music waits, a key
  that is struck a little ahead of its time is right as well. The keys of a chord have to come within the same time.
- **A measure is difficult** from about one mistake in seven notes on. Early and late notes count 40 % of a mistake,
  1.5 seconds of waiting as much as one. Pauses of more than 10 seconds do not count. The newest round weighs half.
- **The overview** appears at the end of the song, not when one stops earlier or practices in a loop.
- **A changed song starts with an empty history,** because songs are recognized by their content.
- **Recording (R)** goes on after the end of the song, repeats no loop, and adds a new track. Jumping and opening the
  practice area end it. Afterwards the new
  notes are selected, and "Straighten to the grid" is one step that can be undone.
- **The backup of a recording** lies in `%LOCALAPPDATA%\Calloo\recordings` until the song is saved, then in the recycle bin.
- **The computer keyboard (F9)** has two rows of piano keys, like in many music programs. Page Up and Page Down change the
  octave. Letters that play the piano trigger no shortcuts meanwhile.
- **With the mouse,** a key is louder the further down one hits it.
- **Notes that meet** are joined, and a notice says how many. Suggestions say so before they are used; while dragging one
  only sees the notes on top of each other.

## To check by ear and hand

- The editor with the mouse: frame, dragging, making notes longer, double click, painting, dragging over the keys.
- "Split hands" and "Simplify" with real songs. Splitting a song that already has a track for each hand makes it worse,
  because the suggestion only looks at the notes.
- A real MIDI keyboard: from the key to the sound (should be below 20 ms, not measured), pedal, velocity, plugging it out and in
  while something plays, and one that another program is using.
- Recording: is everything where it was played? With a running song, with the metronome, with the pedal.
- Practicing: does waiting feel right, are early and late judged fairly, are the difficult spots the right ones?
- "Detect by pressing keys" for fitting a song to a keyboard.
- The computer keyboard: which chords arrive depends on the keyboard.
- Bluetooth headphones: are sound and picture still together? They report their delay only roughly.
- Clicks or gaps, also while the computer is busy.
- Pulling out headphones, and changing the device in Windows while something plays.
- Marking a loop with the mouse, moving its ends, and whether the way back to its start is seamless.
- The metronome: tone, volume, and whether it feels right together with the music.
- An own SoundFont (.sf2), best a large one, also changing it while something plays.
- "Match picture and sound" with Bluetooth headphones.
- The open dialog, dragging files into the window, the mouse wheel on the stage, all shortcuts, F11 and Esc.
- A second screen with another scaling, a screen with more than 60 Hz, the contrast mode, a screen reader, Windows 11.

## Later

- **Launcher, single program and updates:** Slipway installs updates only for programs with a launcher and a folder `app`, like
  Skerry. The launcher exists only in Skerry. Calloo and Tystie need the same, so it should move to Slipway before the first
  release. Until then `package.ps1` makes a plain folder and a zip file.
- The credits under "About Calloo" have the heading "Icons" of Slipway, although they name the sound as well.
- In the light mode, the active tab of Slipway is hard to tell from the others.
- Slipway shows only one notice at a time. Calloo joins those that belong together.
- **Drums and other instruments** (wanted): the piano that Calloo brings along has none, so drums stay silent and a notice
  says so. An own SoundFont with drums works already. Built in, Calloo needs a second, free SoundFont whose license allows
  passing it on. Size, license and sound have to be compared first, as with the piano.
