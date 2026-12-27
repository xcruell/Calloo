#pragma once

#include <string>

namespace calloo
{

// The only place that says which octave has which number: the key 60 is C4.
[[nodiscard]] constexpr int OctaveOf(int key) noexcept
{
    return key / 12 - 1;
}

enum class NoteNaming
{
    // B, Bb
    International,
    // H, B
    German,
};

// Without the octave. usesFlats as in KeySignatureMap.
[[nodiscard]] std::wstring_view NameOf(int key, bool usesFlats, NoteNaming naming) noexcept;

} // namespace calloo
