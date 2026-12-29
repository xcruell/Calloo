#include "Playback/PlaybackClock.h"

#include <algorithm>

#include "Slipway.Core/Domain/MultiplyDivide.h"

namespace calloo
{

void PlaybackClock::Note(const ClockEntry& entry) noexcept
{
    const uint64_t number = m_count.load(std::memory_order_relaxed) + 1;
    m_entries[number % EntryCount].Store({number, entry});
    m_count.store(number, std::memory_order_release);
}

PlaybackPosition PlaybackClock::At(int64_t frame) const noexcept
{
    const uint64_t count = m_count.load(std::memory_order_acquire);
    ClockEntry found;
    for (uint64_t number = count; number > 0 && count - number < EntryCount; --number)
    {
        const NumberedEntry numbered = m_entries[number % EntryCount].Load();
        // Overwritten meanwhile. The one after it is then the oldest that is left.
        if (numbered.number != number && number != count)
        {
            break;
        }
        found = numbered.entry;
        if (found.frame <= frame)
        {
            break;
        }
    }
    const int64_t passed = std::max<int64_t>(frame - found.frame, 0);
    PlaybackPosition position{found.score, found.time, found.isRunning, found.speedPercent};
    if (found.countIn > 0)
    {
        position.countIn = std::max<int64_t>(
            found.countIn - slipway::MultiplyDivide(passed, found.speed, found.frameRate), 0);
    }
    else
    {
        position.time += slipway::MultiplyDivide(passed, found.speed, found.frameRate, found.rest);
    }
    return position;
}

} // namespace calloo
