#include "pch.h"
#include "Rendering/NoteRenderer.h"

#include "Editing/NoteActions.h"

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
// Shorter notes would hardly be visible.
constexpr float LeastNoteHeight = 5;
constexpr float SignRadius = 10;
constexpr float SignDistance = 8;
constexpr float SignLineWidth = 2.4f;

} // namespace

NoteRenderer::NoteRenderer(DrawingSurface& surface) : m_surface{surface} {}

float NoteRenderer::KeysTop(const KeyLayout& layout, float height) noexcept
{
    // The keys keep the proportions of a piano, unless the window is too low for that.
    return height - std::min(layout.WhiteWidth() * 5.5f, height * 0.28f);
}

void NoteRenderer::Draw(const Scene& scene, const StageColors& colors)
{
    if (m_generation != m_surface.Generation())
    {
        m_generation = m_surface.Generation();
        m_glows.clear();
    }
    const KeyLayout layout{scene.keys, m_surface.Width()};
    const float keysTop = KeysTop(layout, m_surface.Height());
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
    DrawSigns(scene, layout, keysTop, colors);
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
    const auto colorOf = [&](int key, slipway::ColorValue silent) {
        if (m_sounding[key])
        {
            return m_sounding[key]->color;
        }
        return scene.held[key] ? colors.accent : silent;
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
        const slipway::ColorValue color = colorOf(key, colors.whiteKey);
        m_surface.Fill(area, KeyRadius, color);
        m_surface.Write(TextOf(scene, key, usesFlats),
                        {place.left, keysTop, place.left + place.width, m_surface.Height() - KeyRadius},
                        m_sounding[key] || scene.held[key] ? TextOn(color) : colors.keyText);
    }
    for (int key = range.lowest; key <= range.highest; ++key)
    {
        if (IsBlackKey(key))
        {
            const KeyLayout::Place place = layout.Of(key);
            const D2D1_RECT_F area{place.left, keysTop, place.left + place.width,
                                   keysTop + (m_surface.Height() - keysTop) * KeyLayout::BlackKeyLength};
            const slipway::ColorValue color = colorOf(key, colors.blackKey);
            m_surface.Fill(area, KeyRadius, color);
            m_surface.Write(TextOf(scene, key, usesFlats),
                            {area.left, area.top, area.right, area.bottom - KeyRadius}, TextOn(color));
        }
    }
    m_surface.Fill({0, top, m_surface.Width(), keysTop}, 0, colors.accent);
}

void NoteRenderer::DrawSigns(const Scene& scene, const KeyLayout& layout, float bottom,
                             const StageColors& colors)
{
    using Line = std::pair<D2D1_POINT_2F, D2D1_POINT_2F>;
    // Around the center, in parts of the radius. By verdict: a check mark, an arrow up because the note was
    // still above, one down, a cross, and a dash.
    static const std::array<std::vector<Line>, 5> Signs{{
        {{{-0.45f, 0.05f}, {-0.1f, 0.4f}}, {{-0.1f, 0.4f}, {0.5f, -0.35f}}},
        {{{-0.45f, 0.2f}, {0, -0.3f}}, {{0, -0.3f}, {0.45f, 0.2f}}},
        {{{-0.45f, -0.2f}, {0, 0.3f}}, {{0, 0.3f}, {0.45f, -0.2f}}},
        {{{-0.38f, -0.38f}, {0.38f, 0.38f}}, {{-0.38f, 0.38f}, {0.38f, -0.38f}}},
        {{{-0.45f, 0}, {0.45f, 0}}},
    }};
    winrt::com_ptr<ID2D1SolidColorBrush> brush;
    for (const auto& [feedback, strength] : scene.signs)
    {
        if (feedback.key < layout.Range().lowest || feedback.key > layout.Range().highest)
        {
            continue;
        }
        const KeyLayout::Place place = layout.Of(feedback.key);
        const D2D1_POINT_2F center{place.left + place.width / 2, bottom - SignDistance - SignRadius};
        slipway::ColorValue plate = colors.feedback.Of(feedback.verdict);
        slipway::ColorValue sign = TextOn(plate);
        plate.alpha = static_cast<uint8_t>(255 * strength);
        sign.alpha = plate.alpha;
        m_surface.Fill(
            {center.x - SignRadius, center.y - SignRadius, center.x + SignRadius, center.y + SignRadius},
            SignRadius, plate);
        winrt::check_hresult(m_surface.Context().CreateSolidColorBrush(ToFloat(sign), brush.put()));
        for (const auto& [from, to] : Signs[static_cast<size_t>(feedback.verdict)])
        {
            m_surface.Context().DrawLine({center.x + from.x * SignRadius, center.y + from.y * SignRadius},
                                         {center.x + to.x * SignRadius, center.y + to.y * SignRadius},
                                         brush.get(), SignLineWidth);
        }
        brush = nullptr;
    }
}

std::wstring NoteRenderer::TextOf(const Scene& scene, int key, bool usesFlats)
{
    if (scene.keyTexts)
    {
        return (*scene.keyTexts)[key];
    }
    const std::wstring_view name = NameOf(key, usesFlats, scene.naming);
    if (key % KeysPerOctave == 0)
    {
        return std::format(L"{}{}", name, OctaveOf(key));
    }
    return scene.namesKeys ? std::wstring{name} : std::wstring{};
}

} // namespace calloo
