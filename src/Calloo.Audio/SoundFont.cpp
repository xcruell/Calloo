#include "SoundFont.h"

#include <vector>

#include <Windows.h>
#include <TinySoundFont/tsf.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Midi/Song.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "SoundFontCheck.h"
#include "TinySoundFont.h"

namespace calloo
{

namespace
{

using slipway::FileError;
using slipway::FileErrorKind;

constexpr int ChannelCount = 16;
constexpr int DrumBank = 128;
// More than ten fingers and a pedal need. Afterwards, the sounds that have faded most make room.
constexpr int VoiceCount = 256;
constexpr LONGLONG LargestSoundFont = 1ll << 30;

} // namespace

void SoundFont::Closer::operator()(tsf* font) const noexcept
{
    tsf_close(font);
}

SoundFont::SoundFont(Font font)
    : m_font{std::move(font)}, m_hasDrums{tsf_get_presetindex(m_font.get(), DrumBank, 0) >= 0}
{
}

slipway::Result<SoundFontRef> SoundFont::Load(const std::wstring& path)
{
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                             FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    LARGE_INTEGER size{};
    if (!file || !GetFileSizeEx(file.get(), &size))
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    if (size.QuadPart > LargestSoundFont)
    {
        return FileError{FileErrorKind::Unsupported, ERROR_FILE_TOO_LARGE, path};
    }
    std::vector<std::byte> bytes(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    if (!ReadFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr))
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    // Another program may have made it shorter meanwhile.
    bytes.resize(read);
    return Read(bytes, path);
}

slipway::Result<SoundFontRef> SoundFont::Read(std::span<const std::byte> bytes, const std::wstring& path)
{
    const SoundFontFacts facts = CheckSoundFont(bytes);
    if (facts.state != SoundFontState::Usable)
    {
        return FileError{facts.state == SoundFontState::Packed ? FileErrorKind::Unsupported
                                                               : FileErrorKind::Damaged,
                         ERROR_BAD_FORMAT, path};
    }
    Font font{tsf_load_memory(bytes.data(), static_cast<int>(bytes.size()))};
    if (!font)
    {
        // It also dislikes some names of parts that nobody needs.
        return FileError{FileErrorKind::Damaged, ERROR_BAD_FORMAT, path};
    }
    KeepInsideSamples(font.get(), facts.sampleCount);
    // Both allocate now, so that they never have to again.
    THROW_HR_IF(E_OUTOFMEMORY, !tsf_set_max_voices(font.get(), VoiceCount));
    THROW_HR_IF(E_OUTOFMEMORY, !tsf_channel_set_bank(font.get(), ChannelCount - 1, 0));
    return std::make_shared<SoundFont>(std::move(font));
}

bool SoundFont::HasDrums() const noexcept
{
    return m_hasDrums;
}

tsf* SoundFont::Handle() const noexcept
{
    return m_font.get();
}

} // namespace calloo
