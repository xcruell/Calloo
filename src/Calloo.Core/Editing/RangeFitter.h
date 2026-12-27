#pragma once

#include "Editing/NoteChange.h"
#include "Midi/SongShape.h"

namespace calloo
{

// Moves the notes that a keyboard does not have by octaves. What belongs together moves together, as far as
// the range allows it, so that melodies and chords keep their shape. The range has at least one octave.
[[nodiscard]] NoteChange FitToRange(const Song& song, KeyRange range);

} // namespace calloo
