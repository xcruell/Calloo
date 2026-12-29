#include "Player.h"

#include <wil/result.h>

#include "Slipway.Core/Audio/AudioOutput.h"
#include "Slipway.Core/Audio/Limiter.h"

namespace calloo
{

Player::Player(LiveInput& live, slipway::AudioOutput::OnChange onChange,
               slipway::AudioOutput::OnError onError)
    : m_live{live}, m_output{*this, live.WakesSound(), std::move(onChange), std::move(onError)}
{
}

void Player::SetSound(SoundFontRef font)
{
    Send(UseSound{m_fonts.Give(std::move(font))});
}

void Player::SetDrums(SoundFontRef font)
{
    Send(UseDrumSound{m_drumFonts.Give(std::move(font))});
}

void Player::SetScore(ScoreRef score, int64_t time)
{
    Send(UseScore{m_scores.Give(std::move(score)), time});
}

void Player::ExchangeScore(ScoreRef score)
{
    Send(ExchangeWith{m_scores.Give(std::move(score))});
}

void Player::Play()
{
    Send(Start{});
}

void Player::Pause()
{
    Send(Stop{});
}

void Player::JumpTo(int64_t time)
{
    Send(Jump{time});
}

void Player::SetSpeed(int percent)
{
    Send(UseSpeed{percent});
}

void Player::SetLoop(const Loop& loop)
{
    Send(loop);
}

void Player::SetMuted(const PartSet& parts)
{
    Send(Mute{parts});
}

void Player::SetMetronome(const MetronomeOptions& options)
{
    Send(options);
}

void Player::SetOpenEnd(bool isOpen)
{
    Send(OpenEnd{isOpen});
}

void Player::SetHalts(std::shared_ptr<const std::vector<int64_t>> times)
{
    Send(UseHalts{m_halts.Give(std::move(times))});
}

void Player::Pass(int64_t halt)
{
    Send(PassHalt{halt});
}

PlaybackPosition Player::At(int64_t counter) const noexcept
{
    return m_clock.At(m_output.AudibleFrame(counter) - slipway::Limiter::Delay);
}

bool Player::IsUpToDate(int64_t counter) const noexcept
{
    return IsHeard(m_sharedProgress.Load().moving, m_sentMoves, counter);
}

bool Player::HasFollowedAll(int64_t counter) const noexcept
{
    return IsHeard(m_sharedProgress.Load().all, m_sentCommands, counter);
}

bool Player::IsHeard(const Followed& followed, int64_t sent, int64_t counter) const noexcept
{
    return followed.commands == sent &&
           m_output.AudibleFrame(counter) - slipway::Limiter::Delay >= followed.frame;
}

bool Player::Moves(const Command& command) noexcept
{
    return std::holds_alternative<UseScore>(command) || std::holds_alternative<ExchangeWith>(command) ||
           std::holds_alternative<Start>(command) || std::holds_alternative<Stop>(command) ||
           std::holds_alternative<Jump>(command) || std::holds_alternative<OpenEnd>(command);
}

void Player::Send(const Command& command)
{
    // The audio thread takes them every few milliseconds, unless there is no device.
    THROW_HR_IF(E_BOUNDS, !m_commands.Push(command));
    ++m_sentCommands;
    m_sentMoves += Moves(command) ? 1 : 0;
    m_output.Wake();
}

void Player::Follow(const UseSound& command) noexcept
{
    m_sound.Use(command.font);
    m_sequencer.SoundChanged();
    m_fonts.Taken();
}

void Player::Follow(const UseDrumSound& command) noexcept
{
    m_sound.UseDrums(command.font);
    m_sequencer.SoundChanged();
    m_drumFonts.Taken();
}

void Player::Follow(const UseScore& command) noexcept
{
    m_sequencer.SetScore(command.score, command.time);
    m_scores.Taken();
}

void Player::Follow(const ExchangeWith& command) noexcept
{
    m_sequencer.ExchangeScore(*command.score);
    m_scores.Taken();
}

void Player::Follow(const Start&) noexcept
{
    m_sequencer.Play();
}

void Player::Follow(const Stop&) noexcept
{
    m_sequencer.Pause();
}

void Player::Follow(const Jump& command) noexcept
{
    m_sequencer.JumpTo(command.time);
}

void Player::Follow(const UseSpeed& command) noexcept
{
    m_sequencer.SetSpeed(command.percent);
}

void Player::Follow(const Loop& command) noexcept
{
    m_sequencer.SetLoop(command);
}

void Player::Follow(const Mute& command) noexcept
{
    m_sequencer.SetMuted(command.parts);
}

void Player::Follow(const MetronomeOptions& command) noexcept
{
    m_sequencer.SetMetronome(command);
}

void Player::Follow(const OpenEnd& command) noexcept
{
    m_sequencer.SetOpenEnd(command.isOpen);
}

void Player::Follow(const UseHalts& command) noexcept
{
    m_sequencer.SetHalts(command.times);
    m_halts.Taken();
}

void Player::Follow(const PassHalt& command) noexcept
{
    m_sequencer.Pass(command.halt);
}

void Player::PlayLive(const MidiMessage& message) noexcept
{
    constexpr uint8_t Pedal = 64;
    constexpr uint8_t PedalDown = 64;
    switch (MessageKind(message.status))
    {
    case MidiStatus::NoteOn:
    case MidiStatus::NoteOff:
        m_liveKeys.set(message.first, MessageKind(message.status) == MidiStatus::NoteOn);
        break;
    case MidiStatus::Controller:
        if (message.first == Pedal)
        {
            m_isLivePedalDown = message.second >= PedalDown;
        }
        break;
    default:
        break;
    }
    m_sound.SendLive(message);
}

void Player::StartOutput(int frameRate) noexcept
{
    m_sound.SetFrameRate(frameRate);
    m_limiter.Reset();
    m_sequencer.StartOutput(frameRate);
}

void Player::Render(std::span<float> samples) noexcept
{
    while (const std::optional<Command> command = m_commands.Pop())
    {
        std::visit([this](const auto& order) noexcept { Follow(order); }, *command);
        m_progress.all = {m_progress.all.commands + 1, m_frame};
        if (Moves(*command))
        {
            m_progress.moving = {m_progress.moving.commands + 1, m_frame};
        }
    }
    while (const std::optional<MidiMessage> message = m_live.NextToPlay())
    {
        PlayLive(*message);
    }
    m_sharedProgress.Store(m_progress);
    m_sequencer.Render(samples);
    m_limiter.Process(samples);
    m_frame += static_cast<int64_t>(samples.size() / 2);
}

bool Player::IsIdle() const noexcept
{
    return !m_sequencer.IsRunning() && m_liveKeys.none() && !m_isLivePedalDown;
}

} // namespace calloo
