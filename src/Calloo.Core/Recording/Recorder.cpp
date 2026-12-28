#include "Recording/Recorder.h"

#include <algorithm>
#include <ranges>

namespace calloo
{

namespace
{

// These controllers are pedals: down from 64 on.
constexpr std::array<uint8_t, 4> Pedals{64, 66, 67, 69};
constexpr uint8_t PedalDown = 64;

} // namespace

Recorder::Recorder(int64_t startTick, uint8_t channel, std::wstring_view name)
    : m_startTick{startTick}, m_channel{channel}
{
    m_events.push_back(TrackNameEvent(name));
    m_heldSince.fill(NotHeld);
}

void Recorder::Take(const MidiMessage& message, int64_t tick)
{
    const uint8_t key = message.first;
    const uint8_t kind = MessageKind(message.status);
    if (tick <= m_startTick)
    {
        if (kind == MidiStatus::NoteOn)
        {
            m_earlyKeys[key] = message.second;
            return;
        }
        if (kind == MidiStatus::NoteOff && m_earlyKeys[key] != 0)
        {
            m_earlyKeys[key] = 0;
            return;
        }
    }
    else
    {
        AddEarlyKeys();
    }
    switch (kind)
    {
    case MidiStatus::NoteOn:
        // Two keyboards can strike the same key.
        ReleaseKey(key, tick);
        Add(message, tick);
        m_heldSince[key] = m_events.back().tick;
        m_hasNotes = true;
        break;
    case MidiStatus::NoteOff:
        ReleaseKey(key, tick);
        break;
    case MidiStatus::Controller:
        m_isPedalDown[key] = std::ranges::find(Pedals, key) != Pedals.end() && message.second >= PedalDown;
        Add(message, tick);
        break;
    default:
        Add(message, tick);
        break;
    }
}

const std::vector<TrackEvent>& Recorder::Events() const noexcept
{
    return m_events;
}

bool Recorder::HasNotes() const noexcept
{
    return m_hasNotes || std::ranges::any_of(m_earlyKeys, [](uint8_t velocity) { return velocity != 0; });
}

Track Recorder::Finish(int64_t tick)
{
    AddEarlyKeys();
    for (uint8_t key = 0; key < m_heldSince.size(); ++key)
    {
        ReleaseKey(key, tick);
    }
    for (const uint8_t pedal : Pedals)
    {
        if (m_isPedalDown[pedal])
        {
            Add({MidiStatus::Controller, pedal, 0}, tick);
        }
    }
    const int64_t endTick = std::max(tick, m_events.back().tick);
    return {.events = std::move(m_events), .endTick = endTick};
}

void Recorder::Add(const MidiMessage& message, int64_t tick)
{
    // The time of a message is only known to a millisecond or so, but their order is certain.
    const int64_t latest = m_events.size() == 1 ? m_startTick : m_events.back().tick;
    m_events.push_back({.tick = std::max(tick, latest),
                        .status = static_cast<uint8_t>(MessageKind(message.status) | m_channel),
                        .first = message.first,
                        .second = message.second});
}

void Recorder::ReleaseKey(uint8_t key, int64_t tick)
{
    if (m_heldSince[key] != NotHeld)
    {
        // A note without a length would not exist.
        Add({MidiStatus::NoteOff, key, 0}, std::max(tick, m_heldSince[key] + 1));
        m_heldSince[key] = NotHeld;
    }
}

void Recorder::AddEarlyKeys()
{
    for (uint8_t key = 0; key < m_earlyKeys.size(); ++key)
    {
        if (const uint8_t velocity = std::exchange(m_earlyKeys[key], uint8_t{0}); velocity != 0)
        {
            Add({MidiStatus::NoteOn, key, velocity}, m_startTick);
            m_heldSince[key] = m_startTick;
            m_hasNotes = true;
        }
    }
}

uint8_t FreeChannel(const SongContent& content)
{
    std::array<bool, 16> isUsed{};
    isUsed[DrumChannel] = true;
    for (const Track& track : content.tracks)
    {
        for (const TrackEvent& event : track.events)
        {
            if (IsChannelMessage(event.status))
            {
                isUsed[MessageChannel(event.status)] = true;
            }
        }
    }
    const auto free = std::ranges::find(isUsed, false);
    return static_cast<uint8_t>(free == isUsed.end() ? 0 : free - isUsed.begin());
}

SongContent WithTrack(SongContent content, Track track)
{
    content.tracks.push_back(std::move(track));
    // Format 0 has only one track.
    content.format = 1;
    return content;
}

SongContent CreateSong(const NewSong& options)
{
    constexpr uint16_t Division = 960;
    constexpr int MicrosecondsPerMinute = 60'000'000;
    const int quarter = MicrosecondsPerMinute / std::clamp(options.tempo, SlowestTempo, FastestTempo);
    Track track;
    track.events.push_back({.status = TrackEvent::Meta,
                            .first = MetaType::Tempo,
                            .data = {static_cast<uint8_t>(quarter >> 16), static_cast<uint8_t>(quarter >> 8),
                                     static_cast<uint8_t>(quarter)}});
    // The last two are what programs with a metronome of MIDI clocks expect.
    track.events.push_back(
        {.status = TrackEvent::Meta,
         .first = MetaType::TimeSignature,
         .data = {static_cast<uint8_t>(options.beats), static_cast<uint8_t>(options.unitPower), 24, 8}});
    return {.division = Division, .tracks = {std::move(track)}};
}

} // namespace calloo
