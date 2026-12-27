#include "Editing/RangeFitter.h"

#include <algorithm>
#include <map>
#include <optional>
#include <span>

#include <wil/result.h>

#include "Editing/NoteActions.h"

namespace calloo
{

namespace
{

class Fitter
{
public:
    Fitter(const MeterMap& meter, KeyRange range) : m_meter{meter}, m_range{range} {}

    // By their start.
    void Fit(std::span<const Note> notes)
    {
        const auto [lowest, highest] = std::ranges::minmax(notes, {}, &Note::key);
        if (const std::optional<int> shift = ShiftOf(lowest.key, highest.key))
        {
            Move(notes, *shift);
            return;
        }
        const size_t middle = MiddleOf(notes);
        if (middle > 0)
        {
            Fit(notes.first(middle));
            Fit(notes.subspan(middle));
            return;
        }
        // A chord that is wider than the keyboard.
        for (const Note& note : notes)
        {
            Move({&note, 1}, ShiftOf(note.key, note.key).value());
        }
    }

    [[nodiscard]] NoteChange Result() &&
    {
        return std::move(m_change);
    }

private:
    // The smallest one, in semitones.
    [[nodiscard]] std::optional<int> ShiftOf(int lowest, int highest) const
    {
        int shift = 0;
        while (lowest + shift < m_range.lowest)
        {
            shift += KeysPerOctave;
        }
        while (highest + shift > m_range.highest)
        {
            shift -= KeysPerOctave;
        }
        return lowest + shift >= m_range.lowest ? std::optional{shift} : std::nullopt;
    }

    // Where to divide: at a measure if there are several, and never within a chord. 0 if there is no place.
    [[nodiscard]] size_t MiddleOf(std::span<const Note> notes) const
    {
        const int64_t first = notes.front().startTick;
        const int64_t last = notes.back().startTick;
        const int64_t firstMeasure = m_meter.MeasureAt(first);
        const int64_t lastMeasure = m_meter.MeasureAt(last);
        const int64_t tick = firstMeasure < lastMeasure
                                 ? m_meter.StartOf(firstMeasure + (lastMeasure - firstMeasure + 1) / 2)
                                 : first + (last - first + 1) / 2;
        const auto middle = std::ranges::lower_bound(notes, tick, {}, &Note::startTick);
        return static_cast<size_t>(middle - notes.begin());
    }

    void Move(std::span<const Note> notes, int shift)
    {
        if (shift == 0)
        {
            return;
        }
        const NoteChange moved = Transpose({notes.begin(), notes.end()}, shift);
        m_change.removed.insert(m_change.removed.end(), moved.removed.begin(), moved.removed.end());
        m_change.added.insert(m_change.added.end(), moved.added.begin(), moved.added.end());
    }

    const MeterMap& m_meter;
    KeyRange m_range;
    NoteChange m_change;
};

} // namespace

NoteChange FitToRange(const Song& song, KeyRange range)
{
    FAIL_FAST_IF(range.lowest < 0 || range.highest > 127 || range.highest - range.lowest + 1 < KeysPerOctave);
    std::map<uint16_t, std::vector<Note>> parts;
    for (const Note& note : WithoutDrums(song.Notes()))
    {
        parts[song.Parts().IndexOf(note)].push_back(note);
    }
    Fitter fitter{song.Meter(), range};
    for (const auto& [part, notes] : parts)
    {
        fitter.Fit(notes);
    }
    return std::move(fitter).Result();
}

} // namespace calloo
