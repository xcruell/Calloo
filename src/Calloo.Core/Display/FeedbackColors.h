#pragma once

#include <array>

#include "Practice/PracticeSession.h"
#include "Slipway.Core/Themes/ColorStyles.h"

namespace calloo
{

// The same in all color styles, because they always mean the same. Each has a sign as well.
class FeedbackColors
{
public:
    explicit FeedbackColors(bool isDark) noexcept;
    // For the contrast mode of Windows, where only the signs differ.
    explicit FeedbackColors(slipway::ColorValue color) noexcept;

    [[nodiscard]] slipway::ColorValue Of(Verdict verdict) const noexcept;

private:
    // By verdict.
    std::array<slipway::ColorValue, 5> m_colors;
};

} // namespace calloo
