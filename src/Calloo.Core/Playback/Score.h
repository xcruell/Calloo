#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "Midi/MidiMessage.h"
#include "Midi/Song.h"

namespace calloo
{

struct TimedMessage
{
    // In the unit of the TempoMap of the song.
    int64_t time{};
    MidiMessage message;
    // PartList::NoPart if it is no note.
    uint16_t part{PartList::NoPart};
};

// A song as the Sequencer plays it: the messages of all tracks in one order. Never changes.
class Score
{
public:
    explicit Score(SongRef song);

    [[nodiscard]] const Song& Piece() const noexcept;
    // By time. Where two happen at once, the order is: released keys, other messages, struck keys.
    [[nodiscard]] const std::vector<TimedMessage>& Messages() const noexcept;
    [[nodiscard]] int64_t EndTime() const noexcept;

private:
    SongRef m_song;
    std::vector<TimedMessage> m_messages;
    int64_t m_endTime{};
};

using ScoreRef = std::shared_ptr<const Score>;

} // namespace calloo
