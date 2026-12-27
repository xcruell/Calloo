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
    if (m_font)
    {
        // The notes of the other instruments fade out instead of breaking off.
        tsf_render_float(m_font, m_ending.data(), EndingFrames);
        for (size_t index = 0; index < m_ending.size(); ++index)
        {
            m_ending[index] *= 1 - static_cast<float>(index / 2) / EndingFrames;
        }
        m_endedSamples = 0;
    }
    m_font = font ? font->Handle() : nullptr;
    m_hasDrums = font && font->HasDrums();
    SetFrameRate(m_frameRate);
    ResetChannels();
    if (m_font)
    {
        ResetChannel(LiveChannel);
    }
}

void Synthesizer::SetFrameRate(int frameRate) noexcept
{
    m_frameRate = frameRate;
    if (m_font)
    {
        tsf_set_output(m_font, TSF_STEREO_INTERLEAVED, frameRate, GainInDecibels);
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
    if (!m_font || (channel == DrumChannel && !m_hasDrums))
    {
        return;
    }
    switch (MessageKind(message.status))
    {
    case MidiStatus::NoteOn:
        // Slightly more than the exact value, because the library cuts it off to a whole number again.
        tsf_channel_note_on(m_font, channel, message.first,
                            message.second == 0 ? 0 : std::min((message.second + 0.1f) / 127.0f, 1.0f));
        break;
    case MidiStatus::NoteOff:
        tsf_channel_note_off(m_font, channel, message.first);
        break;
    case MidiStatus::Controller:
        tsf_channel_midi_control(m_font, channel, message.first, message.second);
        break;
    case MidiStatus::Program:
        ChooseInstrument(channel, message.first);
        break;
    case MidiStatus::PitchBend:
        tsf_channel_set_pitchwheel(m_font, channel, message.second << 7 | message.first);
        break;
    default:
        // The library knows no pressure of keys.
        break;
    }
}

void Synthesizer::ReleaseAll() noexcept
{
    if (!m_font)
    {
        return;
    }
    for (int channel = 0; channel < ChannelCount; ++channel)
    {
        tsf_channel_set_sustain(m_font, channel, 0);
        tsf_channel_note_off_all(m_font, channel);
    }
}

void Synthesizer::ResetChannels() noexcept
{
    if (!m_font)
    {
        return;
    }
    for (int channel = 0; channel < ChannelCount; ++channel)
    {
        ResetChannel(channel);
    }
}

void Synthesizer::ResetChannel(int channel) noexcept
{
    constexpr int ResetControllers = 121;
    constexpr int CenteredPitch = 8192;
    tsf_channel_midi_control(m_font, channel, ResetControllers, 0);
    tsf_channel_set_sustain(m_font, channel, 0);
    tsf_channel_set_pitchwheel(m_font, channel, CenteredPitch);
    ChooseInstrument(channel, PianoProgram);
}

void Synthesizer::Render(std::span<float> samples) noexcept
{
    if (m_font)
    {
        tsf_render_float(m_font, samples.data(), static_cast<int>(samples.size() / 2));
    }
    else
    {
        std::ranges::fill(samples, 0.0f);
    }
    for (size_t index = 0; index < samples.size() && m_endedSamples < m_ending.size(); ++index)
    {
        samples[index] += m_ending[m_endedSamples++];
    }
}

void Synthesizer::ChooseInstrument(int channel, int program) noexcept
{
    if (tsf_channel_set_presetnumber(m_font, channel, program, channel == DrumChannel ? 1 : 0) == 0)
    {
        // The first instrument of a file without a piano is still better than silence.
        const int piano = tsf_get_presetindex(m_font, 0, PianoProgram);
        tsf_channel_set_presetindex(m_font, channel, std::max(piano, 0));
    }
}

} // namespace calloo
