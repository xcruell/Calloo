#pragma once

#include "Editing/NoteChange.h"

namespace calloo
{

// The first one only removes notes that are there twice. Each further one leaves fewer notes in a chord.
inline constexpr int LeastSimplification = 1;
inline constexpr int MostSimplification = 4;

// Only removes notes. The highest one and the lowest one of each chord stay, because they are usually the
// melody and the bass.
[[nodiscard]] NoteChange Simplify(const Song& song, int strength);

} // namespace calloo
