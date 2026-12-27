#include "Display/RollLayout.h"

#include <algorithm>
#include <cmath>

namespace calloo
{

namespace
{

constexpr int KeyCount = 128;
// Short notes stay visible and can still be taken.
constexpr float LeastNoteWidth = 4;
constexpr float EndWidth = 7;

// As the header says it for files whose ticks belong to seconds: the meter still has measures.
double QuarterOf(const Song& song)
{
    const auto [beats, length] = song.Meter().SizeAt(0);
    return std::max(static_cast<double>(length) / std::max(beats, 1), 1.0);
}

} // namespace

RollLayout::RollLayout(const Song& song, RollView view, float width, float height)
    : m_song{song}, m_view{view}, m_width{width}, m_height{height}, m_quarter{QuarterOf(song)}
{
}

float RollLayout::XOf(int64_t tick) const noexcept
{
    return KeysWidth + static_cast<float>((static_cast<double>(tick) - m_view.firstTick) / Ticks(1));
}

int64_t RollLayout::TickAt(float x) const noexcept
{
    return std::max<int64_t>(std::llround(m_view.firstTick + Ticks(static_cast<double>(x) - KeysWidth)), 0);
}

double RollLayout::Ticks(double pixels) const noexcept
{
    return pixels * m_quarter / m_view.pixelsPerQuarter;
}

float RollLayout::YOf(int key) const noexcept
{
    return RulerHeight + static_cast<float>((m_view.topKey - key) * m_view.keyHeight);
}

int RollLayout::KeyAt(float y) const noexcept
{
    const double key = std::ceil(m_view.topKey - (static_cast<double>(y) - RulerHeight) / m_view.keyHeight);
    return std::clamp(static_cast<int>(key), 0, KeyCount - 1);
}

float RollLayout::KeyHeight() const noexcept
{
    return static_cast<float>(m_view.keyHeight);
}

RollLayout::Area RollLayout::AreaOf(const Note& note) const noexcept
{
    const float left = XOf(note.startTick);
    const float top = YOf(note.key);
    return {left, top, std::max(XOf(note.endTick), left + LeastNoteWidth), top + KeyHeight()};
}

std::vector<Note> RollLayout::FindAll(const Area& area, const PartSet& unseen) const
{
    std::vector<Note> found;
    // A short note is drawn longer than it is.
    const int64_t from = TickAt(area.left - LeastNoteWidth);
    m_song.Index().Visit(from, TickAt(area.right) + 1, [&](const Note& note) {
        const Area place = AreaOf(note);
        if (!unseen[m_song.Parts().IndexOf(note)] && place.left <= area.right && place.right > area.left &&
            place.top <= area.bottom && place.bottom > area.top)
        {
            found.push_back(note);
        }
    });
    return found;
}

std::optional<RollLayout::Hit> RollLayout::Find(float x, float y, const PartSet& unseen) const
{
    const std::vector<Note> notes = FindAll({x, y, x, y}, unseen);
    if (notes.empty())
    {
        return std::nullopt;
    }
    const Area place = AreaOf(notes.back());
    // The rest of a short note still moves it.
    const float grip = std::min(EndWidth, (place.right - place.left) / 3);
    return Hit{notes.back(), x > place.right - grip ? Grip::End : Grip::Body};
}

RollView RollLayout::Moved(double ticks, double keys) const noexcept
{
    RollView view = m_view;
    view.firstTick += ticks;
    view.topKey += keys;
    return Limited(view);
}

RollView RollLayout::Zoomed(double factor, float x) const noexcept
{
    RollView view = m_view;
    view.pixelsPerQuarter = std::clamp(view.pixelsPerQuarter * factor, RollView::LeastPixelsPerQuarter,
                                       RollView::MostPixelsPerQuarter);
    const double pixels = static_cast<double>(x) - KeysWidth;
    view.firstTick += pixels * m_quarter * (1 / m_view.pixelsPerQuarter - 1 / view.pixelsPerQuarter);
    return Limited(view);
}

RollView RollLayout::Around(KeyRange keys) const noexcept
{
    RollView view = m_view;
    const double visible = (m_height - RulerHeight) / view.keyHeight;
    view.topKey = (keys.lowest + keys.highest) / 2.0 + visible / 2;
    return Limited(view);
}

RollView RollLayout::Limited(RollView view) const noexcept
{
    const double width = std::max(static_cast<double>(m_width) - KeysWidth, 0.0);
    const double shown = width * m_quarter / view.pixelsPerQuarter;
    // Half of the window stays empty at the end, so that notes can be added there.
    view.firstTick =
        std::clamp(view.firstTick, 0.0, std::max(static_cast<double>(m_song.EndTick()) - shown / 2, 0.0));
    const double keys = (m_height - RulerHeight) / view.keyHeight;
    view.topKey = std::clamp(view.topKey, std::min(keys, static_cast<double>(KeyCount)) - 1, KeyCount - 1.0);
    return view;
}

} // namespace calloo
