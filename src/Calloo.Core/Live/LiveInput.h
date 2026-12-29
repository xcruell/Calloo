#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <Windows.h>
#include <wil/resource.h>

#include "Midi/MidiMessage.h"
#include "Slipway.Core/Threads/CommandQueue.h"

namespace calloo
{

// What the user plays at this moment. Notes always have a velocity, and a released key is always a NoteOff.
struct LiveMessage
{
    MidiMessage message;
    // Of QueryPerformanceCounter, when it arrived.
    int64_t counter{};
};

enum class LiveSource
{
    // A keyboard with MIDI. Belongs to the thread that receives from it.
    Device,
    // The mouse and the computer keyboard. Belongs to the UI thread.
    Screen,
};

// The shortest way from the keys to the sound, past the UI thread. That one gets the same messages to show
// and record them. Nobody waits for anybody.
class LiveInput
{
public:
    // On the thread of the source.
    void Send(LiveSource source, const LiveMessage& message) noexcept;

    // For the audio thread.
    [[nodiscard]] std::optional<MidiMessage> NextToPlay() noexcept;
    // Is set with every message, so that a resting device starts again.
    [[nodiscard]] const wil::shared_event& WakesSound() const noexcept;

    // For the UI thread: everything since the last call, by time.
    [[nodiscard]] std::vector<LiveMessage> TakePlayed();
    // Whether the UI thread was busy for so long that some of it is gone. Asking forgets it.
    [[nodiscard]] bool HasLostSome() noexcept;
    // Set as soon as there is something to take.
    [[nodiscard]] HANDLE HasPlayed() const noexcept;

private:
    static constexpr size_t SourceCount = 2;

    // Far more than fingers can do before the next picture, or even in a minute.
    std::array<slipway::CommandQueue<LiveMessage, 256>, SourceCount> m_toPlay;
    std::array<slipway::CommandQueue<LiveMessage, 8192>, SourceCount> m_toShow;
    std::atomic<bool> m_hasLostSome{};
    wil::shared_event m_wakesSound{CreateSignal()};
    wil::unique_event m_hasPlayed{wil::EventOptions::None};

    [[nodiscard]] static wil::shared_event CreateSignal();
};

} // namespace calloo
