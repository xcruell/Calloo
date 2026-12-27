#include <CppUnitTest.h>

#include "Midi/SongShape.h"
#include "Midi/TempoMap.h"
#include "MidiFile.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

TEST_CLASS(TempoMapTests)
{
public:
    TEST_METHOD(UsesStandardTempoWithoutChanges)
    {
        const TempoMap map{480, {}};
        Assert::AreEqual(0.5, map.Seconds(map.TimeAt(480)));
        Assert::AreEqual<int64_t>(960, map.TickAt(map.FromSeconds(1)));
    }

    TEST_METHOD(FollowsChanges)
    {
        // 120, then 60, then 240 quarters a minute.
        const TempoMap map{480, {{960, 1'000'000}, {1920, 250'000}}};
        Assert::AreEqual(1.0, map.Seconds(map.TimeAt(960)));
        Assert::AreEqual(3.0, map.Seconds(map.TimeAt(1920)));
        Assert::AreEqual(3.25, map.Seconds(map.TimeAt(2400)));
        Assert::AreEqual<int64_t>(1440, map.TickAt(map.FromSeconds(2)));
    }

    TEST_METHOD(ReturnsEveryTickExactly)
    {
        const TempoMap map{96, {{7, 333'333}, {1000, 1'234'567}, {1001, 1}, {5000, 16'777'215}}};
        for (int64_t tick = 0; tick < 10000; ++tick)
        {
            Assert::AreEqual(tick, map.TickAt(map.TimeAt(tick)));
            Assert::AreEqual(tick, map.TickAt(map.TimeAt(tick + 1) - 1));
        }
    }

    TEST_METHOD(TakesLastOfSeveralChangesAndIgnoresZero)
    {
        const TempoMap map{480, {{0, 1'000'000}, {0, 250'000}, {480, 0}}};
        Assert::AreEqual(0.5, map.Seconds(map.TimeAt(960)));
    }

    TEST_METHOD(ReadsDivisionOfSeconds)
    {
        // 25 frames with 40 ticks each: one tick is a millisecond. Tempo changes do not matter.
        const TempoMap map{0xE728, {{0, 1'000'000}}};
        Assert::AreEqual(1.5, map.Seconds(map.TimeAt(1500)));
        // 30 / 1.001 frames.
        const TempoMap television{0xE350, {}};
        Assert::AreEqual(1001.0, television.Seconds(television.TimeAt(30000 * 80)), 1e-9);
    }

    TEST_METHOD(DividesWithoutLosingAnything)
    {
        Assert::AreEqual<int64_t>(3'000'000'000'000'000'000,
                                  MultiplyDivide(3'000'000'000'000'000'000, 1000, 1000));
        Assert::AreEqual<int64_t>(3, MultiplyDivide(10, 1, 3));
        Assert::AreEqual<int64_t>(4, MultiplyDivide(10, 1, 3, 2));
        // The sum needs more than 64 bits as well.
        Assert::AreEqual<int64_t>(1ll << 62, MultiplyDivide(INT64_MAX, 4, 8, 4));
    }

    TEST_METHOD(FindsNotesOfPart)
    {
        // One note lasts for the whole song.
        std::vector<PlannedNote> planned{{0, 1'000'000, 40}};
        for (int64_t index = 0; index < 5000; ++index)
        {
            planned.push_back({index * 100, index * 100 + 50, static_cast<uint8_t>(60 + index % 12)});
        }
        const SongRef song = MakeSong(planned);
        std::vector<int64_t> starts;
        song->Index().Visit(300'020, 300'210,
                            [&starts](const Note& note) { starts.push_back(note.startTick); });
        Assert::IsTrue(std::vector<int64_t>{0, 300'000, 300'100, 300'200} == starts);
        song->Index().Visit(-500, 0, [](const Note&) { Assert::Fail(L"Nothing sounds before the start"); });
    }

    TEST_METHOD(ChoosesKeys)
    {
        Assert::IsTrue(KeyRange{} == KeysOf(*MakeSong({})));
        // C4 to B4, and three octaves around.
        Assert::IsTrue(KeyRange{36, 83} == KeysOf(*MakeSong({{0, 10, 62}})));
        Assert::IsTrue(KeyRange{21, 119} == KeysOf(*MakeSong({{0, 10, 21}, {0, 10, 108}})));
        Assert::IsTrue(KeyRange{0, 127} == KeysOf(*MakeSong({{0, 10, 0}, {0, 10, 127}})));
        Assert::IsTrue(IsBlackKey(61) && !IsBlackKey(60) && !IsBlackKey(64) && IsBlackKey(70));
    }

    TEST_METHOD(MeasuresDensity)
    {
        const SongRef song = MakeSong({{0, 10, 60}, {0, 10, 64}, {500, 510, 60}}, {}, 1000);
        Assert::IsTrue(std::vector<float>{1, 0, 0.5f, 0} == DensityOf(*song, 4));
        Assert::IsTrue(std::vector<float>{0, 0} == DensityOf(*MakeSong({}), 2));
    }
};

} // namespace calloo::tests
