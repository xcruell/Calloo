#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Themes/IconProvider.h"

namespace calloo
{

struct EmptyPageActions
{
    std::function<void()> open;
    std::function<void()> openExample;
    std::function<void()> createNew;
    std::function<void(const std::wstring& path)> openRecent;
};

// What the window shows while no song is open.
[[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement CreateEmptyPage(
    const EmptyPageActions& actions, const std::vector<std::wstring>& recentFiles,
    slipway::IconProvider& icons, slipway::ErrorReporter& errors);

} // namespace calloo
