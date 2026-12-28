#pragma once

#include <bitset>
#include <map>
#include <optional>

#include "Display/FeedbackColors.h"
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
    FeedbackColors feedback;
    slipway::ColorValue whiteKey;
    slipway::ColorValue blackKey;
    slipway::ColorValue keyText;
    slipway::ColorValue line;
    slipway::ColorValue accent;
    // Opaque, because WinUI shows black behind a SwapChainPanel.
    slipway::ColorValue background;
};

struct ShownSign
{
    Feedback feedback;
    // From 1 when it is new to 0.
    float strength{};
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
    // What the user holds.
    std::bitset<128> held;
    std::vector<ShownSign> signs;
    // One text for every key, instead of the names. Null without them.
    const std::array<std::wstring, 128>* keyTexts{};
};

// Draws the falling notes and the keys of the piano. Asks no clock: it draws the time that it gets.
class NoteRenderer
{
public:
    explicit NoteRenderer(DrawingSurface& surface);

    // Where the keys begin, from the upper edge of a picture of this height.
    [[nodiscard]] static float KeysTop(const KeyLayout& layout, float height) noexcept;

    // While the surface draws.
    void Draw(const Scene& scene, const StageColors& colors);

private:
    void DrawLines(const KeyLayout& layout, float bottom, const StageColors& colors);
    void DrawNotes(const Scene& scene, const KeyLayout& layout, float bottom, const StageColors& colors);
    void DrawGlow(const KeyLayout& layout, float bottom);
    void DrawKeys(const Scene& scene, const KeyLayout& layout, float top, const StageColors& colors);
    // How well the user has struck the keys, right above them.
    void DrawSigns(const Scene& scene, const KeyLayout& layout, float bottom, const StageColors& colors);
    // The name of a key, or what is written on the computer key that plays it.
    [[nodiscard]] static std::wstring TextOf(const Scene& scene, int key, bool usesFlats);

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
