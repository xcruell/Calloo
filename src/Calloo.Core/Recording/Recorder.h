#pragma once

#include <array>
#include <string>
#include <vector>

#include "Midi/MidiMessage.h"
#include "Midi/Song.h"

namespace calloo
{

// Turns what somebody plays into a track. Nothing is moved or rounded beyond the ticks that the song has.
class Recorder
{
public:
    // The music starts at startTick. The track plays on this channel, so that it changes no other one.
    Recorder(int64_t startTick, uint8_t channel, std::wstring_view name);

    // tick is what was heard at that moment. While the metronome counts in, that is still startTick: a key
    // that is held until then belongs to the first beat, and what ends before was only a try.
    void Take(const MidiMessage& message, int64_t tick);
    // Everything that is certain so far. Only ever grows, so that it can be stored piece by piece.
    [[nodiscard]] const std::vector<TrackEvent>& Events() const noexcept;
    [[nodiscard]] bool HasNotes() const noexcept;
    // Releases what is still held.
    [[nodiscard]] Track Finish(int64_t tick);

private:
    static constexpr int64_t NotHeld = -1;

    void Add(const MidiMessage& message, int64_t tick);
    void ReleaseKey(uint8_t key, int64_t tick);
    void AddEarlyKeys();

    int64_t m_startTick;
    uint8_t m_channel;
    std::vector<TrackEvent> m_events;
    bool m_hasNotes{};
    // The velocity of the keys that were struck before the music started, or 0.
    std::array<uint8_t, 128> m_earlyKeys{};
    // When each key was struck.
    std::array<int64_t, 128> m_heldSince;
    std::array<bool, 128> m_isPedalDown{};
};

// A channel that no other track uses. Drums never get it.
[[nodiscard]] uint8_t FreeChannel(const SongContent& content);

// The song with one more track.
[[nodiscard]] SongContent WithTrack(SongContent content, Track track);

struct NewSong
{
    // Quarter notes in a minute.
    int tempo{100};
    int beats{4};
    // As in TimeSignature.
    int unitPower{2};
};

inline constexpr int SlowestTempo = 30;
inline constexpr int FastestTempo = 240;

// A song without notes, to record something. Its ticks are half a millisecond or less.
[[nodiscard]] SongContent CreateSong(const NewSong& options);

} // namespace calloo
