#pragma once

#include <bitset>
#include <cstdint>
#include <memory>
#include <variant>
#include <vector>

#include "Live/LiveInput.h"
#include "Playback/PlaybackClock.h"
#include "Playback/Sequencer.h"
#include "Synthesizer.h"
#include "Slipway.Core/Audio/AudioOutput.h"
#include "Slipway.Core/Audio/Limiter.h"
#include "Slipway.Core/Threads/CommandQueue.h"
#include "Slipway.Core/Threads/HandedOver.h"
#include "Slipway.Core/Threads/LatestValue.h"

namespace calloo
{

// Plays one song at a time. The functions belong to one thread, the user interface. The audio thread gets its
// orders through a queue, so that neither waits for the other.
class Player : private slipway::AudioRenderer
{
public:
    // Also plays what comes from live, which outlives the player. Silent until it gets a sound. The functions
    // as in AudioOutput.
    Player(LiveInput& live, slipway::AudioOutput::OnChange onChange, slipway::AudioOutput::OnError onError);

    // Also while something plays.
    void SetSound(SoundFontRef font);
    // For songs with drums, as long as the sound has none.
    void SetDrums(SoundFontRef font);
    // Pauses at time, without a loop and with all parts. Nothing plays without a score.
    void SetScore(ScoreRef score, int64_t time);
    // The same song after a change of its notes. Goes on where it is.
    void ExchangeScore(ScoreRef score);
    void Play();
    void Pause();
    void JumpTo(int64_t time);
    // In percent of the written tempo.
    void SetSpeed(int percent);
    void SetLoop(const Loop& loop);
    void SetMuted(const PartSet& parts);
    void SetMetronome(const MetronomeOptions& options);
    // As in Sequencer.
    void SetOpenEnd(bool isOpen);
    // As in Sequencer. Null for none.
    void SetHalts(std::shared_ptr<const std::vector<int64_t>> times);
    void Pass(int64_t halt);

    // What is heard at this time of QueryPerformanceCounter.
    [[nodiscard]] PlaybackPosition At(int64_t counter) const noexcept;
    // Whether all orders that move the position have reached the loudspeaker. Until then, At still tells what
    // was before.
    [[nodiscard]] bool IsUpToDate(int64_t counter) const noexcept;
    // The same for all orders.
    [[nodiscard]] bool HasFollowedAll(int64_t counter) const noexcept;

private:
    struct UseSound
    {
        SoundFont* font;
    };
    struct UseDrumSound
    {
        SoundFont* font;
    };
    struct UseScore
    {
        const Score* score;
        int64_t time;
    };
    struct ExchangeWith
    {
        const Score* score;
    };
    struct Start
    {
    };
    struct Stop
    {
    };
    struct Jump
    {
        int64_t time;
    };
    struct UseSpeed
    {
        int percent;
    };
    struct OpenEnd
    {
        bool isOpen;
    };
    struct UseHalts
    {
        const std::vector<int64_t>* times;
    };
    struct PassHalt
    {
        int64_t halt;
    };
    struct Mute
    {
        PartSet parts;
    };
    using Command = std::variant<UseSound, UseDrumSound, UseScore, ExchangeWith, Start, Stop, Jump, UseSpeed,
                                 Loop, Mute, MetronomeOptions, OpenEnd, UseHalts, PassHalt>;

    // How many commands were carried out, and at which frame the last one was.
    struct Followed
    {
        int64_t commands;
        int64_t frame;
    };
    struct Progress
    {
        Followed all;
        Followed moving;
    };

    // Whether the position is another one afterwards.
    [[nodiscard]] static bool Moves(const Command& command) noexcept;
    [[nodiscard]] bool IsHeard(const Followed& followed, int64_t sent, int64_t counter) const noexcept;

    void Send(const Command& command);
    void Follow(const UseSound& command) noexcept;
    void Follow(const UseDrumSound& command) noexcept;
    void Follow(const UseScore& command) noexcept;
    void Follow(const ExchangeWith& command) noexcept;
    void Follow(const Start& command) noexcept;
    void Follow(const Stop& command) noexcept;
    void Follow(const Jump& command) noexcept;
    void Follow(const UseSpeed& command) noexcept;
    void Follow(const Loop& command) noexcept;
    void Follow(const Mute& command) noexcept;
    void Follow(const MetronomeOptions& command) noexcept;
    void Follow(const OpenEnd& command) noexcept;
    void Follow(const UseHalts& command) noexcept;
    void Follow(const PassHalt& command) noexcept;
    void PlayLive(const MidiMessage& message) noexcept;

    // AudioRenderer
    void StartOutput(int frameRate) noexcept override;
    void Render(std::span<float> samples) noexcept override;
    [[nodiscard]] bool IsIdle() const noexcept override;

    LiveInput& m_live;
    // What the user holds at the moment.
    std::bitset<128> m_liveKeys;
    bool m_isLivePedalDown{};
    Synthesizer m_sound;
    slipway::Limiter m_limiter;
    PlaybackClock m_clock;
    Sequencer m_sequencer{m_sound, m_clock};
    slipway::CommandQueue<Command, 256> m_commands;
    slipway::HandedOver<const Score> m_scores;
    slipway::HandedOver<SoundFont> m_fonts;
    slipway::HandedOver<SoundFont> m_drumFonts;
    slipway::HandedOver<const std::vector<int64_t>> m_halts;
    int64_t m_sentCommands{};
    int64_t m_sentMoves{};
    Progress m_progress{};
    slipway::LatestValue<Progress> m_sharedProgress;
    int64_t m_frame{};
    // Uses everything above.
    slipway::AudioOutput m_output;
};

} // namespace calloo
