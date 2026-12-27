#pragma once

#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// What an action does to the notes of a song.
struct NoteChange
{
    std::vector<Note> removed;
    // With keys that exist, not before the start, and in tracks that exist.
    std::vector<Note> added;
};

struct ChangedSong
{
    SongContent content;
    // What became of the added notes, by track.
    std::vector<Note> added;
    // How many notes met another one with the same key. Two that start together become one. Otherwise the
    // first one ends where the next one starts, and that one lasts until both would have ended.
    size_t met{};
};

// Everything else in the file stays as it is.
[[nodiscard]] ChangedSong ApplyChange(const Song& song, const NoteChange& change);

} // namespace calloo
