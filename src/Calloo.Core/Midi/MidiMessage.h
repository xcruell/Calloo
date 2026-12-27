#pragma once

#include <cstdint>

namespace calloo
{

// The kinds of channel messages, without the channel.
namespace MidiStatus
{
inline constexpr uint8_t NoteOff = 0x80;
inline constexpr uint8_t NoteOn = 0x90;
inline constexpr uint8_t KeyPressure = 0xA0;
inline constexpr uint8_t Controller = 0xB0;
inline constexpr uint8_t Program = 0xC0;
inline constexpr uint8_t ChannelPressure = 0xD0;
inline constexpr uint8_t PitchBend = 0xE0;
} // namespace MidiStatus

namespace MetaType
{
inline constexpr uint8_t TrackName = 0x03;
inline constexpr uint8_t EndOfTrack = 0x2F;
inline constexpr uint8_t Tempo = 0x51;
inline constexpr uint8_t TimeSignature = 0x58;
inline constexpr uint8_t KeySignature = 0x59;
} // namespace MetaType

struct MidiMessage
{
    // With the channel.
    uint8_t status{};
    uint8_t first{};
    uint8_t second{};

    [[nodiscard]] bool operator==(const MidiMessage&) const = default;
};

[[nodiscard]] constexpr uint8_t MessageKind(uint8_t status) noexcept
{
    return status & 0xF0;
}

[[nodiscard]] constexpr uint8_t MessageChannel(uint8_t status) noexcept
{
    return status & 0x0F;
}

[[nodiscard]] constexpr bool IsChannelMessage(uint8_t status) noexcept
{
    return status >= MidiStatus::NoteOff && status < 0xF0;
}

// Whether the message has two values and not one.
[[nodiscard]] constexpr bool HasSecondValue(uint8_t status) noexcept
{
    const uint8_t kind = MessageKind(status);
    return kind != MidiStatus::Program && kind != MidiStatus::ChannelPressure;
}

} // namespace calloo
