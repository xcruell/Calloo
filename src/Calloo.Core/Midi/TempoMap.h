#pragma once

#include <cstdint>
#include <vector>

namespace calloo
{

// (a * b + rest) / c, rounded down only at the end. All values are at least 0, c is more.
[[nodiscard]] int64_t MultiplyDivide(int64_t a, int64_t b, int64_t c, int64_t rest = 0) noexcept;

struct TempoChange
{
    int64_t tick{};
    // In microseconds.
    int quarterLength{};
};

// The only place that converts between ticks and time.
//
// Times are whole numbers in a unit that depends on the song, so that every tick has an exact one and nothing
// drifts, however long the song is.
class TempoMap
{
public:
    // division as in SongContent. The last of several changes at the same tick counts.
    TempoMap(uint16_t division, std::vector<TempoChange> changes);

    [[nodiscard]] int64_t UnitsPerSecond() const noexcept;
    [[nodiscard]] int64_t TimeAt(int64_t tick) const noexcept;
    // The last tick that has started at this time.
    [[nodiscard]] int64_t TickAt(int64_t time) const noexcept;
    // For what is only shown.
    [[nodiscard]] double Seconds(int64_t time) const noexcept;
    [[nodiscard]] int64_t FromSeconds(double seconds) const noexcept;

private:
    struct Section
    {
        int64_t tick;
        int64_t time;
        int64_t unitsPerTick;
    };

    int64_t m_unitsPerSecond;
    // The first one starts at 0.
    std::vector<Section> m_sections;
};

} // namespace calloo
