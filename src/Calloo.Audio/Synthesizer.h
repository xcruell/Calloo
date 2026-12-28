#pragma once

#include <array>
#include <span>

#include "Playback/SoundSource.h"
#include "SoundFont.h"

namespace calloo
{

// Makes sound with the instruments of a SoundFont, and with those of a second one if the first has no drums.
// Without them, it is silent. Belongs to the audio thread.
class Synthesizer : public SoundSource
{
public:
    // Must live until another one is used. Null for silence.
    void Use(SoundFont* font) noexcept;
    // The same, but only for the channel of the drums.
    void UseDrums(SoundFont* font) noexcept;
    void SetFrameRate(int frameRate) noexcept;

    // What the user plays. Its channel does not count.
    void SendLive(const MidiMessage& message) noexcept;

    void Send(const MidiMessage& message) noexcept override;
    void ReleaseAll() noexcept override;
    void ResetChannels() noexcept override;
    void Render(std::span<float> samples) noexcept override;

private:
    static constexpr int EndingFrames = 1024;

    // Null if nothing plays this channel.
    [[nodiscard]] tsf* FontOf(int channel) const noexcept;
    // Its notes fade out instead of breaking off.
    void LetEnd(tsf* font) noexcept;
    void SendTo(int channel, const MidiMessage& message) noexcept;
    void ResetChannel(int channel) noexcept;
    void ChooseInstrument(int channel, int program) noexcept;

    tsf* m_font{};
    tsf* m_drums{};
    int m_frameRate{48000};
    bool m_hasDrums{};
    // What is still heard of the SoundFonts before.
    std::array<float, EndingFrames * 2> m_ending{};
    size_t m_endedSamples{m_ending.size()};
};

} // namespace calloo
