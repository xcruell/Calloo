#include "Editing/NoteActions.h"

#include <algorithm>

#include <wil/result.h>

namespace calloo
{

namespace
{

template <typename Edit> NoteChange ChangeEach(const std::vector<Note>& notes, Edit edit)
{
    NoteChange change{.removed = notes, .added = notes};
    std::ranges::for_each(change.added, edit);
    return change;
}

} // namespace

std::vector<Note> WithoutDrums(const std::vector<Note>& notes)
{
    std::vector<Note> others;
    std::ranges::copy_if(notes, std::back_inserter(others),
                         [](const Note& note) { return note.channel != DrumChannel; });
    return others;
}

std::vector<Note> NotesWithin(const Song& song, KeyRange keys, int64_t fromTick, int64_t toTick)
{
    std::vector<Note> found;
    std::ranges::copy_if(song.Notes(), std::back_inserter(found), [&](const Note& note) {
        return note.channel != DrumChannel && note.key >= keys.lowest && note.key <= keys.highest &&
               note.startTick >= fromTick && note.startTick < toTick;
    });
    return found;
}

bool CanTranspose(const std::vector<Note>& notes, int semitones)
{
    return std::ranges::all_of(notes, [semitones](const Note& note) {
        return note.key + semitones >= 0 && note.key + semitones <= 127;
    });
}

NoteChange Transpose(const std::vector<Note>& notes, int semitones)
{
    FAIL_FAST_IF(!CanTranspose(notes, semitones));
    return ChangeEach(notes,
                      [semitones](Note& note) { note.key = static_cast<uint8_t>(note.key + semitones); });
}

NoteChange Move(const std::vector<Note>& notes, int64_t ticks, int semitones)
{
    int64_t distance = ticks;
    int shift = semitones;
    for (const Note& note : notes)
    {
        distance = std::max(distance, -note.startTick);
        if (note.channel != DrumChannel)
        {
            shift = std::clamp(shift, -static_cast<int>(note.key), 127 - note.key);
        }
    }
    return ChangeEach(notes, [distance, shift](Note& note) {
        note.startTick += distance;
        note.endTick += distance;
        note.key = static_cast<uint8_t>(note.key + (note.channel == DrumChannel ? 0 : shift));
    });
}

NoteChange Lengthen(const std::vector<Note>& notes, int64_t ticks, int64_t shortest)
{
    return ChangeEach(notes, [ticks, shortest](Note& note) {
        const int64_t length = note.endTick - note.startTick;
        const int64_t least = std::max<int64_t>(1, std::min(length, shortest));
        note.endTick = note.startTick + std::max(length + ticks, least);
    });
}

NoteChange SetVelocity(const std::vector<Note>& notes, uint8_t velocity)
{
    FAIL_FAST_IF(velocity < 1 || velocity > 127);
    return ChangeEach(notes, [velocity](Note& note) { note.velocity = velocity; });
}

NoteChange MoveToTrack(const std::vector<Note>& notes, uint16_t track)
{
    return ChangeEach(notes, [track](Note& note) { note.track = track; });
}

NoteChange Straighten(const MeterMap& meter, const std::vector<Note>& notes, int64_t distance)
{
    return ChangeEach(notes, [&meter, distance](Note& note) {
        const int64_t way = NearestLine(meter, note.startTick, distance) - note.startTick;
        note.startTick += way;
        note.endTick += way;
    });
}

int64_t LineBefore(const MeterMap& meter, int64_t tick, int64_t distance)
{
    const int64_t start = meter.StartOf(meter.MeasureAt(tick));
    return start + (tick - start) / distance * distance;
}

int64_t NearestLine(const MeterMap& meter, int64_t tick, int64_t distance)
{
    const int64_t before = LineBefore(meter, tick, distance);
    // The next measure may come earlier than the next line.
    const int64_t after = std::min(before + distance, meter.StartOf(meter.MeasureAt(tick) + 1));
    return tick - before < after - tick ? before : after;
}

} // namespace calloo
