#include "Recording/RecordingBackup.h"

#include <algorithm>
#include <format>

#include <Windows.h>
#include <wil/result.h>

#include "Midi/MidiWriter.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace calloo
{

namespace
{

constexpr const wchar_t* Extension = L".mid";

void WriteBytes(HANDLE file, const std::vector<uint8_t>& bytes)
{
    DWORD written = 0;
    THROW_IF_WIN32_BOOL_FALSE(
        WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr));
    THROW_HR_IF(HRESULT_FROM_WIN32(ERROR_DISK_FULL), written != bytes.size());
}

// Sorts by time, and tells the user when it was.
std::wstring NameForNow()
{
    SYSTEMTIME now{};
    GetLocalTime(&now);
    return std::format(L"{:04}-{:02}-{:02} {:02}-{:02}-{:02}", now.wYear, now.wMonth, now.wDay, now.wHour,
                       now.wMinute, now.wSecond);
}

} // namespace

RecordingBackup::RecordingBackup(std::wstring path, wil::unique_hfile file) noexcept
    : m_path{std::move(path)}, m_file{std::move(file)}
{
}

slipway::Result<RecordingBackup> RecordingBackup::Start(const std::filesystem::path& folder,
                                                        const SongContent& song)
{
    std::error_code failed;
    std::filesystem::create_directories(folder, failed);
    if (failed)
    {
        return slipway::FileError::FromWin32(static_cast<unsigned long>(failed.value()), folder.wstring());
    }
    const std::wstring name = NameForNow();
    for (int number = 1;; ++number)
    {
        const std::wstring mark = number == 1 ? std::wstring{} : std::format(L" ({})", number);
        std::wstring path = (folder / (name + mark + Extension)).wstring();
        wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_WRITE,
                                           FILE_SHARE_READ, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                                           nullptr)};
        if (file)
        {
            WriteBytes(file.get(), WriteOpenMidi(song));
            return RecordingBackup{std::move(path), std::move(file)};
        }
        if (const DWORD error = GetLastError(); error != ERROR_FILE_EXISTS)
        {
            return slipway::FileError::FromWin32(error, path);
        }
    }
}

void RecordingBackup::Write(std::span<const TrackEvent> events)
{
    std::vector<uint8_t> bytes;
    int64_t tick = m_tick;
    for (const TrackEvent& event : events.subspan(m_written))
    {
        AppendEvent(bytes, event, tick);
        tick = event.tick;
    }
    if (!bytes.empty())
    {
        // Windows writes it even if Calloo crashes the next moment.
        WriteBytes(m_file.get(), bytes);
        m_written = events.size();
        m_tick = tick;
    }
}

const std::wstring& RecordingBackup::Path() const noexcept
{
    return m_path;
}

std::vector<std::wstring> LeftRecordings(const std::filesystem::path& folder)
{
    std::vector<std::wstring> paths;
    std::error_code failed;
    for (const std::filesystem::directory_entry& entry :
         std::filesystem::directory_iterator{folder, failed})
    {
        if (entry.path().extension() == Extension)
        {
            paths.push_back(entry.path().wstring());
        }
    }
    // Without a folder, nothing was ever recorded.
    THROW_HR_IF(HRESULT_FROM_WIN32(static_cast<DWORD>(failed.value())),
                failed && failed != std::errc::no_such_file_or_directory);
    std::ranges::sort(paths);
    return paths;
}

} // namespace calloo
