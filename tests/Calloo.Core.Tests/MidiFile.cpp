#include "MidiFile.h"

#include <algorithm>
#include <tuple>

#include "Midi/MidiMessage.h"

namespace calloo::tests
{

void Append(Bytes& target, const Bytes& part)
{
    target.insert(target.end(), part.begin(), part.end());
}

Bytes Chunk(std::string_view name, const Bytes& data)
{
    Bytes bytes{name.begin(), name.end()};
    for (int shift = 24; shift >= 0; shift -= 8)
    {
        bytes.push_back(static_cast<uint8_t>(data.size() >> shift));
    }
    Append(bytes, data);
    return bytes;
}

Bytes MidiFile(int format, int division, std::initializer_list<Bytes> tracks)
{
    const auto high = [](size_t value) { return static_cast<uint8_t>(value >> 8); };
    const auto low = [](size_t value) { return static_cast<uint8_t>(value & 0xFF); };
    Bytes bytes = Chunk("MThd", {high(format), low(format), high(tracks.size()), low(tracks.size()),
                                 high(division), low(division)});
    for (const Bytes& track : tracks)
    {
        Append(bytes, Chunk("MTrk", track));
    }
    return bytes;
}

SongRef MakeSong(const std::vector<PlannedNote>& notes, const std::vector<TempoChange>& changes,
                 int64_t endTick)
{
    Track track;
    for (const PlannedNote& note : notes)
    {
        track.events.push_back(
            {.tick = note.start, .status = MidiStatus::NoteOn, .first = note.key, .second = 90});
        track.events.push_back(
            {.tick = note.end, .status = MidiStatus::NoteOff, .first = note.key, .second = 0});
        endTick = std::max(endTick, note.end);
    }
    for (const TempoChange& change : changes)
    {
        const auto length = static_cast<uint32_t>(change.quarterLength);
        track.events.push_back(
            {.tick = change.tick,
             .status = TrackEvent::Meta,
             .first = MetaType::Tempo,
             .data = {static_cast<uint8_t>(length >> 16), static_cast<uint8_t>(length >> 8 & 0xFF),
                      static_cast<uint8_t>(length & 0xFF)}});
    }
    // Released keys come before struck ones.
    std::ranges::stable_sort(track.events, {},
                             [](const TrackEvent& event) { return std::tuple{event.tick, event.second}; });
    track.endTick = endTick;
    return std::make_shared<const Song>(SongContent{.tracks = {std::move(track)}});
}

} // namespace calloo::tests
