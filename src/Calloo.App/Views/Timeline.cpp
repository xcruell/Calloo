#include "pch.h"
#include "Views/Timeline.h"

#include "Language/Texts.h"
#include "Slipway/Themes/ThemeResource.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using namespace winrt::Microsoft::UI::Xaml::Controls;

namespace
{

constexpr const wchar_t* ErrorContext = L"Timeline";
constexpr double SecondsPerStep = 5;

template <typename Element> void UseStyle(Element const& element, const wchar_t* name)
{
    element.Style(slipway::ThemeResource<winrt::Microsoft::UI::Xaml::Style>(name));
}

} // namespace

Timeline::Timeline(PlaybackViewModel& playback, slipway::ErrorReporter& errors)
    : m_playback{playback}, m_errors{errors}
{
    UseStyle(m_ahead, L"DensityAheadStyle");
    UseStyle(m_played, L"DensityPlayedStyle");
    UseStyle(m_loop, L"LoopAreaStyle");
    m_density.Height(slipway::ThemeResource<double>(L"DensityHeight"));
    // Without a background, the mouse would only find the shapes.
    m_density.Background(Media::SolidColorBrush{winrt::Microsoft::UI::Colors::Transparent()});
    m_density.Children().Append(m_ahead);
    m_density.Children().Append(m_played);
    m_density.Children().Append(m_loop);
    // The empty edge of the slider reaches into it.
    Canvas::SetZIndex(m_density, 1);
    m_played.Clip(m_playedArea);
    m_density.SizeChanged([this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            DrawDensity();
            ShowLoop();
        });
    });
    ToolTipService::SetToolTip(m_density, winrt::box_value(winrt::hstring{CurrentTexts().loopHint()}));
    CreateSlider();
    ConnectMarking();
    m_panel.VerticalAlignment(VerticalAlignment::Center);
    m_panel.Children().Append(m_density);
    m_panel.Children().Append(m_slider);
}

FrameworkElement Timeline::Element() const
{
    return m_panel;
}

void Timeline::CreateSlider()
{
    Automation::AutomationProperties::SetName(m_slider, CurrentTexts().position());
    m_slider.Margin(slipway::ThemeResource<Thickness>(L"TimelineSliderMargin"));
    m_slider.IsThumbToolTipEnabled(false);
    m_slider.StepFrequency(0.01);
    m_slider.SmallChange(SecondsPerStep);
    m_slider.LargeChange(SecondsPerStep * 4);
    m_slider.ValueChanged([this](auto&&, Primitives::RangeBaseValueChangedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            if (const OpenSong* song = m_playback.Active(); song && !m_isFollowing)
            {
                m_playback.JumpTo(song->score->Piece().Tempo().FromSeconds(args.NewValue()));
            }
        });
    });
}

void Timeline::ConnectMarking()
{
    using Input::PointerRoutedEventArgs;
    const auto place = [this](PointerRoutedEventArgs const& args) {
        return static_cast<double>(args.GetCurrentPoint(m_density).Position().X);
    };
    m_density.PointerPressed([this, place](auto&&, PointerRoutedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            if (args.GetCurrentPoint(m_density).Properties().IsLeftButtonPressed() &&
                m_density.CapturePointer(args.Pointer()))
            {
                StartMarking(place(args));
                args.Handled(true);
            }
        });
    });
    m_density.PointerMoved([this, place](auto&&, PointerRoutedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] { Mark(place(args)); });
    });
    m_density.PointerReleased([this, place](auto&&, PointerRoutedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            const std::optional<Marking> marking = std::exchange(m_marking, std::nullopt);
            m_density.ReleasePointerCapture(args.Pointer());
            if (const OpenSong* song = m_playback.Active(); song && marking && !marking->hasMoved)
            {
                m_playback.JumpTo(TimeAt(*song, place(args)));
            }
        });
    });
    m_density.PointerCaptureLost([this](auto&&, auto&&) { m_marking.reset(); });
}

int64_t Timeline::TimeAt(const OpenSong& song, double place) const
{
    const double share = std::clamp(place / std::max(m_density.ActualWidth(), 1.0), 0.0, 1.0);
    return static_cast<int64_t>(share * static_cast<double>(song.score->EndTime()));
}

std::optional<std::pair<double, double>> Timeline::LoopPlace(const OpenSong& song) const
{
    if (!song.isLooping || !song.loop || song.score->EndTime() == 0)
    {
        return std::nullopt;
    }
    const Song& piece = song.score->Piece();
    const auto placeOf = [&](int64_t measure) {
        const int64_t time =
            std::min(piece.Tempo().TimeAt(piece.Meter().StartOf(measure)), song.score->EndTime());
        return m_density.ActualWidth() * static_cast<double>(time) /
               static_cast<double>(song.score->EndTime());
    };
    const double left = placeOf(song.loop->first);
    return std::pair{left, placeOf(song.loop->last + 1) - left};
}

void Timeline::StartMarking(double place)
{
    const OpenSong* song = m_playback.Active();
    if (!song)
    {
        return;
    }
    m_marking = {place, song->MeasureAt(TimeAt(*song, place)), false};
    if (const auto loop = LoopPlace(*song))
    {
        // Whoever takes hold of one end moves it, and the other one stays.
        const double reach = slipway::ThemeResource<double>(L"LoopEdgeReach");
        if (std::abs(place - loop->first) <= reach)
        {
            m_marking->measure = song->loop->last;
        }
        else if (std::abs(place - loop->first - loop->second) <= reach)
        {
            m_marking->measure = song->loop->first;
        }
    }
}

void Timeline::Mark(double place)
{
    const OpenSong* song = m_playback.Active();
    if (!song || !m_marking)
    {
        return;
    }
    // A hand is never quite still while it clicks.
    m_marking->hasMoved |= std::abs(place - m_marking->start) > GetSystemMetrics(SM_CXDRAG);
    if (!m_marking->hasMoved)
    {
        return;
    }
    const int64_t measure = song->MeasureAt(TimeAt(*song, place));
    const MeasureRange range{std::min(measure, m_marking->measure), std::max(measure, m_marking->measure)};
    if (!song->isLooping || song->loop != range)
    {
        m_playback.SetLoop(range);
    }
}

void Timeline::ShowSong()
{
    const OpenSong* song = m_playback.Active();
    if (!song)
    {
        return;
    }
    const auto following = wil::scope_exit([this] { m_isFollowing = false; });
    m_isFollowing = true;
    m_shownPlace = -1;
    m_slider.Maximum(song->score->Piece().Tempo().Seconds(song->score->EndTime()));
    DrawDensity();
    ShowLoop();
}

void Timeline::ShowTime(int64_t time)
{
    if (const OpenSong* song = m_playback.Active())
    {
        // The music moves on with every picture, but the line only now and then by a pixel.
        const double pixels = m_density.ActualWidth() * m_panel.XamlRoot().RasterizationScale();
        const double place = std::round(pixels * static_cast<double>(time) /
                                        static_cast<double>(std::max<int64_t>(song->score->EndTime(), 1)));
        if (place == m_shownPlace)
        {
            return;
        }
        m_shownPlace = place;
        const auto following = wil::scope_exit([this] { m_isFollowing = false; });
        m_isFollowing = true;
        m_slider.Value(song->score->Piece().Tempo().Seconds(time));
        ClipPlayed();
    }
}

void Timeline::ShowLoop()
{
    const OpenSong* song = m_playback.Active();
    const auto place = song ? LoopPlace(*song) : std::nullopt;
    m_loop.Visibility(place ? Visibility::Visible : Visibility::Collapsed);
    if (place)
    {
        m_loop.Margin({place->first, 0, 0, 0});
        m_loop.Width(std::max(place->second, 1.0));
    }
}

void Timeline::DrawDensity()
{
    const OpenSong* song = m_playback.Active();
    const double width = m_density.ActualWidth();
    const double height = m_density.ActualHeight();
    if (!song || width == 0)
    {
        return;
    }
    // Two of them, because a point belongs to one shape only.
    for (const Shapes::Polygon& shape : {m_ahead, m_played})
    {
        Media::PointCollection points;
        points.Append({0, static_cast<float>(height)});
        const double step = width / static_cast<double>(song->density.size());
        for (size_t part = 0; part < song->density.size(); ++part)
        {
            const auto top = static_cast<float>(height * (1 - song->density[part]));
            points.Append({static_cast<float>(step * static_cast<double>(part)), top});
            points.Append({static_cast<float>(step * static_cast<double>(part + 1)), top});
        }
        points.Append({static_cast<float>(width), static_cast<float>(height)});
        shape.Points(points);
    }
    ClipPlayed();
}

void Timeline::ClipPlayed()
{
    const double share = m_slider.Maximum() > 0 ? m_slider.Value() / m_slider.Maximum() : 0;
    m_playedArea.Rect({0, 0, static_cast<float>(m_density.ActualWidth() * share),
                       static_cast<float>(m_density.ActualHeight())});
}

} // namespace calloo
