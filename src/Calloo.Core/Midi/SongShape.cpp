#include "Midi/SongShape.h"

#include <algorithm>

#include "Slipway.Core/Domain/MultiplyDivide.h"

namespace calloo
{

KeyRange KeysOf(const Song& song)
{
    constexpr int OctaveSize = 12;
    constexpr int LeastSize = 4 * OctaveSize;
    int lowest = 127;
    int highest = 0;
    for (const Note& note : song.Notes())
    {
        if (note.channel != DrumChannel)
        {
            lowest = std::min<int>(lowest, note.key);
            highest = std::max<int>(highest, note.key);
        }
    }
    if (lowest > highest)
    {
        return {};
    }
    // From a C to a B.
    lowest -= lowest % OctaveSize;
    highest += OctaveSize - 1 - highest % OctaveSize;
    while (highest - lowest + 1 < LeastSize)
    {
        // In turn, the lower side first, so that the music stays in the middle.
        const bool isLower = (highest - lowest + 1) / OctaveSize % 2 == 1;
        (isLower ? lowest : highest) += isLower ? -OctaveSize : OctaveSize;
    }
    // Keys beyond the piano are shown only if the song needs them.
    if (lowest < LowestPianoKey &&
        std::ranges::none_of(
            song.Notes(),
            [](const Note& note) { return note.channel != DrumChannel && note.key < LowestPianoKey; }))
    {
        lowest = LowestPianoKey;
    }
    return {static_cast<uint8_t>(std::max(lowest, 0)), static_cast<uint8_t>(std::min(highest, 127))};
}

std::vector<float> DensityOf(const Song& song, size_t parts)
{
    std::vector<float> density(parts);
    const int64_t end = song.Tempo().TimeAt(song.EndTick());
    if (parts == 0 || end == 0)
    {
        return density;
    }
    for (const Note& note : song.Notes())
    {
        const int64_t part =
            slipway::MultiplyDivide(song.Tempo().TimeAt(note.startTick), static_cast<int64_t>(parts), end);
        density[std::min(static_cast<size_t>(part), parts - 1)] += 1;
    }
    const float most = std::ranges::max(density);
    if (most > 0)
    {
        std::ranges::transform(density, density.begin(), [most](float count) { return count / most; });
    }
    return density;
}

} // namespace calloo
