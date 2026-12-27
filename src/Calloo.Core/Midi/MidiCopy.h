#pragma once

#include <optional>
#include <string>

#include "Midi/Song.h"
#include "Slipway.Core/Operations/SafeFileWriter.h"

namespace calloo
{

struct SavedMidi
{
    std::wstring path;
    slipway::WrittenFile file;
};

// Replaces only the state that is expected, like WriteFileSafely. Before anything is written, the bytes are
// read again and compared with content.
[[nodiscard]] slipway::Result<SavedMidi> SaveMidi(const SongContent& content, const std::wstring& path,
                                                  const std::optional<slipway::FileStamp>& expected);

// Saves content beside the original as "Song (Calloo).mid", or with the next number that is free. Never
// touches the original.
[[nodiscard]] slipway::Result<SavedMidi> SaveMidiCopy(const SongContent& content,
                                                      const std::wstring& original);

} // namespace calloo
