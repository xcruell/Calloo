#pragma once

#include "Editing/NoteChange.h"
#include "Midi/SongShape.h"

namespace calloo
{

inline constexpr int KeysPerOctave = 12;

// What the user does to notes. On the channel of the drums, a key is an instrument, so nothing here changes
// their keys.

[[nodiscard]] std::vector<Note> WithoutDrums(const std::vector<Note>& notes);
// Those that start within these ticks, without drums.
[[nodiscard]] std::vector<Note> NotesWithin(const Song& song, KeyRange keys, int64_t fromTick,
                                            int64_t toTick);

// Whether all keys would still exist.
[[nodiscard]] bool CanTranspose(const std::vector<Note>& notes, int semitones);
[[nodiscard]] NoteChange Transpose(const std::vector<Note>& notes, int semitones);
// As far as all of them can go, so that their distances stay. Drums only move in time.
[[nodiscard]] NoteChange Move(const std::vector<Note>& notes, int64_t ticks, int semitones);
// Moves the ends. No note gets shorter than shortest, unless it was before.
[[nodiscard]] NoteChange Lengthen(const std::vector<Note>& notes, int64_t ticks, int64_t shortest);
[[nodiscard]] NoteChange SetVelocity(const std::vector<Note>& notes, uint8_t velocity);
[[nodiscard]] NoteChange MoveToTrack(const std::vector<Note>& notes, uint16_t track);

// Moves each note to the nearest line of the grid. Its length stays.
[[nodiscard]] NoteChange Straighten(const MeterMap& meter, const std::vector<Note>& notes, int64_t distance);

// The nearest line of the grid, whose lines start anew in each measure.
[[nodiscard]] int64_t NearestLine(const MeterMap& meter, int64_t tick, int64_t distance);
// The one before, or exactly there.
[[nodiscard]] int64_t LineBefore(const MeterMap& meter, int64_t tick, int64_t distance);

} // namespace calloo
