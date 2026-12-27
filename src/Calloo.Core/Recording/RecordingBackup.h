#pragma once

#include <filesystem>
#include <span>
#include <string>
#include <vector>

#include <wil/resource.h>

#include "Midi/Song.h"
#include "Slipway.Core/Domain/Result.h"

namespace calloo
{

// Keeps a recording in a file while it goes on, so that a crash does not take it. The file is always a song
// that Calloo can open: the one that was played to, and one more track that breaks off.
//
// The file stays when this object goes. It is removed once the user has saved the song or does not want it.
class RecordingBackup
{
public:
    // Creates the folder as well.
    [[nodiscard]] static slipway::Result<RecordingBackup> Start(const std::filesystem::path& folder,
                                                                const SongContent& song);

    // Everything beyond what was written before. events only ever grows. Throws if Windows cannot write.
    void Write(std::span<const TrackEvent> events);

    [[nodiscard]] const std::wstring& Path() const noexcept;

private:
    RecordingBackup(std::wstring path, wil::unique_hfile file) noexcept;

    std::wstring m_path;
    wil::unique_hfile m_file;
    size_t m_written{};
    int64_t m_tick{};
};

// Those that nobody has saved or removed, from the oldest to the newest one. Only at the start of the program,
// before it records anything.
[[nodiscard]] std::vector<std::wstring> LeftRecordings(const std::filesystem::path& folder);

} // namespace calloo
