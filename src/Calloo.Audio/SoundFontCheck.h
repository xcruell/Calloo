#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

namespace calloo
{

enum class SoundFontState
{
    Usable,
    Damaged,
    // Packed samples (SF3), which TinySoundFont can only read with another library.
    Packed,
};

struct SoundFontFacts
{
    SoundFontState state{SoundFontState::Damaged};
    uint32_t sampleCount{};
};

// TinySoundFont trusts the tables of a file and would read beyond them. This looks at everything that it
// follows, in the same order, before it gets the file.
[[nodiscard]] SoundFontFacts CheckSoundFont(std::span<const std::byte> bytes);

} // namespace calloo
