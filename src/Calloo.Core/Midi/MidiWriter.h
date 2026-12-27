#pragma once

#include <cstdint>
#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// The bytes of a standard MIDI file. Reading them results in the same content again.
[[nodiscard]] std::vector<uint8_t> WriteMidi(const SongContent& content);

} // namespace calloo
