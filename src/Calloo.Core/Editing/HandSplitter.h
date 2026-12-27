#pragma once

#include <string>

#include "Editing/NoteChange.h"

namespace calloo
{

enum class Hand
{
    Right,
    Left,
};

struct HandChoice
{
    Note note;
    Hand hand{};
    // The other hand could play it nearly as well.
    bool isUncertain{};
};

// Suggests a hand for each note, without drums, by what hands can reach and how far they would have to move.
[[nodiscard]] std::vector<HandChoice> SuggestHands(const Song& song);
// Puts the notes into two new tracks with these names. All else stays where it is.
[[nodiscard]] SongContent SplitIntoHands(const Song& song, const std::vector<HandChoice>& choices,
                                         const std::wstring& rightName, const std::wstring& leftName);

} // namespace calloo
