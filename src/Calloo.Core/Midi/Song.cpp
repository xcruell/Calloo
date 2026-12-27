#include "Midi/Song.h"

#include <algorithm>
#include <tuple>

#include "Midi/MidiMessage.h"
#include "Midi/NotePairs.h"
#include "Slipway.Core/Platform/Utf8.h"

namespace calloo
{

namespace
{

// Turns the meta events of a type that have at least so many bytes into something else.
template <typename Convert>
auto CollectMeta(const SongContent& content, uint8_t type, size_t leastSize, Convert convert)
{
    std::vector<decltype(convert(TrackEvent{}))> found;
    for (const Track& track : content.tracks)
    {
        for (const TrackEvent& event : track.events)
        {
            if (event.status == TrackEvent::Meta && event.first == type && event.data.size() >= leastSize)
            {
                found.push_back(convert(event));
            }
        }
    }
    return found;
}

TempoMap CollectTempo(const SongContent& content)
{
    return {content.division, CollectMeta(content, MetaType::Tempo, 3, [](const TrackEvent& event) {
                return TempoChange{event.tick, event.data[0] << 16 | event.data[1] << 8 | event.data[2]};
            })};
}

MeterMap CollectMeter(const SongContent& content)
{
    return {content.division, CollectMeta(content, MetaType::TimeSignature, 2, [](const TrackEvent& event) {
                return TimeSignature{event.tick, event.data[0], event.data[1]};
            })};
}

KeySignatureMap CollectSignatures(const SongContent& content)
{
    return KeySignatureMap{CollectMeta(content, MetaType::KeySignature, 2, [](const TrackEvent& event) {
        return KeySignature{event.tick, static_cast<int8_t>(event.data[0])};
    })};
}

} // namespace

TrackEvent TrackNameEvent(std::wstring_view name)
{
    const std::string text = slipway::ToUtf8(name);
    return {.status = TrackEvent::Meta, .first = MetaType::TrackName, .data = {text.begin(), text.end()}};
}

Song::Song(SongContent content)
    : m_content{std::move(content)}, m_tempo{CollectTempo(m_content)}, m_meter{CollectMeter(m_content)},
      m_signatures{CollectSignatures(m_content)}, m_notes{CollectNotes()}, m_index{m_notes},
      m_parts{m_content, m_notes}
{
    for (const Track& track : m_content.tracks)
    {
        m_endTick = std::max(m_endTick, track.endTick);
    }
}

const SongContent& Song::Content() const noexcept
{
    return m_content;
}

const std::vector<Note>& Song::Notes() const noexcept
{
    return m_notes;
}

const NoteIndex& Song::Index() const noexcept
{
    return m_index;
}

size_t Song::UnfinishedNotes() const noexcept
{
    return m_unfinishedNotes;
}

const TempoMap& Song::Tempo() const noexcept
{
    return m_tempo;
}

const MeterMap& Song::Meter() const noexcept
{
    return m_meter;
}

const KeySignatureMap& Song::Signatures() const noexcept
{
    return m_signatures;
}

const PartList& Song::Parts() const noexcept
{
    return m_parts;
}

int64_t Song::EndTick() const noexcept
{
    return m_endTick;
}

std::vector<Note> Song::CollectNotes()
{
    std::vector<Note> notes;
    for (size_t index = 0; index < m_content.tracks.size(); ++index)
    {
        for (const NotePairs::Pair& pair :
             NotePairs{m_content.tracks[index], static_cast<uint16_t>(index)}.pairs)
        {
            notes.push_back(pair.note);
            m_unfinishedNotes += pair.end == NotePairs::NoEvent ? 1 : 0;
        }
    }
    std::ranges::stable_sort(notes, {},
                             [](const Note& note) { return std::tuple{note.startTick, note.key}; });
    return notes;
}

} // namespace calloo
