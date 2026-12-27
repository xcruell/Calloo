#pragma once

#include <span>

#include "Midi/MidiMessage.h"

namespace calloo
{

// What makes the sound of a song. All functions run in the audio thread: they must not wait or allocate.
class SoundSource
{
public:
    virtual ~SoundSource() = default;

    virtual void Send(const MidiMessage& message) noexcept = 0;
    // Releases all keys and pedals. The sound fades as it does on the instrument.
    virtual void ReleaseAll() noexcept = 0;
    // Forgets instruments, volumes and everything else that messages have set.
    virtual void ResetChannels() noexcept = 0;
    // Fills pairs of left and right.
    virtual void Render(std::span<float> samples) noexcept = 0;
};

} // namespace calloo
