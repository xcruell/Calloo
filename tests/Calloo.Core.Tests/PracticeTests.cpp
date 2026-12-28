#include <CppUnitTest.h>

#include <fstream>

#include <objbase.h>
#include <wil/resource.h>

#include "Midi/MidiWriter.h"
#include "MidiFile.h"
#include "Practice/PracticeStore.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

// At 120 quarters a minute, a measure of four quarters takes two seconds.
constexpr int64_t Quarter = 480;
constexpr int64_t Measure = 4 * Quarter;

struct Practiced
{
    explicit Practiced(SongRef piece, const PracticeOptions& options)
        : song{std::move(piece)}, session{*song, PartSet{}.set(), options, 0}
    {
    }

    [[nodiscard]] PracticeSession::Moment At(double seconds, double clock) const
    {
        return {.time = song->Tempo().FromSeconds(seconds), .speed = 100, .seconds = clock};
    }

    // While the music plays at its normal speed, both clocks are the same.
    Verdict Strike(uint8_t key, double seconds)
    {
        return session.Strike(key, At(seconds, seconds)).verdict;
    }

    std::vector<Feedback> Advance(double seconds)
    {
        return session.Advance(At(seconds, seconds));
    }

    SongRef song;
    PracticeSession session;
};

constexpr PracticeOptions Flowing{.waits = false, .window = 0.25};
constexpr PracticeOptions Waiting{.waits = true, .window = 0.25};

MeasureResult ResultWith(int64_t measure, int notes, int missed)
{
    return {.measure = measure, .notes = notes, .right = notes - missed, .missed = missed};
}

} // namespace

TEST_CLASS(PracticeTests)
{
public:
    TEST_METHOD(JudgesTheTime)
    {
        // At 0.5, 1, 1.5 and 2 seconds.
        Practiced practiced{MakeSong({{Quarter, Quarter + 100, 60},
                                      {2 * Quarter, 2 * Quarter + 100, 62},
                                      {3 * Quarter, 3 * Quarter + 100, 64},
                                      {4 * Quarter, 4 * Quarter + 100, 65}}),
                            Flowing};
        Assert::IsTrue(practiced.Strike(60, 0.52) == Verdict::Right);
        Assert::IsTrue(practiced.Strike(62, 0.8) == Verdict::Early);
        Assert::IsTrue(practiced.Strike(64, 1.7) == Verdict::Late);
        Assert::IsTrue(practiced.Strike(61, 1.7) == Verdict::Wrong);
        // The same note does not count twice.
        Assert::IsTrue(practiced.Strike(64, 1.72) == Verdict::Wrong);
        Assert::IsTrue(practiced.Advance(2.2).empty());
        Assert::IsTrue(std::vector<Feedback>{{65, Verdict::Missed}} == practiced.Advance(2.3));
        Assert::IsTrue(practiced.Advance(2.4).empty());
    }

    TEST_METHOD(FollowsTheSpeed)
    {
        Practiced practiced{MakeSong({{Quarter, Quarter + 100, 60}}), Flowing};
        // At half the speed, 0.2 seconds of the song last 0.4 seconds, which is too early.
        const auto time = practiced.song->Tempo().FromSeconds(0.3);
        Assert::IsTrue(practiced.session.Strike(60, {time, 50, 0}).verdict == Verdict::Wrong);
        Assert::IsTrue(practiced.session.Strike(60, {time, 100, 0}).verdict == Verdict::Early);
    }

    TEST_METHOD(WaitsForWholeChords)
    {
        Practiced practiced{
            MakeSong({{0, 100, 60}, {0, 100, 64}, {0, 100, 67}, {Quarter, Quarter + 100, 60}}), Waiting};
        const std::vector<int64_t> halts = practiced.session.HaltTimes();
        Assert::AreEqual<size_t>(2, halts.size());
        Assert::IsTrue(practiced.Advance(0).empty());
        const auto strike = [&](uint8_t key, double clock) {
            return practiced.session.Strike(key, practiced.At(0, clock)).verdict;
        };
        Assert::IsTrue(strike(60, 1) == Verdict::Right);
        Assert::IsTrue(strike(64, 1.1) == Verdict::Right);
        // Too slow: the chord starts again.
        Assert::IsTrue(strike(67, 1.5) == Verdict::Right);
        Assert::IsTrue(practiced.session.TakePassed().empty());
        Assert::IsTrue(strike(60, 1.6) == Verdict::Right);
        Assert::IsTrue(practiced.session.TakePassed().empty());
        Assert::IsTrue(strike(64, 1.7) == Verdict::Right);
        Assert::IsTrue(std::vector{halts[0]} == practiced.session.TakePassed());
        Assert::IsTrue(practiced.session.TakePassed().empty());
    }

    TEST_METHOD(DoesNotWaitForKeysStruckAhead)
    {
        Practiced practiced{MakeSong({{0, 100, 60}, {Quarter, Quarter + 100, 62}}), Waiting};
        const std::vector<int64_t> halts = practiced.session.HaltTimes();
        Assert::IsTrue(practiced.Strike(60, 0) == Verdict::Right);
        Assert::IsTrue(practiced.Strike(62, 0.4) == Verdict::Right);
        Assert::IsTrue(halts == practiced.session.TakePassed());
    }

    TEST_METHOD(MeasuresHowLongTheMusicWaited)
    {
        Practiced practiced{
            MakeSong({{0, 100, 60}, {Quarter, Quarter + 100, 62}, {Measure, Measure + 100, 64}}), Waiting};
        const auto waitAndStrike = [&](double seconds, uint8_t key, double from, double to) {
            static_cast<void>(practiced.session.Advance(practiced.At(seconds, from)));
            static_cast<void>(practiced.session.Strike(key, practiced.At(seconds, to)));
        };
        waitAndStrike(0, 60, 0, 3);
        // Somebody who is away for a minute did not find it difficult.
        waitAndStrike(0.5, 62, 3.5, 63.5);
        const std::vector<MeasureResult> results =
            practiced.session.Finish(practiced.song->Tempo().FromSeconds(1.9));
        Assert::AreEqual<size_t>(1, results.size());
        Assert::AreEqual(2, results[0].notes);
        Assert::AreEqual(2, results[0].right);
        Assert::AreEqual(3.0, results[0].waited, 0.001);
    }

    TEST_METHOD(CountsOnlyWholeMeasures)
    {
        const SongRef song = MakeSong({{0, 100, 60},
                                       {Measure, Measure + 100, 62},
                                       {Measure + Quarter, Measure + Quarter + 100, 64},
                                       {2 * Measure, 2 * Measure + 100, 65}});
        Practiced practiced{song, Flowing};
        static_cast<void>(practiced.Strike(60, 0));
        static_cast<void>(practiced.Strike(61, 0.5));
        const std::vector<MeasureResult> expected{{.measure = 0, .notes = 1, .right = 1, .wrong = 1},
                                                  {.measure = 1, .notes = 2, .missed = 2}};
        Assert::IsTrue(expected == practiced.session.Finish(song->Tempo().TimeAt(2 * Measure)));
        practiced.session.MoveTo(song->Tempo().TimeAt(Measure + Quarter));
        const std::vector<MeasureResult> later = practiced.session.Finish(INT64_MAX);
        Assert::AreEqual<size_t>(1, later.size());
        Assert::AreEqual<int64_t>(2, later[0].measure);
    }

    TEST_METHOD(CountsKeysStruckJustBeforeALoopStartsAgain)
    {
        Practiced practiced{MakeSong({{0, 100, 60}, {Quarter, Quarter + 100, 62}}), Waiting};
        static_cast<void>(practiced.Strike(60, 0));
        static_cast<void>(practiced.Strike(62, 0.5));
        static_cast<void>(practiced.Advance(1.8));
        Assert::IsTrue(practiced.Strike(60, 1.9) == Verdict::Wrong);
        static_cast<void>(practiced.Advance(1.95));
        static_cast<void>(practiced.session.TakePassed());
        practiced.session.MoveTo(0, true);
        Assert::IsTrue(std::vector{practiced.session.HaltTimes()[0]} == practiced.session.TakePassed());
        // Not after a jump.
        static_cast<void>(practiced.Strike(61, 1.9));
        practiced.session.MoveTo(0);
        Assert::IsTrue(practiced.session.TakePassed().empty());
    }

    TEST_METHOD(TellsANewRoundFromAnUnsteadyClock)
    {
        constexpr Loop Repeated{.startTime = 1000, .endTime = 3000};
        Assert::IsTrue(BeganAgain(Repeated, 2990, 1005));
        Assert::IsFalse(BeganAgain(Repeated, 2000, 1990));
        Assert::IsFalse(BeganAgain(Repeated, 2000, 2010));
        Assert::IsFalse(BeganAgain({}, 2000, 1990));
    }

    TEST_METHOD(AsksOnlyForTheOwnParts)
    {
        const SongRef song = MakeSong({{0, 100, 60}});
        PracticeSession session{*song, {}, Waiting, 0};
        Assert::IsFalse(session.HasNotes());
        Assert::IsTrue(session.HaltTimes().empty());
        Assert::IsTrue(session.Strike(60, {}).verdict == Verdict::Wrong);
    }

    TEST_METHOD(FindsDifficultSpots)
    {
        PracticeHistory history;
        history.Add({ResultWith(0, 4, 0), ResultWith(3, 4, 2), ResultWith(4, 4, 0), ResultWith(5, 4, 4),
                     ResultWith(9, 4, 1)});
        Assert::IsTrue(std::vector<PracticeSpot>{{3, 5}, {9, 9}} == history.Spots());
        // What is learned disappears.
        history.Add({ResultWith(9, 4, 0)});
        Assert::IsTrue(std::vector<PracticeSpot>{{3, 5}} == history.Spots());
        for (int round = 0; round < 4; ++round)
        {
            history.Add({ResultWith(3, 4, 0), ResultWith(5, 4, 0)});
        }
        Assert::IsTrue(history.Spots().empty());
    }

    TEST_METHOD(OffersTheWorstSpots)
    {
        PracticeHistory history;
        for (int64_t spot = 0; spot < 8; ++spot)
        {
            history.Add({ResultWith(spot * 4, 10, 2 + static_cast<int>(spot))});
        }
        const std::vector<PracticeSpot> spots = history.Spots();
        Assert::AreEqual<size_t>(5, spots.size());
        Assert::AreEqual<int64_t>(12, spots.front().first);
        Assert::AreEqual<int64_t>(28, spots.back().first);
    }

    TEST_METHOD(StoresTheHistoryOfASong)
    {
        const auto com = wil::CoInitializeEx(COINIT_APARTMENTTHREADED);
        const TestFolder folder;
        constexpr slipway::ProgramIdentity Program{L"CallooTest", L""};
        const PracticeStore store{folder.Path() / L"practice", Program};
        const SongRef song = MakeSong({{0, 100, 60}});
        const std::wstring name = PracticeNameOf(song->Content());
        Assert::IsTrue(name == PracticeNameOf(MakeSong({{0, 100, 60}})->Content()));
        Assert::IsTrue(name != PracticeNameOf(MakeSong({{0, 100, 61}})->Content()));

        Assert::IsTrue(store.Load(name).Value().Troubles().empty());
        PracticeHistory history;
        history.Add({ResultWith(2, 4, 2), ResultWith(7, 4, 1)});
        Assert::IsFalse(store.Save(name, history).has_value());
        Assert::IsTrue(history.Troubles() == store.Load(name).Value().Troubles());
        // Measures without trouble disappear from the file as well.
        PracticeHistory later;
        later.SetTrouble(7, 0.5);
        Assert::IsFalse(store.Save(name, later).has_value());
        Assert::IsTrue(later.Troubles() == store.Load(name).Value().Troubles());

        std::ofstream{store.Folder() / (name + L".json")} << "nothing of ours";
        Assert::IsFalse(store.Load(name).HasValue());
    }
};

} // namespace calloo::tests
