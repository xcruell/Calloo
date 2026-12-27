#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "Midi/KeySignatureMap.h"
#include "Midi/MeterMap.h"
#include "Midi/NoteIndex.h"
#include "Midi/PartList.h"
#include "Midi/TempoMap.h"

namespace calloo
{

// One event of a track, exactly as the file contains it.
struct TrackEvent
{
    static constexpr uint8_t Meta = 0xFF;

    int64_t tick{};
    // With the channel in the lower half. Meta for meta events, 0xF0 or 0xF7 for system exclusive ones.
    uint8_t status{};
    // The values of a channel message. For a meta event, first is its type.
    uint8_t first{};
    uint8_t second{};
    // Of meta events and system exclusive ones.
    std::vector<uint8_t> data;

    [[nodiscard]] bool operator==(const TrackEvent&) const = default;
};

// A meta event at the start of a track.
[[nodiscard]] TrackEvent TrackNameEvent(std::wstring_view name);

struct Track
{
    // In their order, without the end of the track.
    std::vector<TrackEvent> events;
    int64_t endTick{};

    [[nodiscard]] bool operator==(const Track&) const = default;
};

// A part of the file that is not a track. Other programs may need it.
struct UnknownChunk
{
    std::array<uint8_t, 4> name{};
    std::vector<uint8_t> data;

    [[nodiscard]] bool operator==(const UnknownChunk&) const = default;
};

// Everything that a file contains.
struct SongContent
{
    int format{1};
    // As in the file: ticks for each quarter note, or a division of seconds (SMPTE).
    uint16_t division{480};
    std::vector<Track> tracks;
    std::vector<UnknownChunk> unknownChunks;

    [[nodiscard]] bool operator==(const SongContent&) const = default;
};

// On this channel, a key means an instrument.
constexpr uint8_t DrumChannel = 9;

// A piece of music. Never changes, so that all threads can share it.
class Song
{
public:
    explicit Song(SongContent content);

    [[nodiscard]] const SongContent& Content() const noexcept;
    // All notes, by their start and then by their key. A key that is struck again without being released ends
    // the note before.
    [[nodiscard]] const std::vector<Note>& Notes() const noexcept;
    // The same notes, to find those of a part.
    [[nodiscard]] const NoteIndex& Index() const noexcept;
    // Those that never end in the file. They last until the end of their track.
    [[nodiscard]] size_t UnfinishedNotes() const noexcept;
    [[nodiscard]] const TempoMap& Tempo() const noexcept;
    [[nodiscard]] const MeterMap& Meter() const noexcept;
    [[nodiscard]] const KeySignatureMap& Signatures() const noexcept;
    [[nodiscard]] const PartList& Parts() const noexcept;
    // Until the last track ends.
    [[nodiscard]] int64_t EndTick() const noexcept;

private:
    // Also sets the number of those that never end.
    [[nodiscard]] std::vector<Note> CollectNotes();

    SongContent m_content;
    TempoMap m_tempo;
    MeterMap m_meter;
    KeySignatureMap m_signatures;
    size_t m_unfinishedNotes{};
    std::vector<Note> m_notes;
    NoteIndex m_index;
    PartList m_parts;
    int64_t m_endTick{};
};

using SongRef = std::shared_ptr<const Song>;

} // namespace calloo
