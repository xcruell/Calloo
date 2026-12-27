#include "Midi/MidiReader.h"

#include <algorithm>
#include <optional>
#include <string_view>

#include <Windows.h>
#include <wil/resource.h>
#include <wil/result.h>

#include "Midi/MidiMessage.h"
#include "Slipway.Core/Domain/FolderPath.h"

namespace calloo
{

namespace
{

using slipway::FileError;
using slipway::FileErrorKind;

constexpr size_t ChunkHeaderSize = 8;
// About 25 days at a usual tempo. Longer times would not fit into the numbers of TempoMap.
constexpr int64_t LastTick = 1ll << 31;

// Reads from the front. Every function returns nothing instead of going beyond the end.
class ByteCursor
{
public:
    explicit ByteCursor(std::span<const uint8_t> bytes) noexcept : m_bytes{bytes} {}

    [[nodiscard]] size_t Position() const noexcept
    {
        return m_position;
    }

    [[nodiscard]] std::optional<uint8_t> Peek() const noexcept
    {
        return m_position < m_bytes.size() ? std::optional{m_bytes[m_position]} : std::nullopt;
    }

    [[nodiscard]] std::optional<uint8_t> Byte() noexcept
    {
        const std::optional<uint8_t> byte = Peek();
        m_position += byte ? 1 : 0;
        return byte;
    }

    // A value of a channel message.
    [[nodiscard]] std::optional<uint8_t> DataByte() noexcept
    {
        const std::optional<uint8_t> byte = Peek();
        return byte && *byte < 0x80 ? Byte() : std::nullopt;
    }

    // Seven bits in each byte, at most four bytes.
    [[nodiscard]] std::optional<uint32_t> Length() noexcept
    {
        uint32_t value = 0;
        for (int count = 0; count < 4; ++count)
        {
            const std::optional<uint8_t> byte = Byte();
            if (!byte)
            {
                return std::nullopt;
            }
            value = value << 7 | (*byte & 0x7F);
            if (*byte < 0x80)
            {
                return value;
            }
        }
        return std::nullopt;
    }

    [[nodiscard]] std::optional<std::vector<uint8_t>> Bytes(size_t count)
    {
        if (count > m_bytes.size() - m_position)
        {
            return std::nullopt;
        }
        const auto part = m_bytes.subspan(m_position, count);
        m_position += count;
        return std::vector<uint8_t>{part.begin(), part.end()};
    }

private:
    std::span<const uint8_t> m_bytes;
    size_t m_position{};
};

uint32_t ReadNumber(std::span<const uint8_t> bytes, size_t position, int count)
{
    uint32_t value = 0;
    for (int index = 0; index < count; ++index)
    {
        value = value << 8 | bytes[position + index];
    }
    return value;
}

bool IsNamed(std::span<const uint8_t> bytes, size_t position, std::string_view name)
{
    return position + ChunkHeaderSize <= bytes.size() && std::ranges::equal(bytes.subspan(position, 4), name);
}

struct ReadTrack
{
    Track track;
    // How many bytes belong to it.
    size_t size{};
    bool hasEnd{};
};

// Empty if the event cannot be read. runningStatus is the last status, which may be left out.
std::optional<TrackEvent> ReadEvent(ByteCursor& cursor, uint8_t& runningStatus)
{
    const std::optional<uint8_t> next = cursor.Peek();
    if (!next)
    {
        return std::nullopt;
    }
    TrackEvent event;
    event.status = *next >= 0x80 ? *cursor.Byte() : runningStatus;
    if (IsChannelMessage(event.status))
    {
        runningStatus = event.status;
        const std::optional<uint8_t> first = cursor.DataByte();
        const std::optional<uint8_t> second =
            HasSecondValue(event.status) ? cursor.DataByte() : std::optional<uint8_t>{0};
        if (!first || !second)
        {
            return std::nullopt;
        }
        event.first = *first;
        event.second = *second;
        return event;
    }
    if (event.status == TrackEvent::Meta)
    {
        const std::optional<uint8_t> type = cursor.DataByte();
        if (!type)
        {
            return std::nullopt;
        }
        event.first = *type;
    }
    else if (event.status != 0xF0 && event.status != 0xF7)
    {
        return std::nullopt;
    }
    const std::optional<uint32_t> length = cursor.Length();
    std::optional<std::vector<uint8_t>> data = length ? cursor.Bytes(*length) : std::nullopt;
    if (!data)
    {
        return std::nullopt;
    }
    event.data = std::move(*data);
    return event;
}

// Reads until the end of the track, or until something is no event.
ReadTrack ReadEvents(std::span<const uint8_t> bytes)
{
    ReadTrack result;
    ByteCursor cursor{bytes};
    uint8_t runningStatus = 0;
    int64_t tick = 0;
    while (const std::optional<uint32_t> delta = cursor.Length())
    {
        std::optional<TrackEvent> event = ReadEvent(cursor, runningStatus);
        if (!event || tick + *delta > LastTick)
        {
            break;
        }
        tick += *delta;
        if (event->status == TrackEvent::Meta && event->first == MetaType::EndOfTrack)
        {
            result.hasEnd = true;
            break;
        }
        event->tick = tick;
        result.track.events.push_back(std::move(*event));
    }
    result.track.endTick = tick;
    result.size = cursor.Position();
    return result;
}

// Appends the track that starts behind its header at position, and returns where the next part starts.
size_t AppendTrack(std::span<const uint8_t> bytes, size_t position, size_t length, SongContent& content,
                   MidiRepairs& repairs)
{
    const size_t available = bytes.size() - position;
    const size_t end = position + std::min(length, available);
    const bool isLengthPlausible =
        length <= available && (end == bytes.size() || end + ChunkHeaderSize <= bytes.size());
    ReadTrack read = ReadEvents(bytes.subspan(position, end - position));
    size_t next = end;
    if (!read.hasEnd || !isLengthPlausible)
    {
        // Perhaps only the length is wrong, and the events go on.
        ReadTrack longer = ReadEvents(bytes.subspan(position));
        if (longer.hasEnd)
        {
            read = std::move(longer);
            next = position + read.size;
            ++repairs.wrongTrackLengths;
        }
        else
        {
            ++repairs.cutOffTracks;
        }
    }
    content.tracks.push_back(std::move(read.track));
    return next;
}

} // namespace

bool MidiRepairs::IsAny() const noexcept
{
    return *this != MidiRepairs{};
}

slipway::Result<LoadedSong> ReadMidi(std::span<const uint8_t> bytes, const std::wstring& path)
{
    const FileError damaged{FileErrorKind::Damaged, ERROR_BAD_FORMAT, path};
    constexpr size_t HeaderSize = 6;
    if (!IsNamed(bytes, 0, "MThd") || bytes.size() < ChunkHeaderSize + HeaderSize ||
        ReadNumber(bytes, 4, 4) < HeaderSize)
    {
        return damaged;
    }
    SongContent content;
    content.format = static_cast<int>(ReadNumber(bytes, ChunkHeaderSize, 2));
    if (content.format > 1)
    {
        return FileError{FileErrorKind::Unsupported, ERROR_NOT_SUPPORTED, path};
    }
    const size_t announcedTracks = ReadNumber(bytes, ChunkHeaderSize + 2, 2);
    content.division = static_cast<uint16_t>(ReadNumber(bytes, ChunkHeaderSize + 4, 2));
    // With SMPTE, only the lower half counts ticks.
    if (((content.division & 0x8000) != 0 ? content.division & 0xFF : content.division) == 0)
    {
        return damaged;
    }

    MidiRepairs repairs;
    size_t position = ChunkHeaderSize + size_t{ReadNumber(bytes, 4, 4)};
    while (position + ChunkHeaderSize <= bytes.size())
    {
        const size_t length = ReadNumber(bytes, position + 4, 4);
        const size_t start = position + ChunkHeaderSize;
        if (IsNamed(bytes, position, "MTrk"))
        {
            position = AppendTrack(bytes, start, length, content, repairs);
            continue;
        }
        if (length > bytes.size() - start)
        {
            // Garbage behind the last track.
            break;
        }
        UnknownChunk chunk;
        std::ranges::copy(bytes.subspan(position, 4), chunk.name.begin());
        const auto data = bytes.subspan(start, length);
        chunk.data.assign(data.begin(), data.end());
        content.unknownChunks.push_back(std::move(chunk));
        position = start + length;
    }
    if (content.tracks.empty() || content.tracks.size() > UINT16_MAX)
    {
        return damaged;
    }
    repairs.missingTracks = announcedTracks - std::min(announcedTracks, content.tracks.size());
    const auto song = std::make_shared<const Song>(std::move(content));
    repairs.unfinishedNotes = song->UnfinishedNotes();
    return LoadedSong{song, repairs};
}

slipway::Result<LoadedSong> LoadMidi(const std::wstring& path)
{
    const wil::unique_hfile file{CreateFileW(slipway::ToExtendedPath(path).c_str(), GENERIC_READ,
                                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                             OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    LARGE_INTEGER size{};
    if (!file || !GetFileSizeEx(file.get(), &size))
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    if (static_cast<uint64_t>(size.QuadPart) > LargestMidiFile)
    {
        return FileError{FileErrorKind::Unsupported, ERROR_FILE_TOO_LARGE, path};
    }
    std::vector<uint8_t> bytes(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    if (!ReadFile(file.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr))
    {
        return FileError::FromWin32(GetLastError(), path);
    }
    // Another program may have made it shorter meanwhile.
    bytes.resize(read);
    return ReadMidi(bytes, path);
}

} // namespace calloo
