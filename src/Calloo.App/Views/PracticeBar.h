#pragma once

#include "Slipway/Controls/Dialog.h"
#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/Practicing.h"

namespace calloo
{

// The tools for practicing, above the transport bar.
class PracticeBar
{
public:
    PracticeBar(Practicing& practicing, UserSettings& settings, slipway::IconProvider& icons,
                slipway::ErrorReporter& errors);
    PracticeBar(const PracticeBar&) = delete;
    PracticeBar& operator=(const PracticeBar&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void ToggleWaiting();
    void Update() const;

private:
    using CreatePanel = winrt::Microsoft::UI::Xaml::UIElement (PracticeBar::*)();

    void AddTool(const wchar_t* name, slipway::IconName icon, CreatePanel create);
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateOptionsPanel();
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateSpotsPanel();

    Practicing& m_practicing;
    UserSettings& m_settings;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_bar;
    winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton m_waits;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_text{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Flyout m_openPanel{nullptr};
};

// How the last song went, and what to practice next.
void ShowPracticeOverview(winrt::Microsoft::UI::Xaml::FrameworkElement const& owner,
                          const Practicing::Totals& totals, Practicing& practicing,
                          slipway::DialogQueue& dialogs);

// How wide the time window is.
[[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateWindowSlider(UserSettings& settings,
                                                                       Practicing& practicing,
                                                                       slipway::ErrorReporter& errors);

} // namespace calloo
