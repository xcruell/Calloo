#include <CppUnitTest.h>

#include "Midi/MidiMessage.h"
#include "Midi/Song.h"
#include "Playback/PartSwitches.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

TrackEvent Meta(int64_t tick, uint8_t type, std::vector<uint8_t> data)
{
    return {.tick = tick, .status = TrackEvent::Meta, .first = type, .data = std::move(data)};
}

void AddNote(Track& track, uint8_t channel, uint8_t key)
{
    track.events.push_back(
        {.status = static_cast<uint8_t>(MidiStatus::NoteOn | channel), .first = key, .second = 90});
    track.events.push_back(
        {.tick = 10, .status = static_cast<uint8_t>(MidiStatus::NoteOff | channel), .first = key});
    track.endTick = 10;
}

} // namespace

TEST_CLASS(SongPartsTests)
{
public:
    TEST_METHOD(FindsPartsAndTheirColors)
    {
        Track names;
        names.events.push_back(Meta(0, MetaType::TrackName, {'n', 'o', ' ', 'n', 'o', 't', 'e', 's'}));
        Track left;
        left.events.push_back(Meta(0, MetaType::TrackName, {' ', 'L', 'i', 'n', 'k', 's', 0xC3, 0xBC, 0}));
        AddNote(left, 1, 40);
        // One hand on two channels, with drums.
        Track several;
        AddNote(several, 0, 70);
        AddNote(several, 3, 60);
        AddNote(several, DrumChannel, 100);
        const Song song{{.tracks = {names, left, several}}};
        const std::vector<Part>& parts = song.Parts().All();
        Assert::AreEqual<size_t>(4, parts.size());
        Assert::AreEqual(L"Links\u00FC", parts[0].name.c_str());
        Assert::AreEqual<uint16_t>(2, parts[1].track);
        const auto expect = [&parts](size_t part, int voice, int hand) {
            Assert::AreEqual(voice, parts[part].voice);
            Assert::AreEqual(hand, parts[part].hand);
        };
        expect(0, 1, 1);
        expect(1, 0, 0);
        expect(2, 0, 0);
        expect(3, Part::NoColor, Part::NoColor);
        Assert::IsTrue(parts[3].IsDrums());
        Assert::AreEqual<uint16_t>(3, song.Parts().IndexOf(2, DrumChannel));
        Assert::AreEqual(PartList::NoPart, song.Parts().IndexOf(0, 0));
    }

    TEST_METHOD(TellsChannelsOfASingleTrackApart)
    {
        // As in files of format 0. One of them lies between the hands.
        Track all;
        AddNote(all, 0, 70);
        AddNote(all, 1, 40);
        AddNote(all, 3, 60);
        const Song song{{.tracks = {all}}};
        const std::vector<Part>& parts = song.Parts().All();
        Assert::AreEqual<size_t>(3, parts.size());
        Assert::IsTrue(parts[0].voice == 0 && parts[0].hand == 0);
        Assert::IsTrue(parts[1].voice == 2 && parts[1].hand == 1);
        Assert::IsTrue(parts[2].voice == 1 && parts[2].hand == 0);
    }

    TEST_METHOD(CombinesTooManyParts)
    {
        SongContent content;
        for (int track = 0; track < 300; ++track)
        {
            AddNote(content.tracks.emplace_back(), 0, 60);
        }
        const Song song{content};
        Assert::AreEqual(PartList::MostParts, song.Parts().All().size());
        Assert::AreEqual<uint16_t>(PartList::MostParts - 1, song.Parts().IndexOf(299, 0));
    }

    TEST_METHOD(HearsAndSeesIndependently)
    {
        PartSwitches switches;
        switches.silent.set(0);
        switches.hidden.set(1);
        Assert::IsTrue(switches.Muted() == PartSet{0b001} && switches.Unseen() == PartSet{0b010});
        switches.alone.set(1);
        Assert::IsTrue(switches.Muted()[0] && !switches.Muted()[1] && switches.Muted()[2]);
        Assert::IsTrue(switches.Unseen()[0] && switches.Unseen()[1] && switches.Unseen()[2]);
    }

    TEST_METHOD(FindsMeasuresAndBeats)
    {
        // At 480 ticks: two measures of 3/4, then 6/8, and a change within a measure.
        const MeterMap meter{480, {{0, 3, 2}, {2880, 6, 3}, {3000, 2, 1}, {9999, 0, 2}, {9999, 4, 77}}};
        Assert::AreEqual<int64_t>(0, meter.MeasureAt(1439));
        Assert::AreEqual<int64_t>(1, meter.MeasureAt(1440));
        Assert::AreEqual<int64_t>(2, meter.MeasureAt(2880));
        Assert::AreEqual<int64_t>(3, meter.MeasureAt(3000));
        Assert::AreEqual<int64_t>(2880, meter.StartOf(2));
        Assert::AreEqual<int64_t>(3000, meter.StartOf(3));
        Assert::AreEqual<int64_t>(4920, meter.StartOf(4));
        const Beat second = meter.NextBeat(1);
        Assert::AreEqual<int64_t>(480, second.tick);
        Assert::AreEqual<int64_t>(1, second.number);
        // The change begins a measure earlier than the beat would.
        const Beat changed = meter.NextBeat(2881);
        Assert::AreEqual<int64_t>(3000, changed.tick);
        Assert::AreEqual<int64_t>(0, changed.number);
        Assert::AreEqual<int64_t>(1920, meter.SizeAt(5000).length);
    }

    TEST_METHOD(KeepsMeasuresTogetherWhenBeatsAreUneven)
    {
        // Beats of 1/64 at 5 ticks for each quarter start between the ticks.
        const MeterMap meter{5, {{0, 7, 6}}};
        for (int64_t measure = 0; measure < 200; ++measure)
        {
            const int64_t start = meter.StartOf(measure);
            Assert::AreEqual(start, meter.NextBeat(start).tick);
            if (meter.StartOf(measure + 1) > start)
            {
                Assert::AreEqual(measure, meter.MeasureAt(start));
            }
        }
    }

    TEST_METHOD(FollowsKeySignature)
    {
        Track track;
        track.events = {Meta(100, MetaType::KeySignature, {0xFE, 0}),
                        Meta(200, MetaType::KeySignature, {2, 0}), Meta(300, MetaType::KeySignature, {0xFF})};
        const Song song{{.tracks = {track}}};
        Assert::IsTrue(song.Signatures().UsesFlats(0));
        Assert::IsTrue(song.Signatures().UsesFlats(199));
        Assert::IsFalse(song.Signatures().UsesFlats(400));
        Assert::IsFalse(KeySignatureMap{{}}.UsesFlats(0));
    }
};

} // namespace calloo::tests
