#pragma once

#include "Rendering/NoteRenderer.h"
#include "Slipway/Themes/ThemeService.h"
#include "ViewModels/PlaybackViewModel.h"

namespace calloo
{

// Shows the falling notes of the active song. Draws only while something moves.
class StageView
{
public:
    // timeShown runs after each picture, with the time that it shows.
    StageView(PlaybackViewModel& playback, const UserSettings& settings, const slipway::ThemeService& themes,
              std::function<void(int64_t)> timeShown, slipway::ErrorReporter& errors);
    StageView(const StageView&) = delete;
    StageView& operator=(const StageView&) = delete;

    // Draws the picture for a time, as Scene has it.
    using DrawPicture = std::function<void(DrawingSurface& surface, const StageColors& colors, int64_t time)>;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    // Another view of the same song draws instead of the falling notes, and its element gets the mouse. Until
    // both are empty.
    void ShowInstead(DrawPicture draw, winrt::Microsoft::UI::Xaml::UIElement const& element);
    // Draws as soon as the screen takes a picture, and goes on by itself while the music plays.
    void Refresh();
    void Paint(bool isDark);
    // Of the notes of a part, as they are drawn at the moment.
    [[nodiscard]] winrt::Windows::UI::Color ColorOf(const Part& part) const;

private:
    void Resize();
    void DrawFrame();
    void DrawFallingNotes(int64_t time);
    static void CALLBACK AfterWait(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) noexcept;
    void Roll(int wheelDelta);

    PlaybackViewModel& m_playback;
    const UserSettings& m_settings;
    const slipway::ThemeService& m_themes;
    std::function<void(int64_t)> m_timeShown;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_element;
    winrt::Microsoft::UI::Xaml::Controls::SwapChainPanel m_panel;
    std::optional<StageColors> m_colors;
    DrawingSurface m_surface;
    NoteRenderer m_renderer{m_surface};
    DrawPicture m_instead;
    winrt::Windows::UI::ViewManagement::UISettings m_windows;
    winrt::Microsoft::UI::Xaml::XamlRoot::Changed_revoker m_rootChanged;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher{
        winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()};
    std::shared_ptr<bool> m_life{std::make_shared<bool>()};
    bool m_isWaiting{};
    // Last, because it ends the waiting before anything else goes.
    wil::unique_threadpool_wait m_wait{CreateThreadpoolWait(&StageView::AfterWait, this, nullptr)};
};

} // namespace calloo
