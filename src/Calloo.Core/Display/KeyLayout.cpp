#include "Display/KeyLayout.h"

#include <algorithm>
#include <array>

namespace calloo
{

namespace
{

constexpr float BlackWidth = 0.58f;

// White keys below this one, starting at key 0.
int WhitesBelow(int key) noexcept
{
    constexpr std::array<int, 12> InOctave{0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    return key / 12 * 7 + InOctave[key % 12];
}

// How far a black key is moved from the line between two white ones, as on a piano.
float Offset(int key) noexcept
{
    switch (key % 12)
    {
    case 1:
    case 6:
        return -0.1f;
    case 3:
    case 10:
        return 0.1f;
    default:
        return 0;
    }
}

} // namespace

KeyLayout::KeyLayout(KeyRange range, float width) noexcept
    : m_range{range},
      m_whiteWidth{width / static_cast<float>(std::max(WhitesBelow(range.highest) +
                                                           (IsBlackKey(range.highest) ? 0 : 1) -
                                                           WhitesBelow(range.lowest),
                                                       1))}
{
}

KeyRange KeyLayout::Range() const noexcept
{
    return m_range;
}

float KeyLayout::WhiteWidth() const noexcept
{
    return m_whiteWidth;
}

KeyLayout::Place KeyLayout::Of(int key) const noexcept
{
    const float line = static_cast<float>(WhitesBelow(key) - WhitesBelow(m_range.lowest)) * m_whiteWidth;
    if (!IsBlackKey(key))
    {
        return {line, m_whiteWidth};
    }
    const float width = m_whiteWidth * BlackWidth;
    return {line - width / 2 + Offset(key) * m_whiteWidth, width};
}

std::optional<int> KeyLayout::KeyAt(float x, float depth) const noexcept
{
    if (depth < 0 || depth > 1)
    {
        return std::nullopt;
    }
    // Black keys lie on top of the white ones.
    for (const bool isBlack : {true, false})
    {
        for (int key = m_range.lowest; key <= m_range.highest; ++key)
        {
            const Place place = Of(key);
            if (IsBlackKey(key) == isBlack && x >= place.left && x < place.left + place.width &&
                (!isBlack || depth <= BlackKeyLength))
            {
                return key;
            }
        }
    }
    return std::nullopt;
}

} // namespace calloo
