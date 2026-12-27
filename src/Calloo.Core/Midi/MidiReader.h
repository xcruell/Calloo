#pragma once

#include <cstdint>
#include <span>
#include <string>

#include "Midi/Song.h"
#include "Slipway.Core/Domain/Result.h"

namespace calloo
{

// What was wrong with a file but could be repaired. The user should know about it.
struct MidiRepairs
{
    // Notes without an end.
    size_t unfinishedNotes{};
    // The length in the file did not fit its content.
    size_t wrongTrackLengths{};
    // Only the beginning could be read.
    size_t cutOffTracks{};
    size_t missingTracks{};

    [[nodiscard]] bool operator==(const MidiRepairs&) const = default;
    [[nodiscard]] bool IsAny() const noexcept;
};

struct LoadedSong
{
    SongRef song;
    MidiRepairs repairs;
};

// Real ones are much smaller.
inline constexpr uint64_t LargestMidiFile = 64ull * 1024 * 1024;

// Reads standard MIDI files of the formats 0 and 1. Fails with Damaged if there is nothing to read, and with
// Unsupported for format 2 and for files that are too large. path is only for the error.
[[nodiscard]] slipway::Result<LoadedSong> ReadMidi(std::span<const uint8_t> bytes, const std::wstring& path);

[[nodiscard]] slipway::Result<LoadedSong> LoadMidi(const std::wstring& path);

} // namespace calloo
