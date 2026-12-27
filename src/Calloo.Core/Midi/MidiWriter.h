#pragma once

#include <cstdint>
#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// The bytes of a standard MIDI file. Reading them results in the same content again.
[[nodiscard]] std::vector<uint8_t> WriteMidi(const SongContent& content);

// The same with one more track at the end, which is still being recorded. Whatever is appended to it later has
// not been announced, so the reader sees a track that breaks off, and repairs it like any other one.
[[nodiscard]] std::vector<uint8_t> WriteOpenMidi(const SongContent& content);

// An event as it stands in a track, after one at previousTick.
void AppendEvent(std::vector<uint8_t>& bytes, const TrackEvent& event, int64_t previousTick);

} // namespace calloo
