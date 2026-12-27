#include "Display/NotePalette.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace calloo
{

namespace
{

using slipway::ColorValue;

float ToLinear(uint8_t value) noexcept
{
    const float share = value / 255.0f;
    return share <= 0.04045f ? share / 12.92f : std::pow((share + 0.055f) / 1.055f, 2.4f);
}

uint8_t FromLinear(float value) noexcept
{
    const float limited = std::clamp(value, 0.0f, 1.0f);
    const float share =
        limited <= 0.0031308f ? limited * 12.92f : 1.055f * std::pow(limited, 1 / 2.4f) - 0.055f;
    return static_cast<uint8_t>(std::lround(share * 255));
}

// OKLab: equal steps look equally large. https://bottosson.github.io/posts/oklab/
struct Tone
{
    float lightness;
    float strength;
    float angle;
};

Tone ToneOf(ColorValue color) noexcept
{
    const float red = ToLinear(color.red);
    const float green = ToLinear(color.green);
    const float blue = ToLinear(color.blue);
    const float l = std::cbrt(0.4122214708f * red + 0.5363325363f * green + 0.0514459929f * blue);
    const float m = std::cbrt(0.2119034982f * red + 0.6806995451f * green + 0.1073969566f * blue);
    const float s = std::cbrt(0.0883024619f * red + 0.2817188376f * green + 0.6299787005f * blue);
    const float a = 1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s;
    const float b = 0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s;
    return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s, std::hypot(a, b), std::atan2(b, a)};
}

ColorValue ColorOf(const Tone& tone) noexcept
{
    const float a = tone.strength * std::cos(tone.angle);
    const float b = tone.strength * std::sin(tone.angle);
    const auto cube = [](float value) { return value * value * value; };
    const float l = cube(tone.lightness + 0.3963377774f * a + 0.2158037573f * b);
    const float m = cube(tone.lightness - 0.1055613458f * a - 0.0638541728f * b);
    const float s = cube(tone.lightness - 0.0894841775f * a - 1.2914855480f * b);
    return {255, FromLinear(4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s),
            FromLinear(-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s),
            FromLinear(-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s)};
}

struct Voice
{
    // From the accent on.
    float degrees;
    // Relative luminance, on which the contrast depends. A tone alone would look brighter in some hues.
    float onDark;
    float onLight;
};

constexpr std::array<Voice, 4> VoiceTones{{
    {0, 0.58f, 0.22f},
    {150, 0.28f, 0.08f},
    {75, 0.42f, 0.14f},
    {225, 0.22f, 0.06f},
}};
constexpr float BlackKeyShare = 0.75f;
// Even a style that is almost without color needs hands that can be told apart.
constexpr float LeastStrength = 0.07f;
constexpr float MostStrength = 0.15f;

float LuminanceOf(ColorValue color) noexcept
{
    return 0.2126f * ToLinear(color.red) + 0.7152f * ToLinear(color.green) + 0.0722f * ToLinear(color.blue);
}

ColorValue ColorWith(float strength, float angle, float luminance) noexcept
{
    float darkest = 0;
    float brightest = 1;
    // Finer than the 256 steps of a color.
    for (int step = 0; step < 12; ++step)
    {
        const float middle = (darkest + brightest) / 2;
        (LuminanceOf(ColorOf({middle, strength, angle})) < luminance ? darkest : brightest) = middle;
    }
    return ColorOf({brightest, strength, angle});
}

} // namespace

NotePalette::NotePalette(ColorValue accent, bool isDark) noexcept
{
    const Tone base = ToneOf(accent);
    std::ranges::transform(VoiceTones, m_colors.begin(), [&](const Voice& voice) {
        const float strength = std::clamp(base.strength, LeastStrength, MostStrength);
        const float angle = base.angle + voice.degrees * std::numbers::pi_v<float> / 180;
        const float luminance = isDark ? voice.onDark : voice.onLight;
        return NoteColors{ColorWith(strength, angle, luminance),
                          ColorWith(strength, angle, luminance * BlackKeyShare)};
    });
}

const NoteColors& NotePalette::Of(int voice) const noexcept
{
    return m_colors[static_cast<size_t>(voice) % m_colors.size()];
}

} // namespace calloo
