#pragma once

#include <bitset>
#include <cstdint>
#include <string>
#include <vector>

#include "Midi/NoteIndex.h"

namespace calloo
{

struct SongContent;

// The notes that a track plays on one channel: usually one hand or one instrument. A file of format 0 has all
// of them in a single track.
struct Part
{
    static constexpr int NoColor = -1;

    uint16_t track{};
    uint8_t channel{};
    // Often empty. All parts of a track share its name.
    std::wstring name;
    // The numbers of its colors: 0 for the highest part, usually the right hand, 1 for the next one and so
    // on. Drums have none, because no key belongs to them.
    int voice{NoColor};
    // The same, but only 0 for the right hand and 1 for the left one.
    int hand{NoColor};

    [[nodiscard]] bool IsDrums() const noexcept;
};

// The parts of a song in the order of the file. Those without notes are left out.
class PartList
{
public:
    // Whatever comes beyond belongs to the last one. Nobody turns more of them on and off.
    static constexpr size_t MostParts = 256;
    static constexpr uint16_t NoPart = UINT16_MAX;

    PartList(const SongContent& content, const std::vector<Note>& notes);

    [[nodiscard]] const std::vector<Part>& All() const noexcept;
    // NoPart if there are no notes, or no such track.
    [[nodiscard]] uint16_t IndexOf(uint16_t track, uint8_t channel) const noexcept;
    [[nodiscard]] uint16_t IndexOf(const Note& note) const noexcept;

private:
    void ChooseColors(const std::vector<Note>& notes);

    std::vector<Part> m_parts;
    // By track and channel.
    std::vector<uint16_t> m_indexes;
};

using PartSet = std::bitset<PartList::MostParts>;

} // namespace calloo
