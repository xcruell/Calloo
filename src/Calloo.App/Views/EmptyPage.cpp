#include "pch.h"
#include "Views/EmptyPage.h"

#include "Language/Texts.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

FrameworkElement CreateEmptyPage(std::function<void()> open, std::function<void()> openExample,
                                 slipway::IconProvider& icons, slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const auto createButton = [&errors](const wchar_t* name, std::function<void()> click) {
        Button button;
        button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"DialogButtonStyle"));
        button.Content(winrt::box_value(name));
        button.Click(
            [&errors, click = std::move(click)](auto&&, auto&&) { errors.Guard(L"Start page", click); });
        return button;
    };
    const double spacing = slipway::ThemeResource<double>(L"EmptySpacing");
    StackPanel buttons;
    buttons.Orientation(Orientation::Horizontal);
    buttons.HorizontalAlignment(HorizontalAlignment::Center);
    buttons.Spacing(spacing);
    buttons.Children().Append(createButton(texts.open(), std::move(open)));
    buttons.Children().Append(createButton(texts.openExample(), std::move(openExample)));

    const auto title = slipway::CreateText(texts.emptyTitle(), L"PageHeadingStyle");
    title.HorizontalAlignment(HorizontalAlignment::Center);
    const auto hint = slipway::CreateText(texts.emptyHint(), L"SettingsTextStyle");
    hint.HorizontalAlignment(HorizontalAlignment::Center);
    StackPanel page;
    page.VerticalAlignment(VerticalAlignment::Center);
    page.Spacing(spacing);
    page.Children().Append(slipway::CreateIcon(icons.Get(Icon::Calloo), L"EmptyIconSize"));
    page.Children().Append(title);
    page.Children().Append(hint);
    page.Children().Append(buttons);
    return page;
}

} // namespace calloo
