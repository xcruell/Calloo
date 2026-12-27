#pragma once

#include <span>
#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// Notes that are struck together, from the lowest to the highest one. Those of somebody who played them are
// never exactly at the same time. Drums are left out.
[[nodiscard]] std::vector<std::vector<Note>> StrikesOf(const Song& song);

} // namespace calloo
