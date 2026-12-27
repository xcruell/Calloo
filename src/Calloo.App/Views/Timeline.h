#pragma once

#include "ViewModels/PlaybackViewModel.h"

namespace calloo
{

// The whole song as a line, with how much happens where. A click jumps, and dragging over the notes marks
// the measures that repeat.
class Timeline
{
public:
    Timeline(PlaybackViewModel& playback, slipway::ErrorReporter& errors);
    Timeline(const Timeline&) = delete;
    Timeline& operator=(const Timeline&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // Another song is active.
    void ShowSong();
    void ShowTime(int64_t time);
    // Also after its size has changed.
    void ShowLoop();

private:
    void CreateSlider();
    void ConnectMarking();
    void DrawDensity();
    void ClipPlayed();
    // The time below this place, from the left.
    [[nodiscard]] int64_t TimeAt(const OpenSong& song, double place) const;
    // From the left, and how wide it is. Empty without a loop.
    [[nodiscard]] std::optional<std::pair<double, double>> LoopPlace(const OpenSong& song) const;
    void StartMarking(double place);
    void Mark(double place);

    PlaybackViewModel& m_playback;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_panel;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_density;
    winrt::Microsoft::UI::Xaml::Shapes::Polygon m_ahead;
    winrt::Microsoft::UI::Xaml::Shapes::Polygon m_played;
    winrt::Microsoft::UI::Xaml::Media::RectangleGeometry m_playedArea;
    winrt::Microsoft::UI::Xaml::Shapes::Rectangle m_loop;
    winrt::Microsoft::UI::Xaml::Controls::Slider m_slider;
    // How much was played when it was drawn, in pixels.
    double m_shownPlace{-1};
    // The slider moves because of the music and not because of the user.
    bool m_isFollowing{};

    struct Marking
    {
        double start;
        // The measure at the end that stays where it is.
        int64_t measure;
        // Until then it may still be a click.
        bool hasMoved;
    };
    std::optional<Marking> m_marking;
};

} // namespace calloo
