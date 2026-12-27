#include "Editing/Simplifier.h"

#include <algorithm>
#include <tuple>

#include <wil/result.h>

#include "Editing/NoteActions.h"
#include "Editing/Strikes.h"

namespace calloo
{

namespace
{

// Keeps the one that lasts longest.
void RemoveDoubles(std::vector<Note>& strike, std::vector<Note>& removed)
{
    for (size_t index = 1; index < strike.size();)
    {
        Note& before = strike[index - 1];
        if (before.key != strike[index].key)
        {
            ++index;
            continue;
        }
        if (strike[index].endTick > before.endTick)
        {
            std::swap(before, strike[index]);
        }
        removed.push_back(strike[index]);
        strike.erase(strike.begin() + static_cast<ptrdiff_t>(index));
    }
}

// Which of the notes in between is missed least: one that sounds in another octave as well, then the one
// that is nearest to its neighbor.
size_t LeastImportant(const std::vector<Note>& strike)
{
    const auto importance = [&strike](size_t index) {
        const Note& note = strike[index];
        const auto isSameTone = [&note](const Note& other) {
            return other.key != note.key && (other.key - note.key) % KeysPerOctave == 0;
        };
        const int distance = std::min(note.key - strike[index - 1].key, strike[index + 1].key - note.key);
        return std::tuple{std::ranges::none_of(strike, isSameTone), distance, note.velocity};
    };
    size_t least = 1;
    for (size_t index = 2; index + 1 < strike.size(); ++index)
    {
        if (importance(index) < importance(least))
        {
            least = index;
        }
    }
    return least;
}

} // namespace

NoteChange Simplify(const Song& song, int strength)
{
    FAIL_FAST_IF(strength < LeastSimplification || strength > MostSimplification);
    NoteChange change;
    for (std::vector<Note>& strike : StrikesOf(song))
    {
        RemoveDoubles(strike, change.removed);
        // 4, 3 and 2.
        const size_t most =
            strength == LeastSimplification ? strike.size() : static_cast<size_t>(6 - strength);
        while (strike.size() > most)
        {
            const size_t least = LeastImportant(strike);
            change.removed.push_back(strike[least]);
            strike.erase(strike.begin() + static_cast<ptrdiff_t>(least));
        }
    }
    return change;
}

} // namespace calloo
