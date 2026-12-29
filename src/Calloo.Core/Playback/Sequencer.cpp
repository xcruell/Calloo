#include "Playback/Sequencer.h"

#include <algorithm>
#include <array>
#include <utility>

#include "Slipway.Core/Domain/MultiplyDivide.h"

namespace calloo
{

namespace
{

constexpr uint8_t NotSet = 0xFF;
constexpr int ChannelCount = 16;
// Longer than anybody records, and still far from the limits of the numbers.
constexpr int64_t NeverReached = INT64_MAX / 4;

namespace Controller
{
constexpr uint8_t DataHigh = 6;
constexpr uint8_t DataLow = 38;
constexpr uint8_t ParameterLow = 100;
constexpr uint8_t ParameterHigh = 101;
// Those from here on are commands and not values.
constexpr uint8_t FirstCommand = 120;
} // namespace Controller

// Range of the pitch wheel, fine tuning and coarse tuning. They share two controllers for their value.
constexpr uint8_t ParameterCount = 3;

// What the messages before a position have set on a channel.
class ChannelState
{
public:
    explicit ChannelState(uint8_t channel) noexcept : m_channel{channel}
    {
        m_controllers.fill(NotSet);
        m_parameters.fill({NotSet, NotSet});
    }

    void Follow(const MidiMessage& message) noexcept
    {
        switch (MessageKind(message.status))
        {
        case MidiStatus::Controller:
            FollowController(message.first, message.second);
            break;
        case MidiStatus::Program:
            m_program = message.first;
            break;
        case MidiStatus::PitchBend:
            m_pitch = message;
            break;
        default:
            break;
        }
    }

    void SendTo(SoundSource& sound) const noexcept
    {
        for (uint8_t parameter = 0; parameter < ParameterCount; ++parameter)
        {
            const auto [high, low] = m_parameters[parameter];
            if (high != NotSet || low != NotSet)
            {
                SendController(sound, Controller::ParameterHigh, 0);
                SendController(sound, Controller::ParameterLow, parameter);
                SendController(sound, Controller::DataHigh, high);
                SendController(sound, Controller::DataLow, low);
            }
        }
        // The bank is a controller and counts for the program that follows.
        for (uint8_t controller = 0; controller < Controller::FirstCommand; ++controller)
        {
            SendController(sound, controller, m_controllers[controller]);
        }
        if (m_program != NotSet)
        {
            sound.Send({static_cast<uint8_t>(MidiStatus::Program | m_channel), m_program, 0});
        }
        if (m_pitch.status != 0)
        {
            sound.Send(m_pitch);
        }
    }

private:
    void FollowController(uint8_t controller, uint8_t value) noexcept
    {
        if (controller != Controller::DataHigh && controller != Controller::DataLow)
        {
            m_controllers[controller] = value;
            return;
        }
        const uint8_t parameter = m_controllers[Controller::ParameterLow];
        if (m_controllers[Controller::ParameterHigh] == 0 && parameter < ParameterCount)
        {
            auto& [high, low] = m_parameters[parameter];
            (controller == Controller::DataHigh ? high : low) = value;
        }
    }

    void SendController(SoundSource& sound, uint8_t controller, uint8_t value) const noexcept
    {
        if (value != NotSet)
        {
            sound.Send({static_cast<uint8_t>(MidiStatus::Controller | m_channel), controller, value});
        }
    }

    uint8_t m_channel;
    std::array<uint8_t, 128> m_controllers;
    // The upper and the lower half of each value.
    std::array<std::pair<uint8_t, uint8_t>, ParameterCount> m_parameters;
    uint8_t m_program{NotSet};
    MidiMessage m_pitch;
};

} // namespace

Sequencer::Sequencer(SoundSource& sound, PlaybackClock& clock) noexcept : m_sound{sound}, m_clock{clock} {}

void Sequencer::StartOutput(int frameRate) noexcept
{
    m_frameRate = frameRate;
    m_metronome.SetFrameRate(frameRate);
    m_place.rest = 0;
    m_isRunning = false;
    StopCountingIn();
    SoundChanged();
    Note();
}

void Sequencer::SetScore(const Score* score, int64_t time) noexcept
{
    m_score = score;
    m_isRunning = false;
    m_loop = {};
    m_muted.reset();
    m_halts = nullptr;
    JumpTo(time);
}

void Sequencer::ExchangeScore(const Score& score) noexcept
{
    m_score = &score;
    if (m_place.time > score.EndTime() && !m_hasOpenEnd)
    {
        m_place = {score.EndTime(), 0};
    }
    // A note that sounds may not exist any more.
    m_sound.ReleaseAll();
    SoundChanged();
    Note();
}

void Sequencer::Play() noexcept
{
    if (!m_score || m_isRunning)
    {
        return;
    }
    if (m_place.time >= m_score->EndTime() && !m_hasOpenEnd)
    {
        JumpTo(0);
    }
    m_isRunning = m_score->EndTime() > 0 || m_hasOpenEnd;
    if (m_isRunning && m_options.countsIn)
    {
        StartCountingIn();
    }
    Note();
}

void Sequencer::Pause() noexcept
{
    if (m_isRunning)
    {
        m_isRunning = false;
        m_isHalted = false;
        StopCountingIn();
        m_sound.ReleaseAll();
        // The pedal may still be down when the music goes on.
        Prepare();
        Note();
    }
}

void Sequencer::JumpTo(int64_t time) noexcept
{
    m_place = {m_score ? std::clamp<int64_t>(time, 0, m_score->EndTime()) : 0, 0};
    ForgetPassed();
    StopCountingIn();
    CheckLoop();
    m_sound.ReleaseAll();
    SoundChanged();
    Note();
}

void Sequencer::SetSpeed(int percent) noexcept
{
    m_speed = std::clamp(percent, SlowestSpeed, FastestSpeed);
    Note();
}

void Sequencer::SetLoop(Loop loop) noexcept
{
    m_loop = loop;
    CheckLoop();
}

void Sequencer::SetMuted(const PartSet& parts) noexcept
{
    const PartSet added = parts & ~m_muted;
    m_muted = parts;
    if (!m_score || !m_isRunning || added.none())
    {
        return;
    }
    const Song& song = m_score->Piece();
    const int64_t tick = song.Tempo().TickAt(m_place.time);
    song.Index().Visit(tick, tick + 1, [&](const calloo::Note& note) {
        if (added[song.Parts().IndexOf(note)])
        {
            m_sound.Send({static_cast<uint8_t>(MidiStatus::NoteOff | note.channel), note.key, 0});
        }
    });
}

void Sequencer::SetMetronome(const MetronomeOptions& options) noexcept
{
    m_options = options;
    m_metronome.SetVolume(options.volume);
    if (m_score)
    {
        FindBeat();
    }
}

void Sequencer::SetOpenEnd(bool isOpen) noexcept
{
    m_hasOpenEnd = isOpen;
    if (!isOpen && m_score && m_place.time > m_score->EndTime())
    {
        m_place = {m_score->EndTime(), 0};
    }
    CheckLoop();
    Note();
}

void Sequencer::SetHalts(const std::vector<int64_t>* times) noexcept
{
    m_halts = times;
    ForgetPassed();
    Note();
}

void Sequencer::Pass(int64_t halt) noexcept
{
    if (halt == NextHalt())
    {
        m_passed = halt;
        m_isHalted = false;
        Note();
    }
}

void Sequencer::ForgetPassed() noexcept
{
    m_passed = m_place.time - 1;
    m_isHalted = false;
}

int64_t Sequencer::NextHalt() const noexcept
{
    if (!m_halts || m_hasOpenEnd)
    {
        return NeverReached;
    }
    const auto next = std::ranges::upper_bound(*m_halts, m_passed);
    return next == m_halts->end() ? NeverReached : *next;
}

void Sequencer::SoundChanged() noexcept
{
    if (m_score)
    {
        Prepare();
    }
}

bool Sequencer::IsRunning() const noexcept
{
    return m_isRunning;
}

void Sequencer::Render(std::span<float> samples) noexcept
{
    while (!samples.empty())
    {
        int64_t frames = static_cast<int64_t>(samples.size() / 2);
        const bool isCounting = m_beatsToCount > 0;
        if (m_isRunning && !isCounting && !m_isHalted && m_place.time >= NextHalt())
        {
            m_place = {NextHalt(), 0};
            m_isHalted = true;
            Note();
        }
        const bool isMoving = m_isRunning && !m_isHalted;
        if (isMoving)
        {
            frames = isCounting ? CountDue(frames) : PlayDue(frames);
        }
        const std::span<float> part = samples.first(static_cast<size_t>(frames) * 2);
        m_sound.Render(part);
        m_metronome.AddTo(part);
        samples = samples.subspan(part.size());
        m_frame += frames;
        if (!isMoving)
        {
            continue;
        }
        Advance(isCounting ? m_countPlace : m_place, frames);
        if (const int64_t length = m_beatsToCount * m_countedBeatLength;
            isCounting && m_countPlace.time >= length)
        {
            // What the last sample was too long belongs to the music.
            m_place = {m_place.time + m_countPlace.time - length, m_countPlace.rest};
            StopCountingIn();
            Note();
        }
        if (m_place.time >= EndOfPart())
        {
            ReachEnd();
        }
    }
}

void Sequencer::CheckLoop() noexcept
{
    m_repeats = !m_hasOpenEnd && m_loop.endTime > m_loop.startTime && m_place.time < m_loop.endTime;
}

int64_t Sequencer::EndOfPart() const noexcept
{
    if (m_hasOpenEnd)
    {
        return NeverReached;
    }
    return m_repeats ? m_loop.endTime : m_score->EndTime();
}

int64_t Sequencer::Step() const noexcept
{
    return m_score->Piece().Tempo().UnitsPerSecond() * m_speed;
}

int64_t Sequencer::FramesUntil(const Place& place, int64_t time, int64_t limit) const noexcept
{
    const int64_t scale = int64_t{100} * m_frameRate;
    // Far away. Also keeps the numbers below small.
    if (time - place.time > slipway::MultiplyDivide(limit, Step(), scale) + 1)
    {
        return limit;
    }
    // Rounded up: a note never starts too early, and at most one sample late.
    const int64_t distance = (time - place.time) * scale - place.rest;
    return std::clamp<int64_t>((distance + Step() - 1) / Step(), 1, limit);
}

void Sequencer::Advance(Place& place, int64_t frames) const noexcept
{
    const int64_t scale = int64_t{100} * m_frameRate;
    const int64_t total = place.rest + frames * Step();
    place.time += total / scale;
    place.rest = total % scale;
}

int64_t Sequencer::PlayDue(int64_t limit) noexcept
{
    const auto& messages = m_score->Messages();
    for (; m_next < messages.size() && messages[m_next].time <= m_place.time; ++m_next)
    {
        const TimedMessage& due = messages[m_next];
        if (due.part == PartList::NoPart || !m_muted[due.part])
        {
            m_sound.Send(due.message);
        }
    }
    int64_t next = std::min(EndOfPart(), NextHalt());
    if (m_next < messages.size())
    {
        next = std::min(next, messages[m_next].time);
    }
    if (m_options.isOn)
    {
        while (m_beatTime <= m_place.time)
        {
            m_metronome.Strike(m_beat.number == 0);
            const Song& song = m_score->Piece();
            m_beat = song.Meter().NextBeat(m_beat.tick + 1);
            m_beatTime = song.Tempo().TimeAt(m_beat.tick);
        }
        next = std::min(next, m_beatTime);
    }
    return FramesUntil(m_place, next, limit);
}

int64_t Sequencer::CountDue(int64_t limit) noexcept
{
    if (m_countedBeats < m_beatsToCount && m_countedBeats * m_countedBeatLength <= m_countPlace.time)
    {
        m_metronome.Strike(m_countedBeats == 0);
        ++m_countedBeats;
    }
    return FramesUntil(m_countPlace, m_countedBeats * m_countedBeatLength, limit);
}

void Sequencer::StartCountingIn() noexcept
{
    const Song& song = m_score->Piece();
    const int64_t tick = song.Tempo().TickAt(m_place.time);
    const MeterMap::Measure measure = song.Meter().SizeAt(tick);
    // Every beat lasts as long as one at the start.
    const int64_t unitsPerTick = song.Tempo().TimeAt(tick + 1) - song.Tempo().TimeAt(tick);
    m_beatsToCount = measure.beats;
    m_countedBeatLength = std::max<int64_t>(measure.length * unitsPerTick / measure.beats, 1);
    m_countedBeats = 0;
    m_countPlace = {};
}

void Sequencer::StopCountingIn() noexcept
{
    m_beatsToCount = 0;
}

void Sequencer::Prepare() noexcept
{
    m_sound.ResetChannels();
    // By channel. Built in place, because an array has no other way to number them.
    std::array channels = []<size_t... Index>(std::index_sequence<Index...>) noexcept {
        return std::array{ChannelState{static_cast<uint8_t>(Index)}...};
    }(std::make_index_sequence<ChannelCount>{});
    const auto& messages = m_score->Messages();
    for (m_next = 0; m_next < messages.size() && messages[m_next].time < m_place.time; ++m_next)
    {
        const MidiMessage& message = messages[m_next].message;
        channels[MessageChannel(message.status)].Follow(message);
    }
    for (const ChannelState& channel : channels)
    {
        channel.SendTo(m_sound);
    }
    FindBeat();
}

void Sequencer::FindBeat() noexcept
{
    const Song& song = m_score->Piece();
    const int64_t tick = song.Tempo().TickAt(m_place.time);
    m_beat = song.Meter().NextBeat(song.Tempo().TimeAt(tick) < m_place.time ? tick + 1 : tick);
    m_beatTime = song.Tempo().TimeAt(m_beat.tick);
}

void Sequencer::ReachEnd() noexcept
{
    m_sound.ReleaseAll();
    if (m_repeats)
    {
        // What the last sample was too long stays in the position, so that no round is longer than another.
        const int64_t beyond = m_place.time - m_loop.endTime;
        m_place.time = m_loop.startTime;
        ForgetPassed();
        Prepare();
        if (m_loop.speedStep > 0 && m_speed < m_loop.targetSpeed)
        {
            m_speed = std::min(m_speed + m_loop.speedStep, m_loop.targetSpeed);
        }
        if (m_options.countsIn)
        {
            StartCountingIn();
        }
        m_place.time += beyond;
    }
    else
    {
        m_place = {m_score->EndTime(), 0};
        m_isRunning = false;
    }
    Note();
}

void Sequencer::Note() noexcept
{
    const int64_t countIn =
        m_beatsToCount > 0 ? std::max<int64_t>(m_beatsToCount * m_countedBeatLength - m_countPlace.time, 1)
                           : 0;
    m_clock.Note({.frame = m_frame,
                  .score = m_score,
                  .time = m_place.time,
                  .rest = m_place.rest,
                  .speed = m_isRunning && !m_isHalted ? Step() : 0,
                  .frameRate = int64_t{100} * m_frameRate,
                  .isRunning = m_isRunning,
                  .speedPercent = m_speed,
                  .countIn = countIn});
}

} // namespace calloo
