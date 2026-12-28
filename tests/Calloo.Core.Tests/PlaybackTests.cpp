#include <CppUnitTest.h>

#include <algorithm>
#include <atomic>
#include <map>
#include <random>
#include <thread>

#include "MidiFile.h"
#include "Playback/CommandQueue.h"
#include "Playback/Sequencer.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

// Notes down what it gets, and at which frame.
class RecordedSound : public SoundSource
{
public:
    struct Struck
    {
        int64_t frame;
        uint8_t key;
        bool operator==(const Struck&) const = default;
    };

    void Send(const MidiMessage& message) noexcept override
    {
        messages.push_back(message);
        if (MessageKind(message.status) == MidiStatus::NoteOn && message.second > 0)
        {
            struck.push_back({frame, message.first});
            ++held[message.first];
        }
        else if (MessageKind(message.status) == MidiStatus::NoteOff)
        {
            --held[message.first];
        }
    }
    void ReleaseAll() noexcept override
    {
        held.clear();
    }
    void ResetChannels() noexcept override
    {
        messages.clear();
    }
    void Render(std::span<float> samples) noexcept override
    {
        frame += static_cast<int64_t>(samples.size() / 2);
    }

    [[nodiscard]] bool IsSilent() const
    {
        return std::ranges::all_of(held, [](const auto& key) { return key.second == 0; });
    }

    int64_t frame{};
    std::vector<Struck> struck;
    // Since the last reset.
    std::vector<MidiMessage> messages;
    std::map<uint8_t, int> held;
};

struct Playing
{
    explicit Playing(SongRef song, int frameRate = 48000) : score{std::move(song)}
    {
        sequencer.StartOutput(frameRate);
        sequencer.SetScore(&score, 0);
    }

    void Render(int64_t frames)
    {
        std::vector<float> samples(static_cast<size_t>(frames) * 2);
        sequencer.Render(samples);
    }

    // The frames at which the metronome clicks, from now on.
    [[nodiscard]] std::vector<int64_t> Clicks(int64_t frames)
    {
        std::vector<float> samples(static_cast<size_t>(frames) * 2);
        sequencer.Render(samples);
        // A click begins with silence and has died away long before the next one.
        std::vector<int64_t> clicks;
        int64_t silentSince = 0;
        for (int64_t frame = 0; frame < frames; ++frame)
        {
            if (samples[static_cast<size_t>(frame) * 2] != 0)
            {
                if (frame - silentSince > 1000 || clicks.empty())
                {
                    clicks.push_back(frame - 1);
                }
                silentSince = frame;
            }
        }
        return clicks;
    }

    // What is heard at this moment.
    [[nodiscard]] PlaybackPosition Now() const
    {
        return clock.At(sound.frame);
    }

    [[nodiscard]] int64_t Tick() const
    {
        return score.Piece().Tempo().TickAt(Now().time);
    }

    Score score;
    RecordedSound sound;
    PlaybackClock clock;
    Sequencer sequencer{sound, clock};
};

} // namespace

TEST_CLASS(PlaybackTests)
{
public:
    TEST_METHOD(StartsNotesExactly)
    {
        // At 480 ticks and 120 quarters a minute, one tick is 50 frames.
        Playing playing{MakeSong({{0, 100, 60}, {3, 100, 61}, {100, 200, 62}})};
        playing.sequencer.Play();
        playing.Render(12000);
        using Struck = RecordedSound::Struck;
        Assert::IsTrue(std::vector<Struck>{{0, 60}, {150, 61}, {5000, 62}} == playing.sound.struck);
        Assert::IsTrue(playing.sound.IsSilent());
        Assert::IsFalse(playing.Now().isRunning);
        Assert::AreEqual<int64_t>(200, playing.Tick());
    }

    TEST_METHOD(StandsStillUntilItMayPass)
    {
        // One tick is 50 frames.
        Playing playing{MakeSong({{0, 50, 60}, {100, 200, 62}, {300, 400, 64}})};
        const TempoMap& tempo = playing.score.Piece().Tempo();
        const std::vector<int64_t> halts{tempo.TimeAt(100), tempo.TimeAt(300)};
        playing.sequencer.SetHalts(&halts);
        playing.sequencer.Play();
        playing.Render(20000);
        using Struck = RecordedSound::Struck;
        Assert::IsTrue(std::vector<Struck>{{0, 60}} == playing.sound.struck);
        Assert::AreEqual<int64_t>(100, playing.Tick());
        Assert::IsTrue(playing.Now().isRunning);
        // Only the next one counts.
        playing.sequencer.Pass(halts[1]);
        playing.Render(1000);
        Assert::AreEqual<size_t>(1, playing.sound.struck.size());
        playing.sequencer.Pass(halts[0]);
        playing.Render(5000);
        Assert::IsTrue(Struck{21000, 62} == playing.sound.struck.back());
        // Struck ahead of its time: the music does not stop at all.
        playing.sequencer.Pass(halts[1]);
        playing.Render(10000);
        Assert::IsTrue(Struck{31000, 64} == playing.sound.struck.back());
        // Whoever goes back has to play it again.
        playing.sequencer.JumpTo(tempo.TimeAt(100));
        playing.sequencer.Play();
        playing.Render(20000);
        Assert::AreEqual<int64_t>(100, playing.Tick());
        playing.sequencer.SetHalts(nullptr);
        playing.Render(1000);
        Assert::AreEqual<int64_t>(120, playing.Tick());
    }

    TEST_METHOD(StandsStillInEveryRoundOfALoop)
    {
        Playing playing{MakeSong({{0, 50, 60}, {100, 150, 62}})};
        const TempoMap& tempo = playing.score.Piece().Tempo();
        const std::vector<int64_t> halts{0, tempo.TimeAt(100)};
        playing.sequencer.SetHalts(&halts);
        playing.sequencer.SetLoop({0, tempo.TimeAt(150)});
        playing.sequencer.Play();
        for (int round = 0; round < 3; ++round)
        {
            for (const int64_t halt : halts)
            {
                playing.Render(10000);
                Assert::AreEqual(halt, playing.Now().time);
                playing.sequencer.Pass(halt);
            }
        }
        playing.Render(10000);
        Assert::AreEqual<size_t>(6, playing.sound.struck.size());
    }

    TEST_METHOD(TellsHowLongItStillCountsIn)
    {
        Playing playing{MakeSong({{0, 100, 60}})};
        playing.sequencer.SetMetronome({.countsIn = true});
        playing.sequencer.Play();
        // A measure of two seconds.
        playing.Render(24000);
        const TempoMap& tempo = playing.score.Piece().Tempo();
        Assert::AreEqual(1.5, tempo.Seconds(playing.Now().countIn), 0.001);
        Assert::AreEqual<int64_t>(0, playing.Now().time);
        playing.Render(72000 + 50);
        Assert::AreEqual<int64_t>(0, playing.Now().countIn);
        Assert::AreEqual<int64_t>(1, playing.Tick());
    }

    TEST_METHOD(DoesNotDependOnBlocks)
    {
        const SongRef song =
            MakeSong({{0, 70, 60}, {71, 100, 61}, {333, 400, 62}, {999, 1200, 63}}, {{500, 777'777}});
        std::vector<std::vector<RecordedSound::Struck>> results;
        for (const int64_t block : {1, 7, 441, 48000})
        {
            Playing playing{song, 44100};
            playing.sequencer.Play();
            for (int64_t frame = 0; frame < 96000; frame += block)
            {
                playing.Render(block);
            }
            results.push_back(playing.sound.struck);
        }
        Assert::AreEqual<size_t>(4, results.front().size());
        Assert::IsTrue(
            std::ranges::all_of(results, [&results](const auto& other) { return other == results[0]; }));
    }

    TEST_METHOD(DoesNotDriftWithinHalfAnHour)
    {
        // Two minutes with uneven tempo changes. A loop within them repeats until half an hour is over, while
        // the speed changes and the blocks have any size.
        const std::vector<TempoChange> changes{
            {0, 512'345}, {7'001, 333'333}, {20'011, 697'531}, {50'000, 411'111}};
        std::vector<PlannedNote> notes;
        for (int64_t tick = 0; tick < 100'000; tick += 240)
        {
            notes.push_back({tick, tick + 200, 60});
        }
        constexpr int FrameRate = 44100;
        Playing playing{MakeSong(notes, changes), FrameRate};
        const TempoMap& tempo = playing.score.Piece().Tempo();
        const Loop loop{tempo.TimeAt(3'333), tempo.TimeAt(77'777)};
        playing.sequencer.SetLoop(loop);
        playing.sequencer.Play();

        std::mt19937 random{1};
        // The same time, added up on its own: units multiplied by 100 and the frame rate.
        constexpr int64_t Scale = int64_t{100} * FrameRate;
        int64_t whole = 0;
        int64_t rest = 0;
        int speed = 100;
        int rounds = 0;
        for (int64_t frame = 0; frame < int64_t{30} * 60 * FrameRate;)
        {
            if (random() % 500 == 0)
            {
                speed = 25 + static_cast<int>(random() % 176);
                playing.sequencer.SetSpeed(speed);
            }
            const int64_t block = 1 + random() % 2000;
            playing.Render(block);
            frame += block;
            rest += block * speed * tempo.UnitsPerSecond();
            whole += rest / Scale;
            rest %= Scale;
            if (whole >= loop.endTime)
            {
                whole -= loop.endTime - loop.startTime;
                ++rounds;
            }
            Assert::AreEqual(tempo.TickAt(whole), playing.Tick());
        }
        Assert::IsTrue(rounds > 5);
        Assert::IsTrue(playing.Now().isRunning);
    }

    TEST_METHOD(RepeatsPartWithoutGap)
    {
        Playing playing{MakeSong({{0, 10, 60}, {100, 190, 61}, {200, 210, 62}, {300, 310, 63}})};
        const TempoMap& tempo = playing.score.Piece().Tempo();
        playing.sequencer.SetLoop({tempo.TimeAt(100), tempo.TimeAt(200)});
        playing.sequencer.Play();
        playing.Render(5000 + 3 * 5000 - 1);
        using Struck = RecordedSound::Struck;
        // The note at the end of the loop is not part of it.
        Assert::IsTrue(std::vector<Struck>{{0, 60}, {5000, 61}, {10000, 61}, {15000, 61}} ==
                       playing.sound.struck);
        playing.sequencer.SetLoop({});
        playing.Render(20000);
        Assert::AreEqual<uint8_t>(63, playing.sound.struck.back().key);
    }

    TEST_METHOD(GetsFasterWithEachRound)
    {
        Playing playing{MakeSong({{0, 10, 60}, {100, 110, 61}})};
        playing.sequencer.SetSpeed(50);
        playing.sequencer.SetLoop({.startTime = 0,
                                   .endTime = playing.score.Piece().Tempo().TimeAt(100),
                                   .speedStep = 30,
                                   .targetSpeed = 100});
        playing.sequencer.Play();
        // Two rounds at 50 % and 80 %, and two at 100 %.
        playing.Render(10000 + 6250 + 5000 + 100);
        using Struck = RecordedSound::Struck;
        Assert::IsTrue(std::vector<Struck>{{0, 60}, {10000, 60}, {16250, 60}, {21250, 60}} ==
                       playing.sound.struck);
        Assert::AreEqual(100, playing.Now().speedPercent);
    }

    TEST_METHOD(ClicksOnEveryBeat)
    {
        Playing playing{MakeSong({{0, 1920, 60}})};
        playing.sequencer.SetMetronome({.isOn = true});
        playing.sequencer.Play();
        Assert::IsTrue(std::vector<int64_t>{0, 24000, 48000, 72000} == playing.Clicks(96000));
        // From the middle of a beat on, the next one is the first.
        playing.sequencer.JumpTo(playing.score.Piece().Tempo().TimeAt(240));
        playing.sequencer.Play();
        Assert::IsTrue(std::vector<int64_t>{12000} == playing.Clicks(24000));
        playing.sequencer.SetMetronome({});
        Assert::IsTrue(playing.Clicks(48000).empty());
    }

    TEST_METHOD(CountsInWhileTheSongWaits)
    {
        Playing playing{MakeSong({{0, 480, 60}, {480, 1920, 61}})};
        const TempoMap& tempo = playing.score.Piece().Tempo();
        playing.sequencer.SetMetronome({.countsIn = true});
        playing.sequencer.SetSpeed(200);
        playing.sequencer.SetLoop({.startTime = 0, .endTime = tempo.TimeAt(480)});
        playing.sequencer.Play();
        Assert::IsTrue(std::vector<int64_t>{0, 12000, 24000, 36000} == playing.Clicks(47999));
        Assert::IsTrue(playing.sound.struck.empty());
        Assert::IsTrue(playing.Now().isRunning);
        Assert::AreEqual<int64_t>(0, playing.Tick());
        // The first beat of the next count follows the last one of the round.
        Assert::IsTrue(std::vector<int64_t>{12001} == playing.Clicks(20000));
        using Struck = RecordedSound::Struck;
        Assert::IsTrue(std::vector<Struck>{{48000, 60}} == playing.sound.struck);
        playing.sequencer.Pause();
        Assert::IsTrue(playing.Clicks(48000).empty());
    }

    TEST_METHOD(LeavesOutMutedParts)
    {
        const auto track = [](uint8_t key) {
            return Track{.events = {{.tick = 0, .status = MidiStatus::NoteOn, .first = key, .second = 90},
                                    {.tick = 100, .status = MidiStatus::NoteOff, .first = key},
                                    {.tick = 200, .status = MidiStatus::NoteOn, .first = key, .second = 90},
                                    {.tick = 300, .status = MidiStatus::NoteOff, .first = key}},
                         .endTick = 400};
        };
        Playing playing{std::make_shared<const Song>(SongContent{.tracks = {track(60), track(64)}})};
        playing.sequencer.Play();
        playing.Render(1000);
        playing.sequencer.SetMuted(PartSet{0b10});
        Assert::AreEqual(1, playing.sound.held[60]);
        Assert::AreEqual(0, playing.sound.held[64], L"What sounds ends at once");
        playing.Render(10000);
        Assert::AreEqual<size_t>(3, playing.sound.struck.size());
        playing.sequencer.SetMuted({});
        playing.Render(20000);
        Assert::IsTrue(playing.sound.held[60] <= 0 && playing.sound.held[64] <= 0);
    }

    TEST_METHOD(ReleasesEverythingWhenItStops)
    {
        Playing playing{MakeSong({{0, 1000, 60}, {0, 1000, 64}})};
        playing.sequencer.Play();
        playing.Render(100);
        Assert::IsFalse(playing.sound.IsSilent());
        playing.sequencer.Pause();
        Assert::IsTrue(playing.sound.IsSilent());

        playing.sequencer.JumpTo(0);
        playing.sequencer.Play();
        playing.Render(100);
        playing.sequencer.JumpTo(playing.score.Piece().Tempo().TimeAt(500));
        Assert::IsTrue(playing.sound.IsSilent());
        Assert::IsTrue(playing.Now().isRunning);
    }

    TEST_METHOD(GoesOnInAChangedSong)
    {
        Playing playing{MakeSong({{0, 1000, 60}, {500, 1000, 64}})};
        const Score changed{MakeSong({{0, 1000, 61}, {500, 1000, 67}})};
        const Score shorter{MakeSong({{0, 50, 61}})};
        playing.sequencer.Play();
        playing.Render(5000);
        playing.sequencer.ExchangeScore(changed);
        Assert::IsTrue(playing.sound.IsSilent());
        Assert::IsTrue(playing.Now().isRunning);
        Assert::AreEqual<int64_t>(100, playing.Tick());
        playing.Render(25000);
        const std::vector<RecordedSound::Struck> expected{{0, 60}, {25000, 67}};
        Assert::IsTrue(expected == playing.sound.struck);

        // Nothing is left to play after its end.
        playing.sequencer.ExchangeScore(shorter);
        playing.Render(1000);
        Assert::IsFalse(playing.Now().isRunning);
        Assert::IsTrue(playing.sound.IsSilent());
    }

    TEST_METHOD(StaysAtItsPlaceWhilePaused)
    {
        Playing playing{MakeSong({{0, 1000, 60}})};
        playing.sequencer.Play();
        playing.Render(5000);
        playing.sequencer.Pause();
        playing.Render(48000);
        Assert::AreEqual<int64_t>(100, playing.Tick());
        playing.sequencer.Play();
        playing.Render(5000);
        Assert::AreEqual<int64_t>(200, playing.Tick());
    }

    TEST_METHOD(StartsAgainAfterEnd)
    {
        Playing playing{MakeSong({{0, 10, 60}})};
        playing.sequencer.Play();
        playing.Render(5000);
        Assert::IsFalse(playing.Now().isRunning);
        playing.sequencer.Play();
        playing.Render(100);
        Assert::AreEqual<size_t>(2, playing.sound.struck.size());
    }

    TEST_METHOD(RestoresInstrumentAndPedalAfterJump)
    {
        Track track;
        const auto add = [&track](int64_t tick, uint8_t status, uint8_t first, uint8_t second) {
            track.events.push_back({.tick = tick, .status = status, .first = first, .second = second});
        };
        add(0, 0xC2, 5, 0);
        // The range of the pitch wheel is 12 semitones, then no parameter is chosen.
        add(0, 0xB2, 101, 0);
        add(0, 0xB2, 100, 0);
        add(0, 0xB2, 6, 12);
        add(0, 0xB2, 100, 127);
        add(0, 0xB2, 101, 127);
        add(10, 0xB2, 64, 127);
        add(20, 0xE2, 0, 80);
        add(30, 0xB2, 64, 0);
        add(40, 0xC2, 9, 0);
        track.endTick = 100;
        Playing playing{std::make_shared<const Song>(SongContent{.tracks = {track}})};
        playing.sequencer.JumpTo(playing.score.Piece().Tempo().TimeAt(25));
        const std::vector<MidiMessage> expected{{0xB2, 101, 0},  {0xB2, 100, 0},   {0xB2, 6, 12},
                                                {0xB2, 64, 127}, {0xB2, 100, 127}, {0xB2, 101, 127},
                                                {0xC2, 5, 0},    {0xE2, 0, 80}};
        Assert::IsTrue(expected == playing.sound.messages);
    }

    TEST_METHOD(ShowsWhatIsAudibleAndNotWhatIsPrepared)
    {
        Playing playing{MakeSong({{0, 4800, 60}})};
        playing.sequencer.Play();
        playing.Render(10000);
        playing.sequencer.JumpTo(playing.score.Piece().Tempo().TimeAt(1000));
        playing.Render(1000);
        const TempoMap& tempo = playing.score.Piece().Tempo();
        // The loudspeaker is still before the jump.
        Assert::AreEqual<int64_t>(199, tempo.TickAt(playing.clock.At(9999).time));
        Assert::AreEqual<int64_t>(1000, tempo.TickAt(playing.clock.At(10000).time));
        Assert::AreEqual<int64_t>(1010, tempo.TickAt(playing.clock.At(10500).time));
    }

    TEST_METHOD(GoesOnBeyondTheEndWhileItIsOpen)
    {
        Playing playing{MakeSong({{0, 10, 60}, {20, 30, 61}})};
        const TempoMap& tempo = playing.score.Piece().Tempo();
        playing.sequencer.SetLoop({.startTime = 0, .endTime = tempo.TimeAt(20)});
        playing.sequencer.SetMetronome({.isOn = true});
        playing.sequencer.SetOpenEnd(true);
        playing.sequencer.Play();
        Assert::IsTrue(std::vector<int64_t>{0, 24000, 48000, 72000} == playing.Clicks(96000));
        Assert::AreEqual<size_t>(2, playing.sound.struck.size(), L"The loop rests");
        Assert::IsTrue(playing.Now().isRunning);
        Assert::AreEqual<int64_t>(1920, playing.Tick());
        playing.sequencer.Pause();
        playing.sequencer.SetOpenEnd(false);
        playing.Render(100);
        Assert::AreEqual<int64_t>(30, playing.Tick());
        // Also without any notes at all.
        Playing empty{MakeSong({})};
        empty.sequencer.SetOpenEnd(true);
        empty.sequencer.Play();
        empty.Render(24000);
        Assert::AreEqual<int64_t>(480, empty.Tick());
    }

    TEST_METHOD(PlaysEmptyAndMissingSong)
    {
        Playing playing{MakeSong({})};
        playing.sequencer.Play();
        playing.Render(100);
        Assert::IsFalse(playing.Now().isRunning);
        playing.sequencer.SetScore(nullptr, 0);
        playing.sequencer.Play();
        playing.Render(100);
        Assert::IsNull(playing.Now().score);
    }

    TEST_METHOD(ReadsClockWhileItIsWritten)
    {
        PlaybackClock clock;
        std::atomic<bool> isDone{};
        std::jthread writer{[&clock, &isDone] {
            for (int64_t number = 0; number < 300'000; ++number)
            {
                // Frame and time always belong together.
                clock.Note({.frame = number, .time = number * 3, .speed = 3, .frameRate = 1});
            }
            isDone = true;
        }};
        while (!isDone)
        {
            const int64_t time = clock.At(INT32_MAX).time;
            Assert::IsTrue(time == 0 || time == int64_t{INT32_MAX} * 3);
        }
    }

    TEST_METHOD(HandsOverCommandsInOrder)
    {
        CommandQueue<int, 8> queue;
        std::jthread sender{[&queue] {
            for (int value = 0; value < 30'000;)
            {
                value += queue.Push(value) ? 1 : 0;
            }
        }};
        for (int expected = 0; expected < 30'000;)
        {
            if (const std::optional<int> value = queue.Pop())
            {
                Assert::AreEqual(expected, *value);
                ++expected;
            }
        }
        Assert::IsFalse(queue.Pop().has_value());
        for (int value = 0; value < 8; ++value)
        {
            Assert::IsTrue(queue.Push(value));
        }
        Assert::IsFalse(queue.Push(8));
    }
};

} // namespace calloo::tests
