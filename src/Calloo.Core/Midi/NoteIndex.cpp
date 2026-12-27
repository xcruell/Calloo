#include "Midi/NoteIndex.h"

namespace calloo
{

NoteIndex::NoteIndex(std::span<const Note> notes) : m_notes{notes}
{
    for (size_t start = 0; start < notes.size(); start += BlockSize)
    {
        m_latestEnds.push_back(std::ranges::max(Block(start / BlockSize), {}, &Note::endTick).endTick);
    }
}

} // namespace calloo
