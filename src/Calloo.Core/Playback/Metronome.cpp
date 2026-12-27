#include "Playback/Metronome.h"

#include <cmath>
#include <numbers>

namespace calloo
{

namespace
{

constexpr float AccentedPitch = 1760;
constexpr float PlainPitch = 1175;
constexpr float PlainStrength = 0.7f;
// After so many seconds, a third is left.
constexpr float FadingTime = 0.012f;
constexpr float Silence = 1e-4f;

} // namespace

void Metronome::SetFrameRate(int frameRate) noexcept
{
    m_frameRate = frameRate;
    m_strength = 0;
}

void Metronome::SetVolume(float volume) noexcept
{
    m_volume = volume;
}

void Metronome::Strike(bool isAccented) noexcept
{
    const auto rate = static_cast<float>(m_frameRate);
    m_strength = m_volume * (isAccented ? 1 : PlainStrength);
    m_fading = std::exp(-1 / (FadingTime * rate));
    m_angle = 0;
    m_step = 2 * std::numbers::pi_v<float> * (isAccented ? AccentedPitch : PlainPitch) / rate;
}

void Metronome::AddTo(std::span<float> samples) noexcept
{
    for (size_t index = 0; index + 1 < samples.size() && m_strength > Silence; index += 2)
    {
        const float value = m_strength * std::sin(m_angle);
        samples[index] += value;
        samples[index + 1] += value;
        m_strength *= m_fading;
        m_angle += m_step;
    }
}

} // namespace calloo
