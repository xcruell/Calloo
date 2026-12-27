#pragma once

#include <cstdint>
#include <vector>

namespace calloo
{

struct TimeSignature
{
    int64_t tick{};
    // How many beats a measure has, and which note each of them is: 1 / 2^unitPower.
    int beats{4};
    int unitPower{2};
};

struct Beat
{
    int64_t tick{};
    // Within its measure. 0 is the one that is accented.
    int64_t number{};
};

// The only place that knows where measures and beats are.
class MeterMap
{
public:
    struct Measure
    {
        int beats;
        // In ticks.
        int64_t length;
    };

    // division as in SongContent. The last of several signatures at the same tick counts. One within a
    // measure starts a new one.
    MeterMap(uint16_t division, std::vector<TimeSignature> signatures);

    // Counted from 0.
    [[nodiscard]] int64_t MeasureAt(int64_t tick) const noexcept;
    [[nodiscard]] int64_t StartOf(int64_t measure) const noexcept;
    // The first one that starts at this tick or later.
    [[nodiscard]] Beat NextBeat(int64_t tick) const noexcept;
    // How long a measure is where this tick lies.
    [[nodiscard]] Measure SizeAt(int64_t tick) const noexcept;

private:
    struct Section
    {
        int64_t tick;
        // The number of its first one.
        int64_t measure;
        int beats;
        int unitPower;
    };

    [[nodiscard]] const Section& SectionAt(int64_t tick) const noexcept;
    [[nodiscard]] int64_t MeasuresWithin(const Section& section, int64_t ticks) const noexcept;

    int64_t m_wholeNote;
    // The first one starts at 0.
    std::vector<Section> m_sections;
};

} // namespace calloo
