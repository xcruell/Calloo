#include "Synthesizer.h"

#include <algorithm>

#include <TinySoundFont/tsf.h>

#include "Midi/Song.h"

namespace calloo
{

namespace
{

constexpr int ChannelCount = 16;
constexpr int PianoProgram = 0;
// A single note is loud enough, and a few of them are not too loud. The Limiter does the rest.
constexpr float GainInDecibels = -6;

} // namespace

void Synthesizer::Use(SoundFont* font) noexcept
{
    LetEnd(m_font);
    m_font = font ? font->Handle() : nullptr;
    m_hasDrums = font && font->HasDrums();
    SetFrameRate(m_frameRate);
    ResetChannels();
    ResetChannel(LiveChannel);
}

void Synthesizer::UseDrums(SoundFont* font) noexcept
{
    LetEnd(m_drums);
    m_drums = font ? font->Handle() : nullptr;
    SetFrameRate(m_frameRate);
    ResetChannel(DrumChannel);
}

void Synthesizer::LetEnd(tsf* font) noexcept
{
    if (!font)
    {
        return;
    }
    // Something else may still be ending.
    std::fill(m_ending.begin(), m_ending.begin() + static_cast<std::ptrdiff_t>(m_endedSamples), 0.0f);
    std::ranges::rotate(m_ending, m_ending.begin() + static_cast<std::ptrdiff_t>(m_endedSamples));
    m_endedSamples = 0;
    std::array<float, EndingFrames * 2> last{};
    tsf_render_float(font, last.data(), EndingFrames);
    for (size_t index = 0; index < m_ending.size(); ++index)
    {
        m_ending[index] += last[index] * (1 - static_cast<float>(index / 2) / EndingFrames);
    }
}

tsf* Synthesizer::FontOf(int channel) const noexcept
{
    return channel == DrumChannel && !m_hasDrums ? m_drums : m_font;
}

void Synthesizer::SetFrameRate(int frameRate) noexcept
{
    m_frameRate = frameRate;
    for (tsf* const font : {m_font, m_drums})
    {
        if (font)
        {
            tsf_set_output(font, TSF_STEREO_INTERLEAVED, frameRate, GainInDecibels);
        }
    }
}

void Synthesizer::SendLive(const MidiMessage& message) noexcept
{
    SendTo(LiveChannel, message);
}

void Synthesizer::Send(const MidiMessage& message) noexcept
{
    SendTo(MessageChannel(message.status), message);
}

void Synthesizer::SendTo(int channel, const MidiMessage& message) noexcept
{
    tsf* const font = FontOf(channel);
    if (!font)
    {
        return;
    }
    switch (MessageKind(message.status))
    {
    case MidiStatus::NoteOn:
        // Slightly more than the exact value, because the library cuts it off to a whole number again.
        tsf_channel_note_on(font, channel, message.first,
                            message.second == 0 ? 0 : std::min((message.second + 0.1f) / 127.0f, 1.0f));
        break;
    case MidiStatus::NoteOff:
        tsf_channel_note_off(font, channel, message.first);
        break;
    case MidiStatus::Controller:
        tsf_channel_midi_control(font, channel, message.first, message.second);
        break;
    case MidiStatus::Program:
        ChooseInstrument(channel, message.first);
        break;
    case MidiStatus::PitchBend:
        tsf_channel_set_pitchwheel(font, channel, message.second << 7 | message.first);
        break;
    default:
        // The library knows no pressure of keys.
        break;
    }
}

void Synthesizer::ReleaseAll() noexcept
{
    for (int channel = 0; channel < ChannelCount; ++channel)
    {
        if (tsf* const font = FontOf(channel))
        {
            tsf_channel_set_sustain(font, channel, 0);
            tsf_channel_note_off_all(font, channel);
        }
    }
}

void Synthesizer::ResetChannels() noexcept
{
    for (int channel = 0; channel < ChannelCount; ++channel)
    {
        ResetChannel(channel);
    }
}

void Synthesizer::ResetChannel(int channel) noexcept
{
    constexpr int ResetControllers = 121;
    constexpr int CenteredPitch = 8192;
    tsf* const font = FontOf(channel);
    if (!font)
    {
        return;
    }
    tsf_channel_midi_control(font, channel, ResetControllers, 0);
    tsf_channel_set_sustain(font, channel, 0);
    tsf_channel_set_pitchwheel(font, channel, CenteredPitch);
    ChooseInstrument(channel, PianoProgram);
}

void Synthesizer::Render(std::span<float> samples) noexcept
{
    std::ranges::fill(samples, 0.0f);
    for (tsf* const font : {m_font, m_drums})
    {
        if (font)
        {
            constexpr int AddToSamples = 1;
            tsf_render_float(font, samples.data(), static_cast<int>(samples.size() / 2), AddToSamples);
        }
    }
    for (size_t index = 0; index < samples.size() && m_endedSamples < m_ending.size(); ++index)
    {
        samples[index] += m_ending[m_endedSamples++];
    }
}

void Synthesizer::ChooseInstrument(int channel, int program) noexcept
{
    tsf* const font = FontOf(channel);
    if (tsf_channel_set_presetnumber(font, channel, program, channel == DrumChannel ? 1 : 0) == 0)
    {
        // The first instrument of a file without a piano is still better than silence.
        const int piano = tsf_get_presetindex(font, 0, PianoProgram);
        tsf_channel_set_presetindex(font, channel, std::max(piano, 0));
    }
}

} // namespace calloo
