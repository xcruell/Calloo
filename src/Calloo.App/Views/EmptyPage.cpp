#include "pch.h"
#include "Views/EmptyPage.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Start page";
constexpr size_t MostRecentFiles = 6;

StackPanel CreateRecentFiles(const EmptyPageActions& actions, const std::vector<std::wstring>& files,
                             slipway::IconProvider& icons, slipway::ErrorReporter& errors)
{
    StackPanel list;
    list.HorizontalAlignment(HorizontalAlignment::Center);
    list.Width(slipway::ThemeResource<double>(L"RecentListWidth"));
    list.Children().Append(slipway::CreateText(CurrentTexts().recentFiles(), L"TopicNameStyle"));
    for (const std::wstring& path : files | std::views::take(MostRecentFiles))
    {
        const std::wstring name = slipway::NameIn(path);
        StackPanel content;
        content.Orientation(Orientation::Horizontal);
        content.Spacing(slipway::ThemeResource<double>(L"PartSpacing"));
        content.Children().Append(slipway::CreateIcon(icons.Get(Icon::Song), L"RowIconSize"));
        content.Children().Append(slipway::CreateText(name, L"RecentNameStyle"));
        Button button;
        button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"RecentButtonStyle"));
        button.Content(content);
        Automation::AutomationProperties::SetName(button, name);
        ToolTipService::SetToolTip(button, winrt::box_value(winrt::hstring{path}));
        button.Click([open = actions.openRecent, path, &errors](auto&&, auto&&) {
            errors.Guard(ErrorContext, [&] { open(path); });
        });
        list.Children().Append(button);
    }
    return list;
}

} // namespace

FrameworkElement CreateEmptyPage(const EmptyPageActions& actions,
                                 const std::vector<std::wstring>& recentFiles, slipway::IconProvider& icons,
                                 slipway::ErrorReporter& errors)
{
    const Texts& texts = CurrentTexts();
    const double spacing = slipway::ThemeResource<double>(L"EmptySpacing");
    StackPanel buttons;
    buttons.Orientation(Orientation::Horizontal);
    buttons.HorizontalAlignment(HorizontalAlignment::Center);
    buttons.Spacing(spacing);
    for (const auto& [name, click] :
         {std::pair{texts.open(), actions.open}, std::pair{texts.openExample(), actions.openExample},
          std::pair{texts.newSong(), actions.createNew}})
    {
        Button button;
        button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"DialogButtonStyle"));
        button.Content(winrt::box_value(name));
        button.Click([click = click, &errors](auto&&, auto&&) { errors.Guard(ErrorContext, click); });
        buttons.Children().Append(button);
    }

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
    if (!recentFiles.empty())
    {
        page.Children().Append(CreateRecentFiles(actions, recentFiles, icons, errors));
    }
    return page;
}

} // namespace calloo
