#pragma once

#include <cstdint>
#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// The keys of a piano with 88 of them.
inline constexpr uint8_t LowestPianoKey = 21;
inline constexpr uint8_t HighestPianoKey = 108;

struct KeyRange
{
    uint8_t lowest{LowestPianoKey};
    uint8_t highest{HighestPianoKey};

    [[nodiscard]] bool operator==(const KeyRange&) const = default;
};

[[nodiscard]] constexpr bool IsBlackKey(int key) noexcept
{
    // C sharp, D sharp, F sharp, G sharp and A sharp.
    return ((1 << key % 12) & 0b010101001010) != 0;
}

// Whole octaves with all notes of the song, but at least four of them. Drums do not count.
[[nodiscard]] KeyRange KeysOf(const Song& song);

// How much happens in each of so many equal parts of the playing time, from 0 to 1.
[[nodiscard]] std::vector<float> DensityOf(const Song& song, size_t parts);

} // namespace calloo
