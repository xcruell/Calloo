#include "Midi/TempoMap.h"

#include <algorithm>
#include <cmath>
#include <intrin.h>

namespace calloo
{

namespace
{

constexpr int MicrosecondsPerSecond = 1'000'000;
// 120 quarters a minute, unless the file says something else.
constexpr int StandardQuarterLength = 500'000;

} // namespace

int64_t MultiplyDivide(int64_t a, int64_t b, int64_t c, int64_t rest) noexcept
{
    uint64_t high = 0;
    const uint64_t product = _umul128(static_cast<uint64_t>(a), static_cast<uint64_t>(b), &high);
    const uint64_t low = product + static_cast<uint64_t>(rest);
    high += low < product ? 1 : 0;
    uint64_t remainder = 0;
    return static_cast<int64_t>(_udiv128(high, low, static_cast<uint64_t>(c), &remainder));
}

TempoMap::TempoMap(uint16_t division, std::vector<TempoChange> changes)
{
    if ((division & 0x8000) != 0)
    {
        // Frames for each second as a negative number, and ticks for each frame. Tempo changes do not matter.
        const int frames = 256 - (division >> 8);
        // 29 stands for 30 / 1.001, which television uses.
        const bool isTelevision = frames == 29;
        m_unitsPerSecond = int64_t{isTelevision ? 30 : frames} * (division & 0xFF) * 1000;
        m_sections.push_back({0, 0, isTelevision ? 1001 : 1000});
        return;
    }
    m_unitsPerSecond = int64_t{division} * MicrosecondsPerSecond;
    m_sections.push_back({0, 0, StandardQuarterLength});
    std::ranges::stable_sort(changes, {}, &TempoChange::tick);
    for (const TempoChange& change : changes)
    {
        // Time would stand still.
        if (change.quarterLength <= 0)
        {
            continue;
        }
        const Section& last = m_sections.back();
        const int64_t time = last.time + (change.tick - last.tick) * last.unitsPerTick;
        if (last.tick == change.tick)
        {
            m_sections.back().unitsPerTick = change.quarterLength;
        }
        else
        {
            m_sections.push_back({change.tick, time, change.quarterLength});
        }
    }
}

int64_t TempoMap::UnitsPerSecond() const noexcept
{
    return m_unitsPerSecond;
}

int64_t TempoMap::TimeAt(int64_t tick) const noexcept
{
    const auto next = std::ranges::upper_bound(m_sections, tick, {}, &Section::tick);
    const Section& section = next == m_sections.begin() ? *next : *std::prev(next);
    return section.time + (tick - section.tick) * section.unitsPerTick;
}

int64_t TempoMap::TickAt(int64_t time) const noexcept
{
    const auto next = std::ranges::upper_bound(m_sections, time, {}, &Section::time);
    const Section& section = next == m_sections.begin() ? *next : *std::prev(next);
    return section.tick + (time - section.time) / section.unitsPerTick;
}

double TempoMap::Seconds(int64_t time) const noexcept
{
    return static_cast<double>(time) / static_cast<double>(m_unitsPerSecond);
}

int64_t TempoMap::FromSeconds(double seconds) const noexcept
{
    return std::llround(seconds * static_cast<double>(m_unitsPerSecond));
}

} // namespace calloo
