#include "pch.h"
#include "Rendering/NoteRenderer.h"

namespace calloo
{

namespace
{

// How many device independent pixels the notes fall in a second.
constexpr double FallSpeed = 220;
constexpr float GlowHeight = 90;
// In relation to the key.
constexpr float GlowWidth = 1.8f;
// A held key keeps some of the light. The rest fades so quickly that a repeated note flashes again.
constexpr float HeldGlow = 0.18f;
constexpr float StruckGlow = 0.5f;
constexpr double GlowSeconds = 0.22;
constexpr float NoteRadius = 4;
constexpr float KeyRadius = 3;
constexpr float KeyGap = 1;
constexpr float HitLineHeight = 2;
constexpr float BlackKeyLength = 0.62f;
// Shorter notes would hardly be visible.
constexpr float LeastNoteHeight = 5;

// The keys keep the proportions of a piano, unless the window is too low for that.
float KeyLength(const KeyLayout& layout, float height) noexcept
{
    return std::min(layout.WhiteWidth() * 5.5f, height * 0.28f);
}

} // namespace

NoteRenderer::NoteRenderer(DrawingSurface& surface) : m_surface{surface} {}

void NoteRenderer::Draw(const Scene& scene, const StageColors& colors)
{
    if (m_generation != m_surface.Generation())
    {
        m_generation = m_surface.Generation();
        m_glows.clear();
    }
    const KeyLayout layout{scene.keys, m_surface.Width()};
    const float keysTop = m_surface.Height() - KeyLength(layout, m_surface.Height());
    m_sounding.fill(std::nullopt);
    DrawLines(layout, keysTop, colors);
    if (scene.song)
    {
        DrawNotes(scene, layout, keysTop, colors);
    }
    if (scene.glows)
    {
        DrawGlow(layout, keysTop);
    }
    DrawKeys(scene, layout, keysTop, colors);
}

void NoteRenderer::DrawLines(const KeyLayout& layout, float bottom, const StageColors& colors)
{
    // Left of each C, so that the eye finds the key below a note.
    for (int key = layout.Range().lowest + 1; key <= layout.Range().highest; ++key)
    {
        if (key % 12 == 0)
        {
            const float left = m_surface.ToPixel(layout.Of(key).left);
            m_surface.Fill({left, 0, left + 1, bottom}, 0, colors.line);
        }
    }
}

void NoteRenderer::DrawNotes(const Scene& scene, const KeyLayout& layout, float bottom,
                             const StageColors& colors)
{
    const TempoMap& tempo = scene.song->Tempo();
    const double unitsPerPixel = static_cast<double>(tempo.UnitsPerSecond()) / (FallSpeed * scene.fallSpeed);
    const auto heightAt = [&](int64_t tick) {
        return bottom -
               static_cast<float>(static_cast<double>(tempo.TimeAt(tick) - scene.time) / unitsPerPixel);
    };
    const int64_t firstTick = tempo.TickAt(scene.time);
    const int64_t lastTick = tempo.TickAt(scene.time + static_cast<int64_t>(bottom * unitsPerPixel)) + 1;
    m_surface.Context().PushAxisAlignedClip(D2D1_RECT_F{0, 0, m_surface.Width(), bottom},
                                            D2D1_ANTIALIAS_MODE_ALIASED);
    // Black keys lie above white ones, and so do their notes.
    for (const bool isBlack : {false, true})
    {
        scene.song->Index().Visit(firstTick, lastTick, [&](const Note& note) {
            const uint16_t index = scene.song->Parts().IndexOf(note);
            const Part& part = scene.song->Parts().All()[index];
            if (IsBlackKey(note.key) != isBlack || part.voice == Part::NoColor || scene.unseen[index])
            {
                return;
            }
            const NoteColors& tones = colors.notes.Of(scene.colorsHands ? part.hand : part.voice);
            const slipway::ColorValue color = isBlack ? tones.onBlackKey : tones.onWhiteKey;
            const KeyLayout::Place place = layout.Of(note.key);
            const float start = heightAt(note.startTick);
            const float end = std::min(heightAt(note.endTick) + KeyGap, start - LeastNoteHeight);
            m_surface.Fill({place.left + KeyGap, end, place.left + place.width - KeyGap, start}, NoteRadius,
                           color);
            if (scene.namesNotes && start - end > DrawingSurface::TextSize * 1.4f)
            {
                m_surface.Write(
                    NameOf(note.key, scene.song->Signatures().UsesFlats(note.startTick), scene.naming),
                    {place.left, end, place.left + place.width, start - 1}, TextOn(color));
            }
            if (note.startTick <= firstTick && note.endTick > firstTick)
            {
                m_sounding[note.key] = {color, tempo.Seconds(scene.time - tempo.TimeAt(note.startTick))};
            }
        });
    }
    m_surface.Context().PopAxisAlignedClip();
}

void NoteRenderer::DrawGlow(const KeyLayout& layout, float bottom)
{
    for (int key = layout.Range().lowest; key <= layout.Range().highest; ++key)
    {
        const std::optional<SoundingKey>& sounding = m_sounding[key];
        if (!sounding)
        {
            continue;
        }
        const slipway::ColorValue color = sounding->color;
        winrt::com_ptr<ID2D1RadialGradientBrush>& glow =
            m_glows[static_cast<uint32_t>(color.red << 16 | color.green << 8 | color.blue)];
        if (!glow)
        {
            D2D1_COLOR_F outside = ToFloat(color);
            outside.a = 0;
            const std::array stops{D2D1_GRADIENT_STOP{0, ToFloat(color)}, D2D1_GRADIENT_STOP{1, outside}};
            winrt::com_ptr<ID2D1GradientStopCollection> collection;
            winrt::check_hresult(m_surface.Context().CreateGradientStopCollection(
                stops.data(), static_cast<UINT32>(stops.size()), collection.put()));
            winrt::check_hresult(
                m_surface.Context().CreateRadialGradientBrush({}, collection.get(), glow.put()));
        }
        const KeyLayout::Place place = layout.Of(key);
        const float center = place.left + place.width / 2;
        const float width = layout.WhiteWidth() * GlowWidth;
        glow->SetCenter({center, bottom});
        glow->SetRadiusX(width);
        glow->SetRadiusY(GlowHeight);
        glow->SetOpacity(HeldGlow +
                         StruckGlow * static_cast<float>(std::exp(-sounding->seconds / GlowSeconds)));
        m_surface.Context().FillRectangle({center - width, bottom - GlowHeight, center + width, bottom},
                                          glow.get());
    }
}

void NoteRenderer::DrawKeys(const Scene& scene, const KeyLayout& layout, float top, const StageColors& colors)
{
    const bool usesFlats =
        scene.song && scene.song->Signatures().UsesFlats(scene.song->Tempo().TickAt(scene.time));
    const auto colorOf = [this](int key, slipway::ColorValue silent) {
        return m_sounding[key] ? m_sounding[key]->color : silent;
    };
    const KeyRange range = layout.Range();
    const float keysTop = top + HitLineHeight;
    // What shows between the white keys.
    m_surface.Fill({0, keysTop, m_surface.Width(), m_surface.Height()}, 0, colors.blackKey);
    for (int key = range.lowest; key <= range.highest; ++key)
    {
        if (IsBlackKey(key))
        {
            continue;
        }
        const KeyLayout::Place place = layout.Of(key);
        const D2D1_RECT_F area{place.left + KeyGap / 2, keysTop, place.left + place.width - KeyGap / 2,
                               m_surface.Height()};
        m_surface.Fill(area, KeyRadius, colorOf(key, colors.whiteKey));
        if (const bool isC = key % 12 == 0; isC || scene.namesKeys)
        {
            const std::wstring_view name = NameOf(key, usesFlats, scene.naming);
            m_surface.Write(isC ? std::format(L"{}{}", name, OctaveOf(key)) : std::wstring{name},
                            {place.left, keysTop, place.left + place.width, m_surface.Height() - KeyRadius},
                            m_sounding[key] ? TextOn(m_sounding[key]->color) : colors.keyText);
        }
    }
    for (int key = range.lowest; key <= range.highest; ++key)
    {
        if (IsBlackKey(key))
        {
            const KeyLayout::Place place = layout.Of(key);
            const D2D1_RECT_F area{place.left, keysTop, place.left + place.width,
                                   keysTop + (m_surface.Height() - keysTop) * BlackKeyLength};
            const slipway::ColorValue color = colorOf(key, colors.blackKey);
            m_surface.Fill(area, KeyRadius, color);
            if (scene.namesKeys)
            {
                m_surface.Write(NameOf(key, usesFlats, scene.naming),
                                {area.left, area.top, area.right, area.bottom - KeyRadius}, TextOn(color));
            }
        }
    }
    m_surface.Fill({0, top, m_surface.Width(), keysTop}, 0, colors.accent);
}

} // namespace calloo
