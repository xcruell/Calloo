#include "pch.h"
#include "Views/PracticeBar.h"

#include "Language/Texts.h"
#include "Slipway.Core/Language/Language.h"
#include "Slipway/Controls/SettingsCard.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Controls/ValueSlider.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Practice tools";

void Name(FrameworkElement const& element, const wchar_t* name)
{
    Automation::AutomationProperties::SetName(element, name);
    ToolTipService::SetToolTip(element, winrt::box_value(winrt::hstring{name}));
}

std::wstring NameOfSpot(const PracticeSpot& spot)
{
    // For people, the first measure is number 1.
    return spot.first == spot.last ? CurrentTexts().oneMeasure(spot.first + 1)
                                   : CurrentTexts().loopMeasures(spot.first + 1, spot.last + 1);
}

} // namespace

PracticeBar::PracticeBar(Practicing& practicing, UserSettings& settings, slipway::IconProvider& icons,
                         slipway::ErrorReporter& errors)
    : m_practicing{practicing}, m_settings{settings}, m_icons{icons}, m_errors{errors}
{
    const Texts& texts = CurrentTexts();
    m_bar.Orientation(Orientation::Horizontal);
    m_bar.Spacing(slipway::ThemeResource<double>(L"TransportOptionSpacing"));
    m_waits.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"TransportBrushStyle"));
    m_waits.Content(slipway::CreateIcon(m_icons.Get(Icon::Waits), L"ToolbarIconSize"));
    Name(m_waits, texts.waitsForMe());
    m_waits.Click([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { ToggleWaiting(); }); });
    m_bar.Children().Append(m_waits);
    AddTool(texts.practiceOptions(), Icon::Notes, &PracticeBar::CreateOptionsPanel);
    AddTool(texts.practiceSpots(), Icon::Spots, &PracticeBar::CreateSpotsPanel);
    m_text = slipway::CreateText({}, L"SpeedTextStyle");
    m_text.Margin(slipway::ThemeResource<Thickness>(L"EditTextMargin"));
    m_bar.Children().Append(m_text);
    Update();
}

FrameworkElement PracticeBar::Element() const
{
    return m_bar;
}

void PracticeBar::ToggleWaiting()
{
    m_settings.Change([](Settings& settings) { settings.practice.waits = !settings.practice.waits; });
    m_practicing.ApplySettings();
    Update();
}

void PracticeBar::Update() const
{
    const Texts& texts = CurrentTexts();
    m_waits.IsChecked(m_settings.Current().practice.waits);
    const Practicing::Totals& totals = m_practicing.Current();
    const bool hasPlayed = totals.right + totals.early + totals.late + totals.missed + totals.wrong > 0;
    m_text.Text(hasPlayed
                    ? std::format(L"{}: {}   {}: {}   {}: {}", texts.right(), totals.right, texts.offBeat(),
                                  totals.early + totals.late, texts.mistakes(), totals.missed + totals.wrong)
                    : std::wstring{texts.practiceHint()});
}

void PracticeBar::AddTool(const wchar_t* name, slipway::IconName icon, CreatePanel create)
{
    Button button;
    button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"TransportOptionStyle"));
    button.Content(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    Name(button, name);
    Flyout flyout;
    flyout.FlyoutPresenterStyle(
        slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"PanelFlyoutStyle"));
    flyout.Placement(Primitives::FlyoutPlacementMode::Top);
    flyout.Opening([this, create](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            m_openPanel = sender.as<Flyout>();
            m_openPanel.Content((this->*create)());
        });
    });
    button.Flyout(flyout);
    m_bar.Children().Append(button);
}

UIElement PracticeBar::CreateOptionsPanel()
{
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"PanelWidth"));
    slipway::AddHint(panel, CurrentTexts().ownPartsHint());
    panel.Children().Append(CreateWindowSlider(m_settings, m_practicing, m_errors));
    slipway::AddHint(panel, CurrentTexts().timeWindowHint());
    return panel;
}

UIElement PracticeBar::CreateSpotsPanel()
{
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"PanelWidth"));
    panel.Children().Append(slipway::CreateText(CurrentTexts().practiceSpots(), L"TopicNameStyle"));
    slipway::AddHint(panel,
                     m_practicing.Spots().empty() ? CurrentTexts().noSpots() : CurrentTexts().spotsHint());
    for (const PracticeSpot& spot : m_practicing.Spots())
    {
        slipway::AddButton(panel, NameOfSpot(spot).c_str(), m_errors, [this, spot] {
            m_openPanel.Hide();
            m_practicing.PracticeThis(spot);
        });
    }
    return panel;
}

UIElement CreateWindowSlider(UserSettings& settings, Practicing& practicing, slipway::ErrorReporter& errors)
{
    const auto change = [&settings, &practicing](double value) {
        settings.Change([value](Settings& all) { all.practice.window = value; });
        practicing.ApplySettings();
    };
    return slipway::ValueSlider{{.name = CurrentTexts().timeWindow(),
                                 .unit = L"ms",
                                 .factor = 1000,
                                 .minimum = PracticeOptions::NarrowestWindow,
                                 .maximum = PracticeOptions::WidestWindow,
                                 .step = 10,
                                 .read = [&settings] { return settings.Current().practice.window; },
                                 .write = change,
                                 .reset = [change] { change(PracticeOptions{}.window); }},
                                errors}
        .Element();
}

void ShowPracticeOverview(FrameworkElement const& owner, const Practicing::Totals& totals,
                          Practicing& practicing, slipway::DialogQueue& dialogs)
{
    const Texts& texts = CurrentTexts();
    const int asked = totals.right + totals.early + totals.late + totals.missed;
    StackPanel panel;
    panel.Width(slipway::ThemeResource<double>(L"PanelWidth"));
    const auto add = [&panel](const std::wstring& line) {
        panel.Children().Append(slipway::CreateText(line, L"FormTextStyle"));
    };
    // Even the worst round deserves a kind word.
    const bool isGreat = (totals.missed + totals.wrong) * 10 <= asked;
    add(std::wstring{isGreat ? texts.wentGreat() : texts.keepGoing()});
    add(texts.notesHit(totals.right + totals.early + totals.late, asked));
    for (const auto& [name, count] :
         {std::pair{texts.tooEarly(), totals.early}, std::pair{texts.tooLate(), totals.late},
          std::pair{texts.missed(), totals.missed}, std::pair{texts.wrong(), totals.wrong}})
    {
        if (count > 0)
        {
            add(std::format(L"{}: {}", name, count));
        }
    }
    const auto dialog = slipway::BuildDialog(owner, texts.overview(), panel);
    const std::vector<PracticeSpot> spots = practicing.Spots();
    if (!spots.empty())
    {
        add(texts.nextSpot(NameOfSpot(spots.front())));
        dialog.PrimaryButtonText(texts.practiceSpot());
    }
    dialog.CloseButtonText(slipway::CurrentTexts().close());
    dialogs.Show(dialog, [&practicing, spots](ContentDialogResult chosen) {
        if (chosen == ContentDialogResult::Primary)
        {
            practicing.PracticeThis(spots.front());
        }
    });
}

} // namespace calloo
