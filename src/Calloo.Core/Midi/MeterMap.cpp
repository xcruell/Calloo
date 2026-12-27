#include "Midi/MeterMap.h"

#include <algorithm>

namespace calloo
{

namespace
{

// Shorter beats than a 64th note come only from damaged files.
constexpr int LargestUnitPower = 6;

int64_t WholeNoteOf(uint16_t division) noexcept
{
    if ((division & 0x8000) == 0)
    {
        return int64_t{4} * std::max<uint16_t>(division, 1);
    }
    // The file divides seconds and knows no beats. Then there are two in a second.
    const int framesPerSecond = 256 - (division >> 8);
    return int64_t{2} * framesPerSecond * std::max(division & 0xFF, 1);
}

} // namespace

MeterMap::MeterMap(uint16_t division, std::vector<TimeSignature> signatures)
    : m_wholeNote{WholeNoteOf(division)}
{
    const TimeSignature standard;
    m_sections.push_back({0, 0, standard.beats, standard.unitPower});
    std::ranges::stable_sort(signatures, {}, &TimeSignature::tick);
    for (const TimeSignature& signature : signatures)
    {
        if (signature.beats <= 0 || signature.unitPower < 0 || signature.unitPower > LargestUnitPower)
        {
            continue;
        }
        Section& last = m_sections.back();
        if (last.tick == signature.tick)
        {
            last.beats = signature.beats;
            last.unitPower = signature.unitPower;
            continue;
        }
        const int64_t measure = last.measure + MeasuresWithin(last, signature.tick - last.tick - 1) + 1;
        m_sections.push_back({signature.tick, measure, signature.beats, signature.unitPower});
    }
}

int64_t MeterMap::MeasureAt(int64_t tick) const noexcept
{
    const Section& section = SectionAt(tick);
    return section.measure + MeasuresWithin(section, tick - section.tick);
}

int64_t MeterMap::StartOf(int64_t measure) const noexcept
{
    const auto next = std::ranges::upper_bound(m_sections, measure, {}, &Section::measure);
    const Section& section = next == m_sections.begin() ? *next : *std::prev(next);
    return section.tick + ((measure - section.measure) * section.beats * m_wholeNote >> section.unitPower);
}

Beat MeterMap::NextBeat(int64_t tick) const noexcept
{
    const Section& section = SectionAt(tick);
    // Beats may start between two ticks and are rounded down, so this is the first that is not too early.
    const int64_t beat = (((tick - section.tick) << section.unitPower) + m_wholeNote - 1) / m_wholeNote;
    const int64_t start = section.tick + (beat * m_wholeNote >> section.unitPower);
    const Section* next = &section + 1;
    if (next != m_sections.data() + m_sections.size() && start >= next->tick)
    {
        return {next->tick, 0};
    }
    return {start, beat % section.beats};
}

MeterMap::Measure MeterMap::SizeAt(int64_t tick) const noexcept
{
    const Section& section = SectionAt(tick);
    return {section.beats, std::max<int64_t>(section.beats * m_wholeNote >> section.unitPower, 1)};
}

const MeterMap::Section& MeterMap::SectionAt(int64_t tick) const noexcept
{
    const auto next = std::ranges::upper_bound(m_sections, tick, {}, &Section::tick);
    return next == m_sections.begin() ? *next : *std::prev(next);
}

int64_t MeterMap::MeasuresWithin(const Section& section, int64_t ticks) const noexcept
{
    // The starts are rounded down, so the last one that is not too late is that before the next tick.
    return (((ticks + 1) << section.unitPower) - 1) / (section.beats * m_wholeNote);
}

} // namespace calloo
