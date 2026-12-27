#include "pch.h"
#include "Views/PianoRollView.h"

namespace calloo
{

using namespace winrt::Microsoft::UI::Xaml;
using winrt::Windows::Foundation::Point;
using winrt::Windows::System::VirtualKeyModifiers;

namespace
{

constexpr const wchar_t* ErrorContext = L"Editor";
constexpr uint8_t NewVelocity = 80;
// Per notch of the wheel.
constexpr double PixelsPerNotch = 120;
constexpr double KeysPerNotch = 3;
constexpr double ZoomPerNotch = 1.25;

bool Has(VirtualKeyModifiers keys, VirtualKeyModifiers key) noexcept
{
    return (keys & key) == key;
}

} // namespace

PianoRollView::PianoRollView(SongEditing& editing, PlaybackViewModel& playback, const UserSettings& settings,
                             std::function<void()> redraw, std::function<void()> selected,
                             slipway::ErrorReporter& errors)
    : m_editing{editing}, m_playback{playback}, m_settings{settings}, m_redraw{std::move(redraw)},
      m_selected{std::move(selected)}, m_errors{errors}
{
    // Without a background, the mouse would not find it.
    m_element.Background(Media::SolidColorBrush{winrt::Microsoft::UI::Colors::Transparent()});
    ConnectMouse();
}

FrameworkElement PianoRollView::Element() const
{
    return m_element;
}

void PianoRollView::ConnectMouse()
{
    m_element.PointerPressed([this](auto&&, PointerArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            const auto point = args.GetCurrentPoint(m_element);
            if (point.Properties().IsLeftButtonPressed() && m_element.CapturePointer(args.Pointer()))
            {
                Press(point.Position(), Has(args.KeyModifiers(), VirtualKeyModifiers::Control));
                m_redraw();
                args.Handled(true);
            }
        });
    });
    m_element.PointerMoved([this](auto&&, PointerArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            if (m_action != Action::None)
            {
                Drag(args.GetCurrentPoint(m_element).Position());
                m_redraw();
            }
        });
    });
    m_element.PointerReleased([this](auto&&, PointerArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            Release();
            m_element.ReleasePointerCapture(args.Pointer());
            m_redraw();
        });
    });
    m_element.PointerCaptureLost([this](auto&&, auto&&) {
        m_errors.Guard(ErrorContext, [&] {
            Cancel();
            m_redraw();
        });
    });
    m_element.DoubleTapped([this](auto&&, Input::DoubleTappedRoutedEventArgs const& args) {
        m_errors.Guard(ErrorContext, [&] { AddNote(args.GetPosition(m_element)); });
    });
    m_element.PointerWheelChanged([this](auto&&, PointerArgs const& args) {
        m_errors.Guard(ErrorContext, [&] {
            const auto point = args.GetCurrentPoint(m_element);
            Roll(point.Position(), point.Properties().MouseWheelDelta(), args.KeyModifiers());
            args.Handled(true);
            m_redraw();
        });
    });
}

RollLayout PianoRollView::Layout() const
{
    return {m_editing.Piece(), m_view, static_cast<float>(m_element.ActualWidth()),
            static_cast<float>(m_element.ActualHeight())};
}

void PianoRollView::Select(std::vector<Note> notes)
{
    m_editing.Select(std::move(notes));
    m_selected();
}

void PianoRollView::Press(Point place, bool addsToSelection)
{
    m_editing.EndTrying();
    const RollLayout layout = Layout();
    m_start = place;
    m_end = place;
    m_hasMoved = false;
    m_before = addsToSelection ? m_editing.Selection() : std::vector<Note>{};
    if (place.Y < RollLayout::RulerHeight)
    {
        m_action = Action::Jump;
        Drag(place);
        return;
    }
    if (place.X < RollLayout::KeysWidth)
    {
        m_action = Action::MarkKeys;
        Drag(place);
        return;
    }
    m_markedKeys.reset();
    if (m_brush)
    {
        m_action = Action::Paint;
        Drag(place);
        return;
    }
    const auto hit = layout.Find(place.X, place.Y, m_playback.Active()->switches.Unseen());
    if (!hit)
    {
        m_action = Action::Frame;
        Select(m_before);
        return;
    }
    std::vector<Note> selection = m_editing.Selection();
    const bool isSelected = std::ranges::binary_search(selection, hit->note);
    if (addsToSelection)
    {
        isSelected ? static_cast<void>(std::erase(selection, hit->note)) : selection.push_back(hit->note);
        Select(selection);
        return;
    }
    if (!isSelected)
    {
        Select({hit->note});
    }
    m_taken = hit->note;
    m_action = hit->grip == RollLayout::Grip::End ? Action::Lengthen : Action::Move;
}

int64_t PianoRollView::DraggedTicks(const RollLayout& layout, float x) const
{
    const auto ticks = static_cast<int64_t>(std::llround(layout.Ticks(static_cast<double>(x) - m_start.X)));
    if (!m_editing.Lines().isOn)
    {
        return ticks;
    }
    // The edge that was taken lands on a line, and the others keep their distance to it.
    const int64_t edge = m_action == Action::Lengthen ? m_taken.endTick : m_taken.startTick;
    const int64_t wanted = std::max<int64_t>(edge + ticks, 0);
    return NearestLine(m_editing.Piece().Meter(), wanted, m_editing.LineDistance()) - edge;
}

void PianoRollView::Drag(Point place)
{
    m_end = place;
    m_hasMoved |= std::abs(place.X - m_start.X) > GetSystemMetrics(SM_CXDRAG) ||
                  std::abs(place.Y - m_start.Y) > GetSystemMetrics(SM_CYDRAG);
    const RollLayout layout = Layout();
    const Song& song = m_editing.Piece();
    const PartSet unseen = m_playback.Active()->switches.Unseen();
    switch (m_action)
    {
    case Action::Jump:
        m_playback.JumpTo(song.Tempo().TimeAt(layout.TickAt(std::max(place.X, RollLayout::KeysWidth))));
        break;
    case Action::MarkKeys: {
        const auto [low, high] = std::minmax({layout.KeyAt(m_start.Y), layout.KeyAt(place.Y)});
        m_markedKeys = {static_cast<uint8_t>(low), static_cast<uint8_t>(high)};
        const auto [from, to] = m_editing.MarkedTicks();
        std::vector<Note> notes = NotesWithin(song, *m_markedKeys, from, to);
        std::erase_if(notes, [&](const Note& note) { return unseen[song.Parts().IndexOf(note)]; });
        Select(std::move(notes));
        break;
    }
    case Action::Frame:
        if (m_hasMoved)
        {
            const auto [left, right] = std::minmax({m_start.X, place.X});
            const auto [top, bottom] = std::minmax({m_start.Y, place.Y});
            std::vector<Note> notes = layout.FindAll({left, top, right, bottom}, unseen);
            std::ranges::copy_if(m_before, std::back_inserter(notes), [found = notes](const Note& note) {
                return std::ranges::find(found, note) == found.end();
            });
            Select(std::move(notes));
        }
        break;
    case Action::Move:
        if (m_hasMoved)
        {
            const int semitones = layout.KeyAt(place.Y) - layout.KeyAt(m_start.Y);
            m_moved = calloo::Move(m_editing.Selection(), DraggedTicks(layout, place.X), semitones).added;
        }
        break;
    case Action::Lengthen:
        if (m_hasMoved)
        {
            const int64_t shortest = m_editing.Lines().isOn ? m_editing.LineDistance() : 1;
            m_moved = calloo::Lengthen(m_editing.Selection(), DraggedTicks(layout, place.X), shortest).added;
        }
        break;
    case Action::Paint:
        if (const auto hit = layout.Find(place.X, place.Y, unseen);
            hit && std::ranges::find(m_painted, hit->note) == m_painted.end())
        {
            m_painted.push_back(hit->note);
            Select(m_painted);
        }
        break;
    case Action::None:
        break;
    }
}

void PianoRollView::Release()
{
    const Action action = std::exchange(m_action, Action::None);
    const std::vector<Note> moved = std::exchange(m_moved, {});
    const std::vector<Note> painted = WithoutDrums(std::exchange(m_painted, {}));
    if (action == Action::Paint && !painted.empty())
    {
        if (const auto track = m_editing.TrackOf(m_brush.value()))
        {
            m_editing.Apply(MoveToTrack(painted, *track));
        }
    }
    else if (!moved.empty() && moved != m_editing.Selection())
    {
        m_editing.Apply({.removed = m_editing.Selection(), .added = moved});
    }
    else if ((action == Action::Move || action == Action::Lengthen) && !m_hasMoved)
    {
        // Only now it is clear that one of several selected notes was meant.
        Select({m_taken});
    }
}

void PianoRollView::Cancel()
{
    m_action = Action::None;
    m_moved.clear();
    m_painted.clear();
}

void PianoRollView::AddNote(Point place)
{
    const RollLayout layout = Layout();
    const Song& song = m_editing.Piece();
    if (m_brush || place.X < RollLayout::KeysWidth || place.Y < RollLayout::RulerHeight ||
        layout.Find(place.X, place.Y, m_playback.Active()->switches.Unseen()))
    {
        return;
    }
    // The first part that has keys, or any track if there is no note yet.
    const std::vector<Part>& parts = song.Parts().All();
    const auto part = std::ranges::find_if_not(parts, &Part::IsDrums);
    if (part == parts.end() && song.Content().tracks.empty())
    {
        return;
    }
    const int64_t length = m_editing.LineDistance();
    const int64_t tick = layout.TickAt(place.X);
    const int64_t start = m_editing.Lines().isOn ? LineBefore(song.Meter(), tick, length) : tick;
    m_editing.Apply({.added = {{.startTick = start,
                                .endTick = start + length,
                                .key = static_cast<uint8_t>(layout.KeyAt(place.Y)),
                                .velocity = NewVelocity,
                                .channel = part == parts.end() ? uint8_t{} : part->channel,
                                .track = part == parts.end() ? uint16_t{} : part->track}}});
}

void PianoRollView::Roll(Point place, int wheelDelta, VirtualKeyModifiers keys)
{
    const RollLayout layout = Layout();
    const double notches = static_cast<double>(wheelDelta) / WHEEL_DELTA;
    if (Has(keys, VirtualKeyModifiers::Control))
    {
        m_view = layout.Zoomed(std::pow(ZoomPerNotch, notches), place.X);
    }
    else if (Has(keys, VirtualKeyModifiers::Shift))
    {
        m_view = layout.Moved(0, notches * KeysPerNotch);
    }
    else
    {
        // Up goes on in the song, as with the falling notes.
        m_view = layout.Moved(layout.Ticks(notches * PixelsPerNotch), 0);
    }
}

void PianoRollView::Follow(int64_t tick)
{
    const RollLayout layout = Layout();
    const float x = layout.XOf(tick);
    const auto width = static_cast<float>(m_element.ActualWidth());
    if (x < RollLayout::KeysWidth || x > width)
    {
        // Turns the page.
        m_view = layout.Moved(layout.Ticks(static_cast<double>(x) - RollLayout::KeysWidth), 0);
    }
}

void PianoRollView::Brush(std::optional<Hand> hand) noexcept
{
    m_brush = hand;
}

std::optional<KeyRange> PianoRollView::MarkedKeys() const noexcept
{
    return m_markedKeys;
}

void PianoRollView::Draw(DrawingSurface& surface, const StageColors& colors, int64_t time)
{
    if (!m_playback.Active() || m_element.ActualHeight() <= RollLayout::RulerHeight)
    {
        return;
    }
    const OpenSongRef& active = m_playback.ActiveRef();
    const Song& song = m_editing.Piece();
    const int64_t tick = song.Tempo().TickAt(time);
    if (m_shownSong.lock() != active)
    {
        m_shownSong = active;
        m_view = Layout().Around(active->keys);
        Follow(tick);
    }
    if (m_playback.IsPlaying() && m_action == Action::None)
    {
        Follow(tick);
    }
    const RollLayout layout = Layout();
    const auto marked = m_editing.MarkedTicks();
    RollScene scene{.song = song,
                    .layout = layout,
                    .unseen = active->switches.Unseen(),
                    .colorsHands = m_settings.Current().stage.coloring == NoteColoring::ByHand,
                    .playedTick = tick,
                    .lineDistance = m_editing.LineDistance(),
                    .selection = m_editing.Selection(),
                    .moved = m_moved,
                    .loop = active->isLooping ? std::optional{marked} : std::nullopt,
                    .markedKeys = m_markedKeys,
                    .naming = m_settings.Current().stage.Naming()};
    if (m_action == Action::Frame && m_hasMoved)
    {
        const auto [left, right] = std::minmax({m_start.X, m_end.X});
        const auto [top, bottom] = std::minmax({m_start.Y, m_end.Y});
        scene.frame = {left, top, right, bottom};
    }
    m_renderer.Draw(surface, scene, colors);
}

} // namespace calloo
