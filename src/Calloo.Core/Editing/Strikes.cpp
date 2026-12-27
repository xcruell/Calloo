#include "Editing/Strikes.h"

#include <algorithm>

namespace calloo
{

std::vector<std::vector<Note>> StrikesOf(const Song& song)
{
    // The part of a beat within which two notes belong together.
    constexpr int64_t Tolerance = 12;
    std::vector<std::vector<Note>> strikes;
    for (const Note& note : song.Notes())
    {
        if (note.channel == DrumChannel)
        {
            continue;
        }
        const auto [beats, length] = song.Meter().SizeAt(note.startTick);
        const int64_t reach = length / std::max(beats, 1) / Tolerance;
        if (strikes.empty() || note.startTick - strikes.back().front().startTick > reach)
        {
            strikes.emplace_back();
        }
        strikes.back().push_back(note);
    }
    for (std::vector<Note>& strike : strikes)
    {
        std::ranges::stable_sort(strike, {}, &Note::key);
    }
    return strikes;
}

} // namespace calloo
