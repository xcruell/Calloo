#include "Midi/MidiCopy.h"

#include <filesystem>
#include <format>

#include <wil/result.h>

#include "Midi/MidiReader.h"
#include "Midi/MidiWriter.h"

namespace calloo
{

namespace
{

constexpr std::wstring_view CopyMark = L" (Calloo";

// The name without "(Calloo)" or "(Calloo 2)", so that a copy of a copy does not collect them.
std::wstring NameOfOriginal(std::wstring name)
{
    const size_t mark = name.rfind(CopyMark);
    if (mark == std::wstring::npos || mark == 0 || !name.ends_with(L')'))
    {
        return name;
    }
    std::wstring_view number{name};
    number.remove_prefix(mark + CopyMark.size());
    number.remove_suffix(1);
    const bool isCopy =
        number.empty() || (number.size() > 1 && number.front() == L' ' &&
                           number.substr(1).find_first_not_of(L"0123456789") == std::wstring_view::npos);
    if (isCopy)
    {
        name.resize(mark);
    }
    return name;
}

} // namespace

slipway::Result<SavedMidi> SaveMidi(const SongContent& content, const std::wstring& path,
                                    const std::optional<slipway::FileStamp>& expected)
{
    const std::vector<uint8_t> bytes = WriteMidi(content);
    const slipway::Result<LoadedSong> again = ReadMidi(bytes, path);
    if (!again.HasValue())
    {
        return again.Error();
    }
    // Saving something else than the user has would be worse than not saving.
    THROW_HR_IF(E_UNEXPECTED, again.Value().song->Content() != content);
    slipway::Result<slipway::WrittenFile> written =
        slipway::WriteFileSafely(path, {reinterpret_cast<const char*>(bytes.data()), bytes.size()}, expected);
    if (!written.HasValue())
    {
        return written.Error();
    }
    return SavedMidi{path, std::move(written).Value()};
}

slipway::Result<SavedMidi> SaveMidiCopy(const SongContent& content, const std::wstring& original)
{
    const std::filesystem::path path{original};
    const std::wstring name = NameOfOriginal(path.stem().wstring());
    for (int number = 1;; ++number)
    {
        const std::wstring mark = number == 1 ? L"(Calloo)" : std::format(L"(Calloo {})", number);
        slipway::Result<SavedMidi> saved = SaveMidi(
            content, (path.parent_path() / std::format(L"{} {}.mid", name, mark)).wstring(), std::nullopt);
        if (saved.HasValue() || saved.Error().kind != slipway::FileErrorKind::AlreadyExists)
        {
            return saved;
        }
    }
}

} // namespace calloo
