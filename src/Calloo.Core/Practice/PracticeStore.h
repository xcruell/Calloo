#pragma once

#include <filesystem>
#include <optional>
#include <string>

#include "Practice/PracticeHistory.h"
#include "Slipway.Core/Domain/Result.h"
#include "Slipway.Core/Platform/ProgramFolders.h"

namespace calloo
{

// The same for every file with this content, whatever its name is.
[[nodiscard]] std::wstring PracticeNameOf(const SongContent& content);

// Keeps the history of each song in a small file. Call it only on a thread with COM.
class PracticeStore
{
public:
    PracticeStore(std::filesystem::path folder, const slipway::ProgramIdentity& program);

    // name as from PracticeNameOf. Empty if the song was never practiced.
    [[nodiscard]] slipway::Result<PracticeHistory> Load(const std::wstring& name) const;
    // Returns the error that prevented saving, if any.
    [[nodiscard]] std::optional<slipway::FileError> Save(const std::wstring& name,
                                                         const PracticeHistory& history) const;

    [[nodiscard]] const std::filesystem::path& Folder() const noexcept;

private:
    std::filesystem::path m_folder;
    const slipway::ProgramIdentity& m_program;
};

} // namespace calloo
