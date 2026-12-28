#include <CppUnitTest.h>

#include <algorithm>
#include <random>
#include <tuple>

#include "Display/RollLayout.h"
#include "Editing/HandSplitter.h"
#include "Editing/NoteActions.h"
#include "Editing/RangeFitter.h"
#include "Editing/Simplifier.h"
#include "Editing/SongEditor.h"
#include "Midi/MidiMessage.h"
#include "Midi/MidiReader.h"
#include "Midi/MidiWriter.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

constexpr int64_t Quarter = 480;

Note NoteOf(int64_t start, int64_t end, int key, uint16_t track = 0, uint8_t channel = 0)
{
    return {.startTick = start,
            .endTick = end,
            .key = static_cast<uint8_t>(key),
            .velocity = 80,
            .channel = channel,
            .track = track};
}

SongContent ContentWith(const std::vector<Note>& notes, size_t tracks = 1)
{
    SongContent content;
    content.tracks.resize(tracks);
    return ApplyChange(Song{content}, {.added = notes}).content;
}

std::vector<Note> Sorted(std::vector<Note> notes)
{
    std::ranges::sort(notes, {}, [](const Note& note) {
        return std::tuple{note.track, note.channel, note.startTick, note.key, note.endTick, note.velocity};
    });
    return notes;
}

void ExpectNotes(const std::vector<Note>& expected, const SongContent& content)
{
    Assert::IsTrue(Sorted(expected) == Sorted(Song{content}.Notes()));
}

TrackEvent Channel(int64_t tick, uint8_t kind, uint8_t first, uint8_t second)
{
    return {.tick = tick, .status = kind, .first = first, .second = second};
}

} // namespace

TEST_CLASS(EditingTests)
{
public:
    TEST_METHOD(KnowsThatARecordingIsNotSaved)
    {
        SongEditor editor{std::make_shared<const Song>(ContentWith({NoteOf(0, 100, 60)})), false};
        Assert::IsTrue(editor.HasUnsavedChanges());
        editor.WasSaved(editor.Current());
        Assert::IsFalse(editor.HasUnsavedChanges());
    }

    TEST_METHOD(LeavesEverythingElseAlone)
    {
        SongContent content;
        Track& track = content.tracks.emplace_back();
        track.events = {{.status = TrackEvent::Meta, .first = 0x7F, .data = {1, 2, 3}},
                        Channel(0, MidiStatus::Program, 5, 0),
                        Channel(0, MidiStatus::NoteOn, 60, 80),
                        Channel(100, MidiStatus::Controller, 64, 127),
                        // The key is struck again without being released.
                        Channel(200, MidiStatus::NoteOn, 60, 80),
                        Channel(300, MidiStatus::NoteOn, 60, 0),
                        Channel(400, MidiStatus::PitchBend, 0, 70)};
        track.endTick = 500;
        const Song song{content};
        const SongContent changed = ApplyChange(song, Transpose({NoteOf(200, 300, 60)}, 7)).content;
        ExpectNotes({NoteOf(0, 200, 60), NoteOf(200, 300, 67)}, changed);
        std::vector<TrackEvent> others = changed.tracks[0].events;
        std::erase_if(others, [](const TrackEvent& event) {
            const uint8_t kind = MessageKind(event.status);
            return kind == MidiStatus::NoteOn || kind == MidiStatus::NoteOff;
        });
        Assert::IsTrue(others ==
                       std::vector{track.events[0], track.events[1], track.events[3], track.events[6]});
        Assert::AreEqual<int64_t>(500, changed.tracks[0].endTick);
        // It also survives a file.
        Assert::IsTrue(ReadMidi(WriteMidi(changed), {}).Value().song->Content() == changed);
    }

    TEST_METHOD(JoinsNotesThatMeet)
    {
        const SongContent content = ContentWith({NoteOf(0, 100, 60), NoteOf(50, 300, 62), NoteOf(0, 40, 65)});
        // One meets a note that has begun before, and one starts together with another one.
        const ChangedSong changed =
            ApplyChange(Song{content}, {.removed = {NoteOf(50, 300, 62), NoteOf(0, 40, 65)},
                                        .added = {NoteOf(50, 80, 60), NoteOf(0, 40, 67), NoteOf(0, 90, 67)}});
        Assert::AreEqual<size_t>(2, changed.met);
        // Nothing falls silent earlier than before.
        ExpectNotes({NoteOf(0, 50, 60), NoteOf(50, 100, 60), NoteOf(0, 90, 67)}, changed.content);
        Assert::AreEqual<size_t>(3, changed.added.size());
    }

    TEST_METHOD(CleansUpWhereANoteIsPut)
    {
        SongContent content;
        Track& track = content.tracks.emplace_back();
        // A release without a note, and a note that never ends.
        track.events = {Channel(50, MidiStatus::NoteOff, 60, 0), Channel(60, MidiStatus::NoteOn, 40, 80)};
        track.endTick = 100;
        const ChangedSong changed = ApplyChange(Song{content}, {.added = {NoteOf(0, 200, 60)}});
        ExpectNotes({NoteOf(0, 200, 60), NoteOf(60, 100, 40)}, changed.content);
        Assert::AreEqual<int64_t>(200, changed.content.tracks[0].endTick);
        // A note without a length gets the shortest one instead of lasting forever.
        ExpectNotes({NoteOf(7, 8, 60)}, ContentWith({NoteOf(7, 7, 60)}));
    }

    TEST_METHOD(UndoesAndRedoesWithoutLimit)
    {
        std::mt19937 random{7};
        const auto pick = [&random](int64_t least, int64_t most) {
            return std::uniform_int_distribution<int64_t>{least, most}(random);
        };
        SongEditor editor{std::make_shared<const Song>(ContentWith({NoteOf(0, 100, 60)}, 3))};
        std::vector<SongContent> states{editor.Current()->Content()};
        while (states.size() < 2'000)
        {
            const std::vector<Note>& notes = editor.Current()->Notes();
            NoteChange change;
            std::ranges::copy_if(notes, std::back_inserter(change.removed),
                                 [&](const Note&) { return pick(0, 9) == 0; });
            for (int64_t count = pick(0, 4); count > 0; --count)
            {
                const int64_t start = pick(0, 2'000);
                change.added.push_back(NoteOf(start, start + pick(1, 400), static_cast<int>(pick(58, 63)),
                                              static_cast<uint16_t>(pick(0, 2)),
                                              static_cast<uint8_t>(pick(0, 1))));
            }
            const ChangedSong changed = ApplyChange(*editor.Current(), change);
            const Song song{changed.content};
            Assert::AreEqual<size_t>(0, song.UnfinishedNotes());
            // What the action says about its notes is true.
            const std::vector<Note> all = Sorted(song.Notes());
            for (const Note& note : changed.added)
            {
                Assert::IsTrue(std::ranges::find(all, note) != all.end());
            }
            editor.Change(changed.content);
            if (editor.Current()->Content() != states.back())
            {
                states.push_back(editor.Current()->Content());
            }
        }
        for (size_t state = states.size() - 1; state > 0; --state)
        {
            Assert::IsTrue(editor.Current()->Content() == states[state]);
            editor.Undo();
        }
        Assert::IsTrue(editor.Current()->Content() == states.front() && !editor.CanUndo());
        for (size_t state = 1; state < states.size(); ++state)
        {
            editor.Redo();
            Assert::IsTrue(editor.Current()->Content() == states[state]);
        }
        Assert::IsFalse(editor.CanRedo());
    }

    TEST_METHOD(KnowsWhatIsNotSaved)
    {
        SongEditor editor{std::make_shared<const Song>(ContentWith({NoteOf(0, 100, 60)}))};
        const auto transpose = [&editor](int semitones) {
            editor.Change(
                ApplyChange(*editor.Current(), Transpose(editor.Current()->Notes(), semitones)).content);
        };
        Assert::IsFalse(editor.HasUnsavedChanges());
        transpose(0);
        Assert::IsFalse(editor.HasUnsavedChanges() || editor.CanUndo());
        transpose(1);
        Assert::IsTrue(editor.HasUnsavedChanges());
        const SongRef saving = editor.Current();
        transpose(1);
        // Something was changed while it was being saved.
        editor.WasSaved(saving);
        Assert::IsTrue(editor.HasUnsavedChanges());
        editor.WasSaved(editor.Current());
        Assert::IsFalse(editor.HasUnsavedChanges());
        editor.Undo();
        Assert::IsTrue(editor.HasUnsavedChanges());
        editor.Redo();
        Assert::IsFalse(editor.HasUnsavedChanges());
        // The saved state can no longer be reached.
        editor.Undo();
        transpose(5);
        editor.Undo();
        Assert::IsTrue(editor.HasUnsavedChanges());
    }

    TEST_METHOD(ChangesNotesWithinTheirLimits)
    {
        const std::vector<Note> notes{NoteOf(100, 200, 120), NoteOf(300, 310, 5)};
        Assert::IsTrue(CanTranspose(notes, 7) && CanTranspose(notes, -5));
        Assert::IsFalse(CanTranspose(notes, 8) || CanTranspose(notes, -6));
        Assert::IsTrue(Move(notes, -500, 0).added == std::vector{NoteOf(0, 100, 120), NoteOf(200, 210, 5)});
        // The second one is already shorter than the shortest and stays so.
        Assert::IsTrue(Lengthen(notes, -500, 60).added ==
                       std::vector{NoteOf(100, 160, 120), NoteOf(300, 310, 5)});
        Assert::AreEqual<int>(1, SetVelocity(notes, 1).added[1].velocity);
        // Neither of them leaves the keyboard, and drums keep their instrument.
        std::vector<Note> withDrums = notes;
        withDrums.push_back(NoteOf(100, 200, 50, 0, DrumChannel));
        const std::vector<Note> moved = Move(withDrums, 10, 100).added;
        Assert::IsTrue(moved == std::vector{NoteOf(110, 210, 127), NoteOf(310, 320, 12),
                                            NoteOf(110, 210, 50, 0, DrumChannel)});
        Assert::IsTrue(Move({}, 5, 5).added.empty());
    }

    TEST_METHOD(SelectsARangeWithoutDrums)
    {
        const Song song{
            ContentWith({NoteOf(0, 10, 40), NoteOf(0, 10, 47), NoteOf(0, 10, 48),
                         NoteOf(Quarter * 4, Quarter * 5, 40), NoteOf(0, 10, 40, 0, DrumChannel)})};
        Assert::AreEqual<size_t>(3, NotesWithin(song, {0, 47}, 0, song.EndTick()).size());
        Assert::AreEqual<size_t>(2, NotesWithin(song, {0, 47}, 0, Quarter * 4).size());
    }

    TEST_METHOD(FindsLinesOfTheGrid)
    {
        // 7/8: a measure of 1680 ticks does not consist of whole quarter notes.
        const MeterMap meter{480, {{0, 7, 3}}};
        Assert::AreEqual<int64_t>(1440, LineBefore(meter, 1679, Quarter));
        Assert::AreEqual<int64_t>(1680, NearestLine(meter, 1600, Quarter));
        Assert::AreEqual<int64_t>(1440, NearestLine(meter, 1500, Quarter));
        Assert::AreEqual<int64_t>(2160, NearestLine(meter, 2150, Quarter));
    }

    TEST_METHOD(FindsNotesInTheEditor)
    {
        const Song song{ContentWith(
            {NoteOf(0, Quarter, 60), NoteOf(Quarter, Quarter + 5, 60), NoteOf(0, Quarter * 40, 62, 1)}, 2)};
        const RollLayout layout{song, {.pixelsPerQuarter = 100, .topKey = 72, .keyHeight = 10}, 856, 324};
        const auto at = [&layout](int64_t tick, int key, const PartSet& unseen = {}) {
            return layout.Find(layout.XOf(tick) + 1, layout.YOf(key) + 5, unseen);
        };
        Assert::AreEqual(60, layout.KeyAt(layout.YOf(60)));
        Assert::AreEqual(60, layout.KeyAt(layout.YOf(60) + 9));
        Assert::AreEqual(59, layout.KeyAt(layout.YOf(60) + 10));
        Assert::AreEqual<int64_t>(Quarter, layout.TickAt(layout.XOf(Quarter)));
        Assert::IsTrue(at(10, 60)->note == song.Notes()[0] && at(10, 60)->grip == RollLayout::Grip::Body);
        Assert::IsTrue(at(Quarter - 10, 60)->grip == RollLayout::Grip::End);
        // It would be a single pixel wide.
        Assert::IsTrue(at(Quarter, 60)->note == song.Notes()[2]);
        Assert::IsFalse(at(Quarter * 2, 60).has_value() || at(10, 61).has_value());
        Assert::IsTrue(at(Quarter * 30, 62).has_value());
        Assert::IsFalse(at(10, 62, PartSet{0b10}).has_value());
        const RollLayout::Area all{layout.XOf(0), layout.YOf(62), layout.XOf(Quarter * 2), layout.YOf(59)};
        Assert::AreEqual<size_t>(3, layout.FindAll(all, {}).size());

        // The place below the mouse stays, and nobody leaves the song.
        const RollView near = layout.Zoomed(2, layout.XOf(Quarter * 3));
        Assert::AreEqual(layout.XOf(Quarter * 3), RollLayout{song, near, 856, 324}.XOf(Quarter * 3), 0.01f);
        Assert::AreEqual(0.0, layout.Moved(-1e9, 0).firstTick);
        Assert::AreEqual<double>(Quarter * 36, layout.Moved(1e9, 0).firstTick);
        Assert::AreEqual(127.0, layout.Moved(0, 1e9).topKey);
        Assert::AreEqual(29.0, layout.Moved(0, -1e9).topKey);
        Assert::AreEqual(76.0, layout.Around({60, 62}).topKey);
    }

    TEST_METHOD(FitsIntoASmallKeyboard)
    {
        std::vector<Note> notes;
        // A melody that climbs too high in its second half, and a chord that is wider than the keyboard.
        for (int index = 0; index < 16; ++index)
        {
            notes.push_back(
                NoteOf(index * Quarter, (index + 1) * Quarter, index < 8 ? 60 + index : 80 + index));
        }
        for (const int key : {24, 50, 100})
        {
            notes.push_back(NoteOf(0, Quarter, key, 1));
        }
        notes.push_back(NoteOf(0, Quarter, 3, 0, DrumChannel));
        const Song song{ContentWith(notes, 2)};
        const SongContent fitted = ApplyChange(song, FitToRange(song, {48, 72})).content;
        std::vector<Note> expected;
        for (int index = 0; index < 16; ++index)
        {
            // All of the second half moves by the same distance, also what would have fitted with a smaller
            // one.
            expected.push_back(
                NoteOf(index * Quarter, (index + 1) * Quarter, index < 8 ? 60 + index : 56 + index));
        }
        for (const int key : {48, 50, 64})
        {
            expected.push_back(NoteOf(0, Quarter, key, 1));
        }
        expected.push_back(notes.back());
        ExpectNotes(expected, fitted);
        // What fits is not touched.
        Assert::IsTrue(FitToRange(Song{fitted}, {48, 72}).removed.empty());
    }

    TEST_METHOD(SplitsHands)
    {
        std::vector<Note> notes;
        std::vector<bool> isLeft;
        const auto add = [&](int64_t start, int64_t length, int key, bool left) {
            notes.push_back(NoteOf(start, start + length, key));
            isLeft.push_back(left);
        };
        for (int measure = 0; measure < 8; ++measure)
        {
            const int64_t start = measure * 4 * Quarter;
            // The right hand comes below middle C, and the left hand above it. A fixed limit fails here.
            const int shift = measure < 4 ? 0 : 12;
            for (const int key : {36, 43, 48})
            {
                add(start, 4 * Quarter, key + shift, true);
            }
            for (int beat = 0; beat < 4; ++beat)
            {
                add(start + beat * Quarter, Quarter, 57 + shift + beat * 2, false);
                add(start + beat * Quarter, Quarter, 64 + shift + beat * 2, false);
            }
        }
        const Song song{ContentWith(notes)};
        const std::vector<HandChoice> choices = SuggestHands(song);
        Assert::AreEqual(notes.size(), choices.size());
        for (const HandChoice& choice : choices)
        {
            const auto place = std::ranges::find(notes, choice.note) - notes.begin();
            Assert::IsTrue((choice.hand == Hand::Left) == isLeft[static_cast<size_t>(place)]);
        }
        SongContent single = song.Content();
        single.format = 0;
        const SongContent split = SplitIntoHands(Song{single}, choices, L"Rechts", L"Links\u00FC");
        Assert::AreEqual(1, split.format);
        const Song divided{split};
        Assert::AreEqual(notes.size(), divided.Notes().size());
        const std::vector<Part>& parts = divided.Parts().All();
        Assert::AreEqual<size_t>(2, parts.size());
        Assert::AreEqual(L"Rechts", parts[0].name.c_str());
        Assert::AreEqual(L"Links\u00FC", parts[1].name.c_str());
        Assert::AreEqual<ptrdiff_t>(std::ranges::count(isLeft, true),
                                    std::ranges::count(divided.Notes(), parts[1].track, &Note::track));
    }

    TEST_METHOD(SaysWhatIsUncertain)
    {
        // Far apart, and one that lies exactly between the hands.
        const Song song{
            ContentWith({NoteOf(0, Quarter, 36), NoteOf(0, Quarter, 84), NoteOf(Quarter, Quarter * 2, 60)})};
        const std::vector<HandChoice> choices = SuggestHands(song);
        Assert::IsFalse(choices[0].isUncertain || choices[1].isUncertain);
        Assert::IsTrue(choices[2].isUncertain);
        Assert::IsTrue(SuggestHands(Song{SongContent{}}).empty());
    }

    TEST_METHOD(SimplifiesChords)
    {
        std::vector<Note> notes;
        for (const int key : {36, 48, 52, 55, 60, 64, 72})
        {
            notes.push_back(NoteOf(0, Quarter, key));
        }
        // The same key in another track, which lasts longer.
        notes.push_back(NoteOf(0, Quarter * 2, 72, 1));
        notes.push_back(NoteOf(0, Quarter, 72, 1, DrumChannel));
        const Song song{ContentWith(notes, 2)};
        const auto left = [&song](int strength) {
            std::vector<Note> all = Song{ApplyChange(song, Simplify(song, strength)).content}.Notes();
            std::erase_if(all, [](const Note& note) { return note.channel == DrumChannel; });
            return all;
        };
        Assert::AreEqual<size_t>(7, left(1).size());
        Assert::AreEqual<size_t>(4, left(2).size());
        Assert::AreEqual<size_t>(3, left(3).size());
        const std::vector<Note> least = left(4);
        Assert::IsTrue(least == std::vector{NoteOf(0, Quarter, 36), NoteOf(0, Quarter * 2, 72, 1)});
        // The only tone in between that no other octave has.
        Assert::IsTrue(left(3) == std::vector{NoteOf(0, Quarter, 36), NoteOf(0, Quarter, 55),
                                              NoteOf(0, Quarter * 2, 72, 1)});
    }
};

} // namespace calloo::tests
