#pragma once

#include <array>

#include "Slipway.Core/Themes/ColorStyles.h"

namespace calloo
{

struct NoteColors
{
    slipway::ColorValue onWhiteKey;
    // Darker.
    slipway::ColorValue onBlackKey;
};

// The colors of the notes, made from the accent of a color style. The first two are for the right and the
// left hand. They differ in brightness and not only in hue, so that everybody can tell them apart.
class NotePalette
{
public:
    NotePalette(slipway::ColorValue accent, bool isDark) noexcept;

    // Starts again after the last color.
    [[nodiscard]] const NoteColors& Of(int voice) const noexcept;

private:
    std::array<NoteColors, 4> m_colors;
};

} // namespace calloo
