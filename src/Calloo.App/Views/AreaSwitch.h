#pragma once

#include "Slipway/Composition/ErrorReporter.h"
#include "Slipway/Themes/IconProvider.h"

namespace calloo
{

// What the user does with the song.
enum class Area
{
    Play,
    Practice,
    Edit,
};

// The buttons that lead from one area to another.
class AreaSwitch
{
public:
    AreaSwitch(std::function<void(Area area)> choose, slipway::IconProvider& icons,
               slipway::ErrorReporter& errors);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void Show(Area area) const;

private:
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_bar;
    std::vector<std::pair<winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton, Area>> m_buttons;
};

} // namespace calloo
