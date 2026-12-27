#pragma once

#include "Midi/SongShape.h"

namespace calloo
{

// Where the keys of a range lie on a line of a given width. Notes fall on the same places.
class KeyLayout
{
public:
    struct Place
    {
        float left{};
        float width{};
    };

    KeyLayout(KeyRange range, float width) noexcept;

    [[nodiscard]] KeyRange Range() const noexcept;
    [[nodiscard]] float WhiteWidth() const noexcept;
    // Also for keys outside of the range, which then lie beside it.
    [[nodiscard]] Place Of(int key) const noexcept;

private:
    KeyRange m_range;
    float m_whiteWidth;
};

} // namespace calloo
