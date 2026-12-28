#pragma once

#include "Views/PlaybackPanels.h"
#include "Views/Timeline.h"

namespace calloo
{

// The narrow bar below the stage: play, the whole song as a line, the time, and what one can set while
// practicing.
class TransportBar
{
public:
    TransportBar(PlaybackViewModel& playback, LivePlaying& live, UserSettings& settings,
                 slipway::IconProvider& icons, slipway::ErrorReporter& errors,
                 PlaybackPanels::ColorOf colorOf);
    TransportBar(const TransportBar&) = delete;
    TransportBar& operator=(const TransportBar&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // The button that starts and stops, for the command that belongs to it.
    [[nodiscard]] const winrt::Microsoft::UI::Xaml::Controls::Button& PlayButton() const noexcept;
    [[nodiscard]] const winrt::Microsoft::UI::Xaml::Controls::Button& RecordButton() const noexcept;
    // Another song is active.
    void ShowSong();
    // The music has started or stopped, or something about it was set.
    void ShowState();
    void ShowTime(int64_t time);

private:
    using CreatePanel = winrt::Microsoft::UI::Xaml::UIElement (PlaybackPanels::*)() const;

    void CreateSpeedButton();
    // It opens a panel.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Button CreateOption(
        const wchar_t* name, slipway::IconName icon, CreatePanel create,
        winrt::Microsoft::UI::Xaml::Shapes::Ellipse const& mark);
    void ShowSpeed();

    PlaybackViewModel& m_playback;
    const LivePlaying& m_live;
    const UserSettings& m_settings;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    PlaybackPanels m_panels;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_bar;
    winrt::Microsoft::UI::Xaml::Controls::Button m_play;
    winrt::Microsoft::UI::Xaml::Controls::Image m_playIcon{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button m_record;
    winrt::Microsoft::UI::Xaml::Controls::Image m_recordIcon{nullptr};
    Timeline m_timeline;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_time{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Button m_speed;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_speedText{nullptr};
    // On the buttons whose panel has something turned on.
    winrt::Microsoft::UI::Xaml::Shapes::Ellipse m_liveMark;
    winrt::Microsoft::UI::Xaml::Shapes::Ellipse m_loopMark;
    winrt::Microsoft::UI::Xaml::Shapes::Ellipse m_metronomeMark;
    winrt::Microsoft::UI::Xaml::Shapes::Ellipse m_partsMark;
    long long m_shownSecond{-1};
    int m_shownSpeed{};
};

} // namespace calloo
