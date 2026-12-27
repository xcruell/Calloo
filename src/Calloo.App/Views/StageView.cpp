#include "pch.h"
#include "Views/StageView.h"

#include "Slipway/Composition/UiThread.h"

#include <dwmapi.h>
#include <microsoft.ui.xaml.media.dxinterop.h>

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;

namespace
{

constexpr const wchar_t* ErrorContext = L"Stage";

// When the picture that is drawn now appears on the screen.
int64_t NextPictureCounter()
{
    DWM_TIMING_INFO timing{};
    timing.cbSize = sizeof(timing);
    winrt::check_hresult(DwmGetCompositionTimingInfo(nullptr, &timing));
    const auto period = static_cast<int64_t>(timing.qpcRefreshPeriod);
    const int64_t passed = std::max<int64_t>(CurrentCounter() - static_cast<int64_t>(timing.qpcVBlank), 0);
    // At the next refresh, Windows puts the window together. The one after that shows it.
    return static_cast<int64_t>(timing.qpcVBlank) + (passed / period + 2) * period;
}

int ColorNumber(const Part& part, const StageSettings& settings) noexcept
{
    return settings.coloring == NoteColoring::ByHand ? part.hand : part.voice;
}

StageColors ReadContrastColors()
{
    using winrt::Windows::UI::ViewManagement::UIElementType;
    const winrt::Windows::UI::ViewManagement::UISettings settings;
    const auto read = [&settings](UIElementType element) {
        const auto color = settings.UIElementColor(element);
        return slipway::ColorValue{color.A, color.R, color.G, color.B};
    };
    const slipway::ColorValue background = read(UIElementType::Window);
    const slipway::ColorValue text = read(UIElementType::WindowText);
    const slipway::ColorValue highlight = read(UIElementType::Highlight);
    const bool isDark =
        slipway::Contrast(background, {255, 255, 255, 255}) > slipway::Contrast(background, {255, 0, 0, 0});
    return {.notes = NotePalette{highlight, isDark},
            .whiteKey = isDark ? text : background,
            .blackKey = isDark ? background : text,
            .keyText = isDark ? background : text,
            .line = text,
            .accent = highlight,
            .background = background};
}

StageColors ReadColors(const slipway::ThemeService& themes, bool isDark)
{
    if (winrt::Windows::UI::ViewManagement::AccessibilitySettings{}.HighContrast())
    {
        return ReadContrastColors();
    }
    const slipway::ColorPalette& colors = isDark ? themes.Style().dark : themes.Style().light;
    const slipway::ColorValue text = slipway::Blend(colors.textPrimary, colors.windowBackground);
    // White keys are the lighter ones in both cases.
    const slipway::ColorValue light = isDark ? text : slipway::Blend(colors.surface, colors.windowBackground);
    const slipway::ColorValue dark = isDark ? colors.windowBackground : text;
    return {.notes = NotePalette{colors.accent, isDark},
            .whiteKey = light,
            .blackKey = dark,
            .keyText = dark,
            .line = colors.track,
            .accent = colors.accent,
            .background = slipway::Blend(colors.surface, colors.windowBackground)};
}

} // namespace

StageView::StageView(PlaybackViewModel& playback, const UserSettings& settings,
                     const slipway::ThemeService& themes, std::function<void(int64_t)> timeShown,
                     slipway::ErrorReporter& errors)
    : m_playback{playback}, m_settings{settings}, m_themes{themes}, m_timeShown{std::move(timeShown)},
      m_errors{errors}, m_surface{[this](IDXGISwapChain1* pictures) {
          winrt::check_hresult(m_panel.as<ISwapChainPanelNative>()->SetSwapChain(pictures));
      }}
{
    THROW_LAST_ERROR_IF_NULL(m_wait);
    m_element.Children().Append(m_panel);
    m_panel.Loaded([this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            m_rootChanged =
                m_panel.XamlRoot().Changed(winrt::auto_revoke, [this](auto&&, auto&&) { Refresh(); });
        });
    });
    m_panel.SizeChanged([this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { Resize(); }); });
    m_panel.CompositionScaleChanged(
        [this](auto&&, auto&&) { m_errors.Guard(ErrorContext, [&] { Resize(); }); });
    m_panel.PointerWheelChanged([this](auto&&, Input::PointerRoutedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            Roll(args.GetCurrentPoint(m_panel).Properties().MouseWheelDelta());
            args.Handled(true);
        });
    });
}

FrameworkElement StageView::Element() const
{
    return m_element;
}

void StageView::Refresh()
{
    const HANDLE isReady = m_surface.IsReady();
    if (m_isWaiting || !isReady)
    {
        return;
    }
    m_isWaiting = true;
    SetThreadpoolWait(m_wait.get(), isReady, nullptr);
}

void CALLBACK StageView::AfterWait(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) noexcept
{
    const auto view = static_cast<StageView*>(context);
    slipway::PostToUiThread(view->m_dispatcher, [view, life = std::weak_ptr<bool>{view->m_life}] {
        // The view ends on this same thread.
        if (life.lock())
        {
            view->m_errors.Guard(ErrorContext, [&] { view->DrawFrame(); });
        }
    });
}

void StageView::Paint(bool isDark)
{
    m_colors = ReadColors(m_themes, isDark);
    Refresh();
}

winrt::Windows::UI::Color StageView::ColorOf(const Part& part) const
{
    const slipway::ColorValue color =
        m_colors.value().notes.Of(ColorNumber(part, m_settings.Current().stage)).onWhiteKey;
    return {color.alpha, color.red, color.green, color.blue};
}

void StageView::Resize()
{
    m_surface.Resize(static_cast<float>(m_panel.ActualWidth()), static_cast<float>(m_panel.ActualHeight()),
                     m_panel.CompositionScaleX());
    Refresh();
}

void StageView::DrawFrame()
{
    m_isWaiting = false;
    const StageSettings& settings = m_settings.Current().stage;
    // What is heard when the picture appears has left the computer earlier, if the sound takes longer.
    const auto delay =
        static_cast<int64_t>(settings.soundDelay / 1000 * static_cast<double>(CounterFrequency()));
    const int64_t counter = NextPictureCounter() - delay;
    const bool isMoving = m_playback.IsMoving(counter);
    const int64_t time = m_playback.TimeAt(counter);
    if (m_colors)
    {
        m_surface.Draw(m_colors->background, [&] {
            if (m_instead)
            {
                m_instead(m_surface, *m_colors, time);
                return;
            }
            DrawFallingNotes(time);
        });
    }
    m_timeShown(time);
    const XamlRoot root = m_panel.XamlRoot();
    // Nobody sees a minimized window. Its return is a change of the root.
    if (isMoving && root && root.IsHostVisible())
    {
        Refresh();
    }
}

void StageView::DrawFallingNotes(int64_t time)
{
    const StageSettings& settings = m_settings.Current().stage;
    Scene scene{.time = time};
    if (const OpenSong* song = m_playback.Active())
    {
        scene.song = &song->score->Piece();
        scene.unseen = song->switches.Unseen();
        scene.colorsHands = settings.coloring == NoteColoring::ByHand;
        scene.keys = song->keys;
        if (settings.showsAllKeys)
        {
            scene.keys = {std::min(scene.keys.lowest, LowestPianoKey),
                          std::max(scene.keys.highest, HighestPianoKey)};
        }
        scene.fallSpeed = settings.fallSpeed;
        scene.glows = settings.glows && m_windows.AnimationsEnabled();
        scene.namesKeys = settings.namesKeys;
        scene.namesNotes = settings.namesNotes;
        scene.naming = settings.Naming();
    }
    m_renderer.Draw(scene, *m_colors);
}

void StageView::ShowInstead(DrawPicture draw, UIElement const& element)
{
    m_element.Children().Clear();
    m_element.Children().Append(m_panel);
    if (element)
    {
        m_element.Children().Append(element);
    }
    m_instead = std::move(draw);
    Refresh();
}

void StageView::Roll(int wheelDelta)
{
    // Up goes on in the song, because the notes come from there.
    constexpr double SecondsPerNotch = 1;
    m_playback.JumpBySeconds(SecondsPerNotch * wheelDelta / WHEEL_DELTA);
}

} // namespace calloo
