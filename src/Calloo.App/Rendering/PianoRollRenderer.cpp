#include "pch.h"
#include "Rendering/PianoRollRenderer.h"

#include "Editing/NoteActions.h"

namespace calloo
{

namespace
{

constexpr float NoteRadius = 3;
constexpr float SelectionWidth = 2;
// Lines that are closer would only be a gray area.
constexpr float LeastLineGap = 7;
constexpr float MeasureTextWidth = 34;
// Compared to the size of the letters.
constexpr float TextLineHeight = 1.33f;
// Compared to a white key.
constexpr float BlackKeyLength = 0.5f;

slipway::ColorValue Faded(slipway::ColorValue color, double share) noexcept
{
    color.alpha = static_cast<uint8_t>(color.alpha * share);
    return color;
}

D2D1_RECT_F ToRect(const RollLayout::Area& area) noexcept
{
    return {area.left, area.top, area.right, area.bottom};
}

} // namespace

void PianoRollRenderer::Draw(DrawingSurface& surface, const RollScene& scene, const StageColors& colors) const
{
    DrawLanes(surface, scene, colors);
    surface.Context().PushAxisAlignedClip(
        D2D1_RECT_F{RollLayout::KeysWidth, RollLayout::RulerHeight, surface.Width(), surface.Height()},
        D2D1_ANTIALIAS_MODE_ALIASED);
    DrawLines(surface, scene, colors);
    DrawNotes(surface, scene, colors);
    if (scene.frame)
    {
        surface.Fill(ToRect(*scene.frame), 0, Faded(colors.accent, 0.2));
        surface.Outline(ToRect(*scene.frame), 0, 1, colors.accent);
    }
    surface.Context().PopAxisAlignedClip();
    DrawKeys(surface, scene, colors);
    DrawRuler(surface, scene, colors);
}

void PianoRollRenderer::DrawLanes(DrawingSurface& surface, const RollScene& scene, const StageColors& colors)
{
    const RollLayout& layout = scene.layout;
    for (int key = layout.KeyAt(surface.Height()); key <= layout.KeyAt(RollLayout::RulerHeight); ++key)
    {
        const D2D1_RECT_F lane{RollLayout::KeysWidth, layout.YOf(key), surface.Width(),
                               layout.YOf(key) + layout.KeyHeight()};
        if (IsBlackKey(key))
        {
            surface.Fill(lane, 0, Faded(colors.line, 0.35));
        }
        if (scene.markedKeys && key >= scene.markedKeys->lowest && key <= scene.markedKeys->highest)
        {
            surface.Fill(lane, 0, Faded(colors.accent, 0.12));
        }
        if (key % KeysPerOctave == 0)
        {
            const float bottom = surface.ToPixel(lane.bottom);
            surface.Fill({lane.left, bottom - 1, lane.right, bottom}, 0, Faded(colors.line, 0.8));
        }
    }
}

void PianoRollRenderer::DrawLines(DrawingSurface& surface, const RollScene& scene, const StageColors& colors)
{
    const RollLayout& layout = scene.layout;
    const MeterMap& meter = scene.song.Meter();
    if (scene.loop)
    {
        surface.Fill({layout.XOf(scene.loop->first), 0, layout.XOf(scene.loop->second), surface.Height()}, 0,
                     Faded(colors.accent, 0.1));
    }
    const int64_t last = layout.TickAt(surface.Width());
    const bool showsLines = static_cast<double>(scene.lineDistance) / layout.Ticks(1) >= LeastLineGap;
    for (int64_t measure = meter.MeasureAt(layout.TickAt(RollLayout::KeysWidth));; ++measure)
    {
        const int64_t start = meter.StartOf(measure);
        if (start > last)
        {
            break;
        }
        const int64_t end = meter.StartOf(measure + 1);
        const auto draw = [&](int64_t tick, double strength) {
            const float x = surface.ToPixel(layout.XOf(tick));
            surface.Fill({x, 0, x + 1, surface.Height()}, 0, Faded(colors.line, strength));
        };
        for (int64_t tick = start + scene.lineDistance; showsLines && tick < std::min(end, last);
             tick += scene.lineDistance)
        {
            draw(tick, 0.4);
        }
        draw(start, 1);
    }
}

void PianoRollRenderer::DrawNotes(DrawingSurface& surface, const RollScene& scene, const StageColors& colors)
{
    const RollLayout& layout = scene.layout;
    const slipway::ColorValue mark = TextOn(colors.background);
    const auto draw = [&](const Note& note, bool isSelected, double strength) {
        const Part& part = scene.song.Parts().All()[scene.song.Parts().IndexOf(note)];
        const int number = scene.colorsHands ? part.hand : part.voice;
        // Drums belong to no hand.
        slipway::ColorValue color = Faded(mark, 0.45);
        if (number != Part::NoColor)
        {
            const NoteColors& tones = colors.notes.Of(number);
            color = IsBlackKey(note.key) ? tones.onBlackKey : tones.onWhiteKey;
        }
        D2D1_RECT_F area = ToRect(layout.AreaOf(note));
        area.top += 1;
        area.right -= 1;
        surface.Fill(area, NoteRadius, Faded(color, strength));
        if (isSelected)
        {
            surface.Outline(area, NoteRadius, SelectionWidth, mark);
        }
    };
    const std::vector<Note> visible = layout.FindAll(
        {RollLayout::KeysWidth, RollLayout::RulerHeight, surface.Width(), surface.Height()}, scene.unseen);
    for (const Note& note : visible)
    {
        const bool isSelected = std::ranges::binary_search(scene.selection, note);
        draw(note, isSelected && scene.moved.empty(), isSelected && !scene.moved.empty() ? 0.3 : 1);
    }
    for (const Note& note : scene.moved)
    {
        draw(note, true, 1);
    }
    const float x = surface.ToPixel(layout.XOf(scene.playedTick));
    surface.Fill({x, 0, x + 2, surface.Height()}, 0, colors.accent);
}

void PianoRollRenderer::DrawRuler(DrawingSurface& surface, const RollScene& scene, const StageColors& colors)
{
    const RollLayout& layout = scene.layout;
    const MeterMap& meter = scene.song.Meter();
    surface.Fill({0, 0, surface.Width(), RollLayout::RulerHeight}, 0, colors.background);
    const slipway::ColorValue text = TextOn(colors.background);
    float free = RollLayout::KeysWidth;
    const int64_t last = layout.TickAt(surface.Width());
    for (int64_t measure = meter.MeasureAt(layout.TickAt(RollLayout::KeysWidth));
         meter.StartOf(measure) <= last; ++measure)
    {
        const float x = surface.ToPixel(layout.XOf(meter.StartOf(measure)));
        if (x < free)
        {
            continue;
        }
        surface.Fill({x, RollLayout::RulerHeight - 6, x + 1, RollLayout::RulerHeight}, 0, text);
        surface.Write(std::to_wstring(measure + 1), {x, 0, x + MeasureTextWidth, RollLayout::RulerHeight - 5},
                      text);
        free = x + MeasureTextWidth;
    }
    surface.Fill({0, RollLayout::RulerHeight - 1, surface.Width(), RollLayout::RulerHeight}, 0, colors.line);
}

void PianoRollRenderer::DrawKeys(DrawingSurface& surface, const RollScene& scene, const StageColors& colors)
{
    const RollLayout& layout = scene.layout;
    const bool usesFlats = scene.song.Signatures().UsesFlats(scene.playedTick);
    const bool hasRoom = layout.KeyHeight() > DrawingSurface::TextSize * 1.2f;
    const float right = RollLayout::KeysWidth - 1;
    const float blackEnd = surface.ToPixel(right * BlackKeyLength);
    // The white keys are one area, and lines separate them.
    surface.Fill({0, RollLayout::RulerHeight, right, surface.Height()}, 0, colors.whiteKey);
    for (int key = layout.KeyAt(surface.Height()); key <= layout.KeyAt(RollLayout::RulerHeight); ++key)
    {
        const float top = surface.ToPixel(layout.YOf(key));
        const float bottom = surface.ToPixel(layout.YOf(key) + layout.KeyHeight());
        const bool isBlack = IsBlackKey(key);
        if (isBlack)
        {
            // Beside a black key, the white ones reach up to its middle.
            const float middle = surface.ToPixel((top + bottom) / 2);
            surface.Fill({blackEnd, middle, right, middle + 1}, 0, colors.blackKey);
            surface.Fill({0, top, blackEnd, bottom}, 0, colors.blackKey);
        }
        else if (!IsBlackKey(key - 1))
        {
            surface.Fill({0, bottom - 1, right, bottom}, 0, colors.blackKey);
        }
        const bool isC = key % KeysPerOctave == 0;
        if (hasRoom || isC)
        {
            const std::wstring_view name = NameOf(key, usesFlats, scene.naming);
            const std::wstring text = isC ? std::format(L"{}{}", name, OctaveOf(key)) : std::wstring{name};
            // In the middle of the whole key: a white one also reaches behind the black ones.
            const float half = layout.KeyHeight() / 2;
            const float above = !isBlack && IsBlackKey(key + 1) ? half : 0;
            const float below = !isBlack && IsBlackKey(key - 1) ? half : 0;
            const float middle = (top - above + bottom + below) / 2;
            surface.Write(text,
                          {isBlack ? 0 : blackEnd, top, isBlack ? blackEnd : right,
                           middle + DrawingSurface::TextSize * TextLineHeight / 2},
                          TextOn(isBlack ? colors.blackKey : colors.whiteKey));
        }
    }
}

} // namespace calloo
