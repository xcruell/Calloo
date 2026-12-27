#pragma once

#include <optional>

#include "Midi/Song.h"
#include "Midi/SongShape.h"

namespace calloo
{

// Which part of a song the editor shows.
struct RollView
{
    static constexpr double LeastPixelsPerQuarter = 6;
    static constexpr double MostPixelsPerQuarter = 480;
    static constexpr double LeastKeyHeight = 6;
    static constexpr double MostKeyHeight = 32;

    double firstTick{};
    double pixelsPerQuarter{90};
    // The key at the upper edge, with the part of it that is still visible.
    double topKey{96};
    double keyHeight{14};
};

// Where everything lies in the editor: the time from left to right, the keys from bottom to top. The ruler
// above and the keys on the left keep their places.
class RollLayout
{
public:
    static constexpr float KeysWidth = 56;
    static constexpr float RulerHeight = 24;

    struct Area
    {
        float left;
        float top;
        float right;
        float bottom;
    };

    enum class Grip
    {
        Body,
        End,
    };

    struct Hit
    {
        Note note;
        Grip grip;
    };

    RollLayout(const Song& song, RollView view, float width, float height);

    [[nodiscard]] float XOf(int64_t tick) const noexcept;
    // Never before the start.
    [[nodiscard]] int64_t TickAt(float x) const noexcept;
    // How many ticks lie within so many pixels.
    [[nodiscard]] double Ticks(double pixels) const noexcept;
    // The upper edge of a key.
    [[nodiscard]] float YOf(int key) const noexcept;
    // Stays within 0 and 127.
    [[nodiscard]] int KeyAt(float y) const noexcept;
    [[nodiscard]] float KeyHeight() const noexcept;
    [[nodiscard]] Area AreaOf(const Note& note) const noexcept;
    // The note on top at this place, of those that are visible.
    [[nodiscard]] std::optional<Hit> Find(float x, float y, const PartSet& unseen) const;
    // All visible ones that touch the area.
    [[nodiscard]] std::vector<Note> FindAll(const Area& area, const PartSet& unseen) const;

    // The view after a wish of the user, within its limits: the song has a little space behind its end.
    [[nodiscard]] RollView Moved(double ticks, double keys) const noexcept;
    // What lies at x stays there.
    [[nodiscard]] RollView Zoomed(double factor, float x) const noexcept;
    // Shows the whole height of these keys if possible, and otherwise their middle.
    [[nodiscard]] RollView Around(KeyRange keys) const noexcept;

private:
    [[nodiscard]] RollView Limited(RollView view) const noexcept;

    const Song& m_song;
    RollView m_view;
    float m_width;
    float m_height;
    double m_quarter;
};

} // namespace calloo
