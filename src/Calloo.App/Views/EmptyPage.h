#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Themes/IconProvider.h"

namespace calloo
{

// What the window shows while no song is open.
[[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement CreateEmptyPage(std::function<void()> open,
                                                                           std::function<void()> openExample,
                                                                           slipway::IconProvider& icons,
                                                                           slipway::ErrorReporter& errors);

} // namespace calloo
