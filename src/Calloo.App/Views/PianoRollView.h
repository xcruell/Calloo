#pragma once

#include "Rendering/PianoRollRenderer.h"
#include "ViewModels/SongEditing.h"

namespace calloo
{

// The editor: what the mouse does with the notes. The picture appears on the surface of the StageView, on top
// of which its element lies.
class PianoRollView
{
public:
    // redraw is called whenever the picture is another one, and selected when the selection is.
    PianoRollView(SongEditing& editing, PlaybackViewModel& playback, const UserSettings& settings,
                  std::function<void()> redraw, std::function<void()> selected,
                  slipway::ErrorReporter& errors);
    PianoRollView(const PianoRollView&) = delete;
    PianoRollView& operator=(const PianoRollView&) = delete;

    [[nodiscard]] winrt::Microsoft::UI::Xaml::FrameworkElement Element() const;
    void Draw(DrawingSurface& surface, const StageColors& colors, int64_t time);
    // Notes that the mouse touches go to this hand, until it is empty.
    void Brush(std::optional<Hand> hand) noexcept;
    // Chosen on the keys at the left. Empty if nothing else was chosen since.
    [[nodiscard]] std::optional<KeyRange> MarkedKeys() const noexcept;

private:
    using PointerArgs = winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs;

    enum class Action
    {
        None,
        Jump,
        MarkKeys,
        Frame,
        Move,
        Lengthen,
        Paint,
    };

    void ConnectMouse();
    [[nodiscard]] RollLayout Layout() const;
    void Press(winrt::Windows::Foundation::Point place, bool addsToSelection);
    void Drag(winrt::Windows::Foundation::Point place);
    void Release();
    void Cancel();
    void AddNote(winrt::Windows::Foundation::Point place);
    void Roll(winrt::Windows::Foundation::Point place, int wheelDelta,
              winrt::Windows::System::VirtualKeyModifiers keys);
    void Follow(int64_t tick);
    [[nodiscard]] int64_t DraggedTicks(const RollLayout& layout, float x) const;
    void Select(std::vector<Note> notes);

    SongEditing& m_editing;
    PlaybackViewModel& m_playback;
    const UserSettings& m_settings;
    std::function<void()> m_redraw;
    std::function<void()> m_selected;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Xaml::Controls::Grid m_element;
    PianoRollRenderer m_renderer;
    RollView m_view;
    // Whose keys the view was moved to.
    std::weak_ptr<const OpenSong> m_shownSong;

    Action m_action{};
    winrt::Windows::Foundation::Point m_start{};
    winrt::Windows::Foundation::Point m_end{};
    // A click is never quite still.
    bool m_hasMoved{};
    // The note that was taken, and what was selected before.
    Note m_taken;
    std::vector<Note> m_before;
    std::vector<Note> m_moved;
    std::vector<Note> m_painted;
    std::optional<KeyRange> m_markedKeys;
    std::optional<Hand> m_brush;
};

} // namespace calloo
