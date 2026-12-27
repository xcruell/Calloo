#pragma once

#include <algorithm>
#include <compare>
#include <cstdint>
#include <span>
#include <vector>

namespace calloo
{

struct Note
{
    int64_t startTick{};
    int64_t endTick{};
    uint8_t key{};
    // From 1 to 127.
    uint8_t velocity{};
    uint8_t channel{};
    uint16_t track{};

    // By their start first.
    [[nodiscard]] auto operator<=>(const Note&) const = default;
};

// Finds the notes of a part without looking at all of them, also if some last for the whole song.
class NoteIndex
{
public:
    NoteIndex() = default;
    // The notes are sorted by their start and stay where they are.
    explicit NoteIndex(std::span<const Note> notes);

    // Calls action for each note that sounds at some time between the ticks, in their order.
    template <typename Action> void Visit(int64_t fromTick, int64_t toTick, Action&& action) const
    {
        for (size_t block = 0; block < m_latestEnds.size(); ++block)
        {
            const std::span<const Note> notes = Block(block);
            if (notes.front().startTick >= toTick)
            {
                break;
            }
            if (m_latestEnds[block] < fromTick)
            {
                continue;
            }
            for (const Note& note : notes)
            {
                if (note.startTick < toTick && note.endTick >= fromTick)
                {
                    action(note);
                }
            }
        }
    }

private:
    static constexpr size_t BlockSize = 256;

    [[nodiscard]] std::span<const Note> Block(size_t index) const
    {
        const size_t start = index * BlockSize;
        return m_notes.subspan(start, std::min(BlockSize, m_notes.size() - start));
    }

    std::span<const Note> m_notes;
    // The last end within each block.
    std::vector<int64_t> m_latestEnds;
};

} // namespace calloo
