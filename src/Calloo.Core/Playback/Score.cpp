#include "Playback/Score.h"

#include <algorithm>
#include <tuple>

namespace calloo
{

namespace
{

// A key that ends and starts at the same time must be released first. An instrument or the pedal must be set
// before the note that needs it.
int OrderAtSameTime(const MidiMessage& message) noexcept
{
    switch (MessageKind(message.status))
    {
    case MidiStatus::NoteOff:
        return 0;
    case MidiStatus::NoteOn:
        return message.second == 0 ? 0 : 2;
    default:
        return 1;
    }
}

} // namespace

Score::Score(SongRef song) : m_song{std::move(song)}, m_endTime{m_song->Tempo().TimeAt(m_song->EndTick())}
{
    const std::vector<Track>& tracks = m_song->Content().tracks;
    for (size_t track = 0; track < tracks.size(); ++track)
    {
        for (const TrackEvent& event : tracks[track].events)
        {
            if (IsChannelMessage(event.status))
            {
                const uint8_t kind = MessageKind(event.status);
                const bool isNote = kind == MidiStatus::NoteOn || kind == MidiStatus::NoteOff;
                m_messages.push_back({.time = m_song->Tempo().TimeAt(event.tick),
                                      .message = {event.status, event.first, event.second},
                                      .part = isNote ? m_song->Parts().IndexOf(static_cast<uint16_t>(track),
                                                                               MessageChannel(event.status))
                                                     : PartList::NoPart});
            }
        }
    }
    std::ranges::stable_sort(m_messages, {}, [](const TimedMessage& message) {
        return std::tuple{message.time, OrderAtSameTime(message.message)};
    });
}

const Song& Score::Piece() const noexcept
{
    return *m_song;
}

const std::vector<TimedMessage>& Score::Messages() const noexcept
{
    return m_messages;
}

int64_t Score::EndTime() const noexcept
{
    return m_endTime;
}

} // namespace calloo
