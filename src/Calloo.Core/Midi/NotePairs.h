#pragma once

#include <cstdint>
#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// Which events of a track belong together as a note.
struct NotePairs
{
    static constexpr size_t NoEvent = SIZE_MAX;

    struct Pair
    {
        Note note;
        size_t start;
        // The event that ends it: its release, or the same key that is struck again. NoEvent if it lasts
        // until the end of the track.
        size_t end;
    };

    // By their start.
    std::vector<Pair> pairs;
    // Keys that are released without having been struck.
    std::vector<size_t> looseEnds;

    // trackIndex is what its notes contain.
    NotePairs(const Track& track, uint16_t trackIndex);
};

} // namespace calloo
