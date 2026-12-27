#pragma once

#include <optional>

#include "Display/RollLayout.h"
#include "Rendering/NoteRenderer.h"

namespace calloo
{

// Everything that one picture of the editor shows.
struct RollScene
{
    const Song& song;
    const RollLayout& layout;
    PartSet unseen;
    bool colorsHands{};
    int64_t playedTick{};
    int64_t lineDistance{};
    // Sorted.
    const std::vector<Note>& selection;
    // Where the selected notes would be if the user let go of them now. Empty if nobody moves them.
    const std::vector<Note>& moved;
    // What the mouse has drawn.
    std::optional<RollLayout::Area> frame;
    std::optional<std::pair<int64_t, int64_t>> loop;
    std::optional<KeyRange> markedKeys;
    NoteNaming naming{};
};

// Draws the editor on the same surface as the falling notes, and in the same colors.
class PianoRollRenderer
{
public:
    // While the surface draws.
    void Draw(DrawingSurface& surface, const RollScene& scene, const StageColors& colors) const;

private:
    static void DrawLanes(DrawingSurface& surface, const RollScene& scene, const StageColors& colors);
    static void DrawLines(DrawingSurface& surface, const RollScene& scene, const StageColors& colors);
    static void DrawNotes(DrawingSurface& surface, const RollScene& scene, const StageColors& colors);
    static void DrawRuler(DrawingSurface& surface, const RollScene& scene, const StageColors& colors);
    static void DrawKeys(DrawingSurface& surface, const RollScene& scene, const StageColors& colors);
};

} // namespace calloo
