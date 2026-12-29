#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include "Playback/Score.h"
#include "Slipway.Core/Threads/LatestValue.h"

namespace calloo
{

// Where the music was from a certain frame of the output on.
struct ClockEntry
{
    // Counted since the start of the program, in the frames that were rendered.
    int64_t frame{};
    const Score* score{};
    // In the unit of the TempoMap.
    int64_t time{};
    // What the exact position is beyond time, in parts of frameRate.
    int64_t rest{};
    // How many units pass in frameRate frames. 0 while the music pauses or waits.
    int64_t speed{};
    int64_t frameRate{1};
    // Also true while the metronome counts in and the position waits.
    bool isRunning{};
    int speedPercent{100};
    // How long the metronome still counts in, in the same unit. Until then, time stays.
    int64_t countIn{};
};

struct PlaybackPosition
{
    // Only to compare it: the song may have been closed meanwhile.
    const Score* score{};
    int64_t time{};
    bool isRunning{};
    int speedPercent{100};
    int64_t countIn{};
};

// The only source for the position in the music.
//
// The audio thread notes at which frame something starts, stops, jumps or changes its speed. Everybody else
// asks for the frame that is audible, so that the picture shows what is heard and not what is prepared.
// Written by the audio thread, read by any other one. Neither ever waits.
class PlaybackClock
{
public:
    void Note(const ClockEntry& entry) noexcept;

    // An entry that is long gone counts as the oldest that is known.
    [[nodiscard]] PlaybackPosition At(int64_t frame) const noexcept;

private:
    // Many more changes than fit into the delay of any device.
    static constexpr uint64_t EntryCount = 256;

    struct NumberedEntry
    {
        // Starts with 1.
        uint64_t number;
        ClockEntry entry;
    };

    std::array<slipway::LatestValue<NumberedEntry>, EntryCount> m_entries;
    std::atomic<uint64_t> m_count{};
};

} // namespace calloo
