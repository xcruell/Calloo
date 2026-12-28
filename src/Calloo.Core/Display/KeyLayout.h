#pragma once

#include <optional>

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

    // In relation to the white ones.
    static constexpr float BlackKeyLength = 0.62f;

    KeyLayout(KeyRange range, float width) noexcept;

    [[nodiscard]] KeyRange Range() const noexcept;
    [[nodiscard]] float WhiteWidth() const noexcept;
    // Also for keys outside of the range, which then lie beside it.
    [[nodiscard]] Place Of(int key) const noexcept;
    // The key at this place. depth is 0 at the upper end of the keys and 1 at the lower one.
    [[nodiscard]] std::optional<int> KeyAt(float x, float depth) const noexcept;

private:
    KeyRange m_range;
    float m_whiteWidth;
};

} // namespace calloo
