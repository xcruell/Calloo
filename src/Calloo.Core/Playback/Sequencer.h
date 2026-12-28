#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "Playback/Metronome.h"
#include "Playback/PlaybackClock.h"
#include "Playback/Score.h"
#include "Playback/SoundSource.h"

namespace calloo
{

// A part that repeats. Without a length, nothing repeats.
struct Loop
{
    int64_t startTime{};
    int64_t endTime{};
    // After each round, the speed comes so many percent closer to this one. 0 keeps it.
    int speedStep{};
    int targetSpeed{100};
};

struct MetronomeOptions
{
    bool isOn{};
    // One measure before the music starts, and before each round of a loop.
    bool countsIn{};
    // From 0 to 1.
    float volume{0.5f};
};

inline constexpr int SlowestSpeed = 25;
inline constexpr int FastestSpeed = 200;

// Decides which note sounds when, exactly to the sample. Everything runs in the audio thread, or while the
// output stands still.
class Sequencer
{
public:
    // Both outlive the sequencer.
    Sequencer(SoundSource& sound, PlaybackClock& clock) noexcept;

    // The output goes on with this rate, perhaps on another device. The music pauses.
    void StartOutput(int frameRate) noexcept;
    // Pauses at this time, without a loop and with all parts. The score must live until another one is set.
    void SetScore(const Score* score, int64_t time) noexcept;
    // The same song after a change of its notes. Goes on where it is, with everything that was set.
    void ExchangeScore(const Score& score) noexcept;
    void Play() noexcept;
    void Pause() noexcept;
    void JumpTo(int64_t time) noexcept;
    // In percent of the written tempo.
    void SetSpeed(int percent) noexcept;
    void SetLoop(Loop loop) noexcept;
    // The notes of these parts are left out.
    void SetMuted(const PartSet& parts) noexcept;
    void SetMetronome(const MetronomeOptions& options) noexcept;
    // Goes on after the end of the song, and does not repeat anything. For a recording.
    void SetOpenEnd(bool isOpen) noexcept;
    // The music stands still at each of these times, before anything sounds there, until it may pass. They
    // are sorted and live until others are set. Null for none. A recording never waits.
    void SetHalts(const std::vector<int64_t>* times) noexcept;
    // Lets the music pass the next one. Does nothing if that is another one.
    void Pass(int64_t halt) noexcept;
    // The sound has other instruments now. Tells it again what it needs to know.
    void SoundChanged() noexcept;

    [[nodiscard]] bool IsRunning() const noexcept;
    // Pairs of left and right.
    void Render(std::span<float> samples) noexcept;

private:
    // The exact position is time plus rest / (100 * m_frameRate).
    struct Place
    {
        int64_t time{};
        int64_t rest{};
    };

    // After a jump behind the loop, the music goes on to its end.
    void CheckLoop() noexcept;
    // Of the loop or the song. Far away while the end is open.
    [[nodiscard]] int64_t EndOfPart() const noexcept;
    [[nodiscard]] int64_t NextHalt() const noexcept;
    // From here on, the music may pass no halt.
    void ForgetPassed() noexcept;
    // How many units pass in m_frameRate frames, multiplied by 100.
    [[nodiscard]] int64_t Step() const noexcept;
    [[nodiscard]] int64_t FramesUntil(const Place& place, int64_t time, int64_t limit) const noexcept;
    void Advance(Place& place, int64_t frames) const noexcept;
    // Send what is due now, and return how many frames come before the next.
    [[nodiscard]] int64_t PlayDue(int64_t limit) noexcept;
    [[nodiscard]] int64_t CountDue(int64_t limit) noexcept;
    void StartCountingIn() noexcept;
    void StopCountingIn() noexcept;
    // Sets instruments, pedals and the like as they are at this time.
    void Prepare() noexcept;
    // The next one from m_place on.
    void FindBeat() noexcept;
    void ReachEnd() noexcept;
    void Note() noexcept;

    SoundSource& m_sound;
    PlaybackClock& m_clock;
    const Score* m_score{};
    size_t m_next{};
    Place m_place;
    int64_t m_frame{};
    PartSet m_muted;
    Loop m_loop;
    bool m_repeats{};
    bool m_hasOpenEnd{};
    const std::vector<int64_t>* m_halts{};
    // Those until this time are passed.
    int64_t m_passed{-1};
    bool m_isHalted{};
    int m_speed{100};
    int m_frameRate{48000};
    bool m_isRunning{};
    Metronome m_metronome;
    MetronomeOptions m_options;
    Beat m_beat;
    int64_t m_beatTime{};
    // While it counts in, m_place waits. 0 beats if it does not.
    int m_beatsToCount{};
    int m_countedBeats{};
    int64_t m_countedBeatLength{};
    Place m_countPlace;
};

} // namespace calloo
