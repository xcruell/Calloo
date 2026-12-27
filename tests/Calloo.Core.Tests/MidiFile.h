#pragma once

#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

#include "Midi/Song.h"

namespace calloo::tests
{

using Bytes = std::vector<uint8_t>;

// Header and tracks of a file, each track with its right length.
[[nodiscard]] Bytes MidiFile(int format, int division, std::initializer_list<Bytes> tracks);
[[nodiscard]] Bytes Chunk(std::string_view name, const Bytes& data);
void Append(Bytes& target, const Bytes& part);

// A song that is made of notes and tempo changes, with 480 ticks for each quarter.
struct PlannedNote
{
    int64_t start;
    int64_t end;
    uint8_t key;
};

[[nodiscard]] SongRef MakeSong(const std::vector<PlannedNote>& notes,
                               const std::vector<TempoChange>& changes = {}, int64_t endTick = 0);

} // namespace calloo::tests
