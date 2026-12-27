#include "Midi/MidiWriter.h"

#include <array>
#include <span>

#include <wil/result.h>

#include "Midi/MidiMessage.h"

namespace calloo
{

namespace
{

// The most that seven bits in each of four bytes can hold.
constexpr int64_t LongestLength = (1 << 28) - 1;
constexpr std::array<uint8_t, 4> HeaderName{'M', 'T', 'h', 'd'};
constexpr std::array<uint8_t, 4> TrackChunkName{'M', 'T', 'r', 'k'};

void AppendNumber(std::vector<uint8_t>& bytes, uint32_t value, int count)
{
    for (int index = count - 1; index >= 0; --index)
    {
        bytes.push_back(static_cast<uint8_t>(value >> (8 * index)));
    }
}

void AppendLength(std::vector<uint8_t>& bytes, int64_t value)
{
    THROW_HR_IF(E_INVALIDARG, value < 0 || value > LongestLength);
    for (int shift = 21; shift > 0; shift -= 7)
    {
        if (value >> shift != 0)
        {
            bytes.push_back(static_cast<uint8_t>(value >> shift & 0x7F | 0x80));
        }
    }
    bytes.push_back(static_cast<uint8_t>(value & 0x7F));
}

void AppendChunk(std::vector<uint8_t>& bytes, std::span<const uint8_t> name, const std::vector<uint8_t>& data)
{
    bytes.insert(bytes.end(), name.begin(), name.end());
    AppendNumber(bytes, static_cast<uint32_t>(data.size()), 4);
    bytes.insert(bytes.end(), data.begin(), data.end());
}

std::vector<uint8_t> WriteTrack(const Track& track)
{
    std::vector<uint8_t> bytes;
    int64_t tick = 0;
    for (const TrackEvent& event : track.events)
    {
        AppendEvent(bytes, event, tick);
        tick = event.tick;
    }
    AppendLength(bytes, track.endTick - tick);
    bytes.insert(bytes.end(), {TrackEvent::Meta, MetaType::EndOfTrack, 0});
    return bytes;
}

std::vector<uint8_t> WriteHeader(int format, size_t trackCount, uint16_t division)
{
    std::vector<uint8_t> header;
    AppendNumber(header, static_cast<uint32_t>(format), 2);
    AppendNumber(header, static_cast<uint32_t>(trackCount), 2);
    AppendNumber(header, division, 2);
    std::vector<uint8_t> bytes;
    AppendChunk(bytes, HeaderName, header);
    return bytes;
}

void AppendUnknownChunks(std::vector<uint8_t>& bytes, const SongContent& content)
{
    for (const UnknownChunk& chunk : content.unknownChunks)
    {
        AppendChunk(bytes, chunk.name, chunk.data);
    }
}

} // namespace

std::vector<uint8_t> WriteMidi(const SongContent& content)
{
    std::vector<uint8_t> bytes = WriteHeader(content.format, content.tracks.size(), content.division);
    for (const Track& track : content.tracks)
    {
        AppendChunk(bytes, TrackChunkName, WriteTrack(track));
    }
    AppendUnknownChunks(bytes, content);
    return bytes;
}

std::vector<uint8_t> WriteOpenMidi(const SongContent& content)
{
    // Format 0 has only one track.
    std::vector<uint8_t> bytes = WriteHeader(1, content.tracks.size() + 1, content.division);
    for (const Track& track : content.tracks)
    {
        AppendChunk(bytes, TrackChunkName, WriteTrack(track));
    }
    AppendUnknownChunks(bytes, content);
    bytes.insert(bytes.end(), TrackChunkName.begin(), TrackChunkName.end());
    AppendNumber(bytes, UINT32_MAX, 4);
    return bytes;
}

void AppendEvent(std::vector<uint8_t>& bytes, const TrackEvent& event, int64_t previousTick)
{
    AppendLength(bytes, event.tick - previousTick);
    bytes.push_back(event.status);
    if (IsChannelMessage(event.status))
    {
        bytes.push_back(event.first);
        if (HasSecondValue(event.status))
        {
            bytes.push_back(event.second);
        }
        return;
    }
    if (event.status == TrackEvent::Meta)
    {
        bytes.push_back(event.first);
    }
    AppendLength(bytes, static_cast<int64_t>(event.data.size()));
    bytes.insert(bytes.end(), event.data.begin(), event.data.end());
}

} // namespace calloo
