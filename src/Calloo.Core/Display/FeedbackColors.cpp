#include "Display/FeedbackColors.h"

namespace calloo
{

FeedbackColors::FeedbackColors(bool isDark) noexcept
{
    using slipway::ColorValue;
    constexpr ColorValue AmberOnDark{255, 0xF2, 0xC1, 0x4E};
    constexpr ColorValue AmberOnLight{255, 0x9A, 0x62, 0x00};
    m_colors = isDark ? std::array{ColorValue{255, 0x4C, 0xC3, 0x8A}, AmberOnDark, AmberOnDark,
                                   ColorValue{255, 0xFF, 0x7B, 0x7B}, ColorValue{255, 0xB4, 0xBB, 0xC8}}
                      : std::array{ColorValue{255, 0x1A, 0x7F, 0x4E}, AmberOnLight, AmberOnLight,
                                   ColorValue{255, 0xC4, 0x2B, 0x38}, ColorValue{255, 0x5E, 0x66, 0x73}};
}

FeedbackColors::FeedbackColors(slipway::ColorValue color) noexcept
{
    m_colors.fill(color);
}

slipway::ColorValue FeedbackColors::Of(Verdict verdict) const noexcept
{
    return m_colors[static_cast<size_t>(verdict)];
}

} // namespace calloo
