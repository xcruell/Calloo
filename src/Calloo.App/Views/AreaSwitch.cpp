#include "pch.h"
#include "Views/AreaSwitch.h"

#include "Language/Texts.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

AreaSwitch::AreaSwitch(std::function<void(Area area)> choose, slipway::IconProvider& icons,
                       slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    m_bar.Orientation(Orientation::Horizontal);
    m_bar.Spacing(slipway::ThemeResource<double>(L"TransportOptionSpacing"));
    m_bar.Margin(slipway::ThemeResource<Thickness>(L"AreaSwitchMargin"));
    for (const auto& [area, name, icon] : {std::tuple{Area::Play, texts.play(), Icon::Play},
                                           std::tuple{Area::Practice, texts.practice(), Icon::Practice},
                                           std::tuple{Area::Edit, texts.edit(), Icon::Edit}})
    {
        StackPanel content;
        content.Orientation(Orientation::Horizontal);
        content.Spacing(slipway::ThemeResource<double>(L"AreaTextSpacing"));
        content.Margin(slipway::ThemeResource<Thickness>(L"AreaContentMargin"));
        content.Children().Append(slipway::CreateIcon(icons.Get(icon), L"RowIconSize"));
        content.Children().Append(slipway::CreateText(name, L"SpeedTextStyle"));
        Primitives::ToggleButton button;
        button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"AreaButtonStyle"));
        button.Content(content);
        Automation::AutomationProperties::SetName(button, name);
        button.Click([choose, area = area, &errors](auto&&, auto&&) {
            errors.Guard(L"Areas", [&] { choose(area); });
        });
        m_buttons.emplace_back(button, area);
        m_bar.Children().Append(button);
    }
}

FrameworkElement AreaSwitch::Element() const
{
    return m_bar;
}

void AreaSwitch::Show(Area area) const
{
    for (const auto& [button, own] : m_buttons)
    {
        button.IsChecked(own == area);
    }
}

} // namespace calloo
