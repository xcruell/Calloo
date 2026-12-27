#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/OpenSong.h"

namespace calloo
{

// Saves open songs. The file that a song comes from only changes if the user chooses it.
// Use it only on the UI thread.
class SongSaver
{
public:
    // choosePath asks for the name of a file, and runs its argument with the answer unless the user cancels.
    using ChoosePath = std::function<void(const OpenSong& song, std::function<void(std::wstring path)>)>;

    SongSaver(slipway::Notices& notices, slipway::ErrorReporter& errors);

    // For a window. saved runs after each song that was saved.
    void Connect(ChoosePath choosePath, std::function<void()> saved);

    // A copy beside the original. The next time, the same copy is replaced. then only runs if it worked.
    void SaveCopy(const OpenSongRef& song, std::function<void()> then = [] {});
    void SaveAs(const OpenSongRef& song, std::function<void()> then = [] {});

private:
    // Without a path, the copy gets a name that is free.
    winrt::fire_and_forget Save(OpenSongRef song, std::optional<std::wstring> path,
                                std::optional<slipway::FileStamp> expected, std::function<void()> then);

    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    ChoosePath m_choosePath;
    std::function<void()> m_saved;
};

} // namespace calloo
