#pragma once

#include <map>
#include <optional>

#include "Display/KeyLayout.h"
#include "Display/NoteNames.h"
#include "Display/NotePalette.h"
#include "Midi/Song.h"
#include "Rendering/DrawingSurface.h"

namespace calloo
{

struct StageColors
{
    NotePalette notes;
    slipway::ColorValue whiteKey;
    slipway::ColorValue blackKey;
    slipway::ColorValue keyText;
    slipway::ColorValue line;
    slipway::ColorValue accent;
    // Opaque, because WinUI shows black behind a SwapChainPanel.
    slipway::ColorValue background;
};

// Everything that one picture shows.
struct Scene
{
    const Song* song{};
    PartSet unseen;
    bool colorsHands{};
    KeyRange keys;
    // The moment that reaches the keys, in the unit of the TempoMap.
    int64_t time{};
    // In relation to the usual one.
    double fallSpeed{1};
    // The keys light up when they are struck.
    bool glows{};
    // Otherwise only each C has its name.
    bool namesKeys{};
    bool namesNotes{};
    NoteNaming naming{};
};

// Draws the falling notes and the keys of the piano. Asks no clock: it draws the time that it gets.
class NoteRenderer
{
public:
    explicit NoteRenderer(DrawingSurface& surface);

    // While the surface draws.
    void Draw(const Scene& scene, const StageColors& colors);

private:
    void DrawLines(const KeyLayout& layout, float bottom, const StageColors& colors);
    void DrawNotes(const Scene& scene, const KeyLayout& layout, float bottom, const StageColors& colors);
    void DrawGlow(const KeyLayout& layout, float bottom);
    void DrawKeys(const Scene& scene, const KeyLayout& layout, float top, const StageColors& colors);

    DrawingSurface& m_surface;
    struct SoundingKey
    {
        slipway::ColorValue color;
        // Since it was struck, in the time of the song.
        double seconds;
    };
    std::array<std::optional<SoundingKey>, 128> m_sounding;
    // By their color, for this generation of the surface.
    int m_generation{};
    std::map<uint32_t, winrt::com_ptr<ID2D1RadialGradientBrush>> m_glows;
};

} // namespace calloo
