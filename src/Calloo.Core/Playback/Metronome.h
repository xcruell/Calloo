#pragma once

#include <span>

namespace calloo
{

// The sound of a metronome, added to the music. Decides nothing about when it clicks. Belongs to the audio
// thread.
class Metronome
{
public:
    void SetFrameRate(int frameRate) noexcept;
    // From 0 to 1.
    void SetVolume(float volume) noexcept;
    // Starts with the next sample.
    void Strike(bool isAccented) noexcept;
    // Pairs of left and right.
    void AddTo(std::span<float> samples) noexcept;

private:
    int m_frameRate{48000};
    float m_volume{0.5f};
    // Of the click that sounds at the moment.
    float m_strength{};
    float m_fading{};
    float m_angle{};
    float m_step{};
};

} // namespace calloo
