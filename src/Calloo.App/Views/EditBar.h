#pragma once

#include "Slipway/Themes/IconProvider.h"
#include "ViewModels/SongEditing.h"

namespace calloo
{

// The tools of the editor, above the transport bar.
class EditBar
{
public:
    struct Actions
    {
        // The hand whose notes the mouse paints.
        std::function<void(std::optional<Hand>)> brush;
        // What was marked on the keys of the editor.
        std::function<std::optional<KeyRange>()> markedKeys;
        std::function<void()> redraw;
    };

    EditBar(SongEditing& editing, slipway::IconProvider& icons, slipway::ErrorReporter& errors,
            Actions actions);
    EditBar(const EditBar&) = delete;
    EditBar& operator=(const EditBar&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    [[nodiscard]] const winrt::Microsoft::UI::Xaml::Controls::Button& UndoButton() const noexcept;
    [[nodiscard]] const winrt::Microsoft::UI::Xaml::Controls::Button& RedoButton() const noexcept;
    // The user has struck a key.
    void Played(uint8_t key);
    // The selection or the song is another one.
    void Update();

private:
    using ToggleButton = winrt::Microsoft::UI::Xaml::Controls::Primitives::ToggleButton;
    using CreatePanel = winrt::Microsoft::UI::Xaml::UIElement (EditBar::*)();

    // What an action would do to the whole song.
    struct Proposal
    {
        ChangedSong changed;
        std::wstring summary;
    };

    void AddTool(const wchar_t* name, slipway::IconName icon, CreatePanel create);
    void AddBrush(const wchar_t* name, slipway::IconName icon, Hand hand);
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateGridPanel();
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateNotesPanel();
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateRangePanel();
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateHandsPanel();
    [[nodiscard]] winrt::Microsoft::UI::Xaml::UIElement CreateSimplifyPanel();
    // Selects everything, or all notes of one part.
    void AddPartChoice(winrt::Microsoft::UI::Xaml::Controls::StackPanel const& panel);
    // Shows what would happen, and lets the user hear and see it before it does. The result has to be called
    // after an option has changed.
    [[nodiscard]] std::function<void()> AddProposal(
        winrt::Microsoft::UI::Xaml::Controls::StackPanel const& panel, std::function<Proposal()> propose);
    [[nodiscard]] Proposal ProposeRange(KeyRange range) const;
    [[nodiscard]] Proposal ProposeHands() const;
    [[nodiscard]] Proposal ProposeSimplified(int strength) const;

    SongEditing& m_editing;
    slipway::IconProvider& m_icons;
    slipway::ErrorReporter& m_errors;
    Actions m_actions;
    winrt::Microsoft::UI::Xaml::Controls::StackPanel m_bar;
    winrt::Microsoft::UI::Xaml::Controls::Button m_undo;
    winrt::Microsoft::UI::Xaml::Controls::Button m_redo;
    std::vector<std::pair<ToggleButton, Hand>> m_brushes;
    winrt::Microsoft::UI::Xaml::Controls::TextBlock m_selection{nullptr};
    winrt::Microsoft::UI::Xaml::Controls::Flyout m_openPanel{nullptr};
    // The window may close while a panel is open.
    std::vector<winrt::Microsoft::UI::Xaml::Controls::Primitives::FlyoutBase::Closed_revoker> m_panelsClosed;
    // The lowest and the highest key that were struck since the panel waits for them.
    std::optional<KeyRange> m_struckKeys;
    bool m_isDetecting{};
    std::optional<KeyRange> m_detectedKeys;
    // The last choices, for the next time.
    int m_keyCount{61};
    int m_strength{2};
    // Not used yet.
    std::optional<uint8_t> m_velocity;
};

} // namespace calloo
