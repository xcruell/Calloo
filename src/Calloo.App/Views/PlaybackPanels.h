#pragma once

#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/PlaybackViewModel.h"

namespace calloo
{

// The contents of the panels that open above the transport bar. Each one shows the state of the moment in
// which it is created. Only while a song is open.
class PlaybackPanels
{
public:
    // How the notes of a part are drawn.
    using ColorOf = std::function<winrt::Windows::UI::Color(const Part& part)>;

    PlaybackPanels(PlaybackViewModel& playback, UserSettings& settings, slipway::IconProvider& icons,
                   slipway::ErrorReporter& errors, ColorOf colorOf);

    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateSpeed() const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateLoop() const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateMetronome() const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateParts() const;

private:
    // Changes a setting and tells the music about it.
    [[nodiscard]] std::function<void()> Changing(std::function<void(Settings&)> change) const;
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreatePart(size_t index) const;
    // Turns a part on and off in one of the sets.
    [[nodiscard]] winrt::Microsoft::UI::Xaml::Controls::Control CreateSwitch(
        size_t index, const std::wstring& part, const wchar_t* name, slipway::IconName icon,
        PartSet PartSwitches::* set, bool isInverted) const;

    PlaybackViewModel& m_playback;
    UserSettings& m_settings;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    ColorOf m_colorOf;
};

// As the user sees it: its own name or its number.
[[nodiscard]] std::wstring NameOfPart(const PartList& parts, size_t index);

} // namespace calloo
