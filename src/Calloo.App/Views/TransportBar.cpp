#include "pch.h"
#include "Views/TransportBar.h"

#include "Language/Texts.h"
#include "Slipway/Controls/StyledElements.h"
#include "Slipway/Themes/ThemeResource.h"
#include "Themes/Icons.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Transport";

std::wstring ClockText(long long seconds)
{
    const long long hours = seconds / 3600;
    const long long minutes = seconds / 60 % 60;
    return hours > 0 ? std::format(L"{}:{:02}:{:02}", hours, minutes, seconds % 60)
                     : std::format(L"{}:{:02}", minutes, seconds % 60);
}

// Its content is new each time, so that it always shows what is true.
Flyout CreateFlyout(const PlaybackPanels& panels, UIElement (PlaybackPanels::*create)() const,
                    slipway::ErrorReporter& errors)
{
    Flyout flyout;
    flyout.FlyoutPresenterStyle(
        slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"PanelFlyoutStyle"));
    flyout.Placement(Primitives::FlyoutPlacementMode::Top);
    flyout.Opening(
        [&panels, create, &errors](winrt::Windows::Foundation::IInspectable const& sender, auto&&) {
            errors.Guard(ErrorContext, [&] { sender.as<Flyout>().Content((panels.*create)()); });
        });
    return flyout;
}

} // namespace

TransportBar::TransportBar(PlaybackViewModel& playback, LivePlaying& live, UserSettings& settings,
                           slipway::IconProvider& icons, slipway::ErrorReporter& errors,
                           PlaybackPanels::ColorOf colorOf)
    : m_playback{playback}, m_live{live}, m_settings{settings}, m_icons{icons}, m_errors{errors},
      m_panels{playback, live, settings, icons, errors, std::move(colorOf)}, m_timeline{playback, errors}
{
    m_bar.ColumnSpacing(slipway::ThemeResource<double>(L"TransportSpacing"));
    for (const GridUnitType unit :
         {GridUnitType::Auto, GridUnitType::Auto, GridUnitType::Star, GridUnitType::Auto, GridUnitType::Auto})
    {
        ColumnDefinition column;
        column.Width({1, unit});
        m_bar.ColumnDefinitions().Append(column);
    }
    m_play.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"PlayButtonStyle"));
    m_playIcon = slipway::CreateIcon(m_icons.Get(Icon::Play), L"PlayIconSize");
    m_play.Content(m_playIcon);
    m_record.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"TransportOptionStyle"));
    m_recordIcon = slipway::CreateIcon(m_icons.Get(Icon::Record), L"ToolbarIconSize");
    m_record.Content(m_recordIcon);
    m_time = slipway::CreateText({}, L"TransportTimeStyle");

    const Texts& texts = CurrentTexts();
    CreateSpeedButton();
    StackPanel options;
    options.Orientation(Orientation::Horizontal);
    options.Spacing(slipway::ThemeResource<double>(L"TransportOptionSpacing"));
    options.Children().Append(m_speed);
    options.Children().Append(
        CreateOption(texts.playPiano(), Icon::Keyboard, &PlaybackPanels::CreateLive, m_liveMark));
    options.Children().Append(
        CreateOption(texts.loop(), Icon::Loop, &PlaybackPanels::CreateLoop, m_loopMark));
    options.Children().Append(
        CreateOption(texts.metronome(), Icon::Metronome, &PlaybackPanels::CreateMetronome, m_metronomeMark));
    options.Children().Append(
        CreateOption(texts.parts(), Icon::Parts, &PlaybackPanels::CreateParts, m_partsMark));

    int column = 0;
    for (const FrameworkElement& element :
         std::initializer_list<FrameworkElement>{m_play, m_record, m_timeline.Element(), m_time, options})
    {
        Grid::SetColumn(element, column++);
        m_bar.Children().Append(element);
    }
}

void TransportBar::CreateSpeedButton()
{
    m_speed.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"SpeedButtonStyle"));
    m_speedText = slipway::CreateText({}, L"SpeedTextStyle");
    m_speed.Content(m_speedText);
    m_speed.Flyout(CreateFlyout(m_panels, &PlaybackPanels::CreateSpeed, m_errors));
    ToolTipService::SetToolTip(m_speed, winrt::box_value(winrt::hstring{CurrentTexts().speed()}));
}

Button TransportBar::CreateOption(const wchar_t* name, slipway::IconName icon, CreatePanel create,
                                  Shapes::Ellipse const& mark)
{
    mark.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"OptionMarkStyle"));
    Grid content;
    content.Children().Append(slipway::CreateIcon(m_icons.Get(icon), L"ToolbarIconSize"));
    content.Children().Append(mark);
    Button button;
    button.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(L"TransportOptionStyle"));
    button.Content(content);
    button.Flyout(CreateFlyout(m_panels, create, m_errors));
    Automation::AutomationProperties::SetName(button, name);
    ToolTipService::SetToolTip(button, winrt::box_value(winrt::hstring{name}));
    return button;
}

FrameworkElement TransportBar::Element() const
{
    return m_bar;
}

const Button& TransportBar::PlayButton() const noexcept
{
    return m_play;
}

const Button& TransportBar::RecordButton() const noexcept
{
    return m_record;
}

void TransportBar::ShowSong()
{
    const OpenSong* song = m_playback.Active();
    m_bar.Visibility(song ? Visibility::Visible : Visibility::Collapsed);
    if (song)
    {
        m_shownSecond = -1;
        m_timeline.ShowSong();
        ShowState();
    }
}

void TransportBar::ShowState()
{
    const bool isPlaying = m_playback.IsPlaying();
    m_playIcon.Source(m_icons.Get(isPlaying ? Icon::Pause : Icon::Play));
    Automation::AutomationProperties::SetName(m_play,
                                              isPlaying ? CurrentTexts().pause() : CurrentTexts().play());
    const bool isRecording = m_playback.IsRecording();
    m_recordIcon.Source(m_icons.Get(isRecording ? Icon::StopRecording : Icon::Record));
    const winrt::hstring record{isRecording ? CurrentTexts().stopRecording() : CurrentTexts().record()};
    Automation::AutomationProperties::SetName(m_record, record);
    ToolTipService::SetToolTip(m_record, winrt::box_value(record));
    m_liveMark.Opacity(m_live.UsesComputerKeys() ? 1 : 0);
    const MetronomeOptions& metronome = m_settings.Current().metronome;
    m_metronomeMark.Opacity(metronome.isOn || metronome.countsIn ? 1 : 0);
    if (const OpenSong* song = m_playback.Active())
    {
        const PartSwitches& switches = song->switches;
        m_loopMark.Opacity(song->isLooping ? 1 : 0);
        m_partsMark.Opacity((switches.silent | switches.hidden | switches.alone).any() ? 1 : 0);
        m_timeline.ShowLoop();
        ShowSpeed();
    }
}

void TransportBar::ShowSpeed()
{
    if (const int speed = m_playback.Active()->speed; speed != m_shownSpeed)
    {
        m_shownSpeed = speed;
        const std::wstring text = std::format(L"{} %", speed);
        m_speedText.Text(text);
        Automation::AutomationProperties::SetName(m_speed,
                                                  std::format(L"{}: {}", CurrentTexts().speed(), text));
    }
}

void TransportBar::ShowTime(int64_t time)
{
    const OpenSong* song = m_playback.Active();
    if (!song)
    {
        return;
    }
    m_timeline.ShowTime(time);
    ShowSpeed();
    const TempoMap& tempo = song->score->Piece().Tempo();
    if (const auto second = static_cast<long long>(tempo.Seconds(time)); second != m_shownSecond)
    {
        m_shownSecond = second;
        const auto all = static_cast<long long>(tempo.Seconds(song->score->EndTime()));
        m_time.Text(std::format(L"{} / {}", ClockText(second), ClockText(all)));
    }
}

} // namespace calloo
