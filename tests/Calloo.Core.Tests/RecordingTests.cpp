#include <CppUnitTest.h>

#include <algorithm>
#include <fstream>
#include <span>

#include "Editing/NoteActions.h"
#include "Live/LiveInput.h"
#include "Live/OnScreenKeyboard.h"
#include "Midi/MidiReader.h"
#include "Midi/MidiWriter.h"
#include "MidiFile.h"
#include "Recording/Recorder.h"
#include "Recording/RecordingBackup.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

constexpr MidiMessage Strike(uint8_t key, uint8_t velocity = 90)
{
    return {MidiStatus::NoteOn, key, velocity};
}

constexpr MidiMessage Lift(uint8_t key)
{
    return {MidiStatus::NoteOff, key, 0};
}

std::vector<PlannedNote> NotesOf(const Track& track)
{
    std::vector<PlannedNote> notes;
    const Song song{SongContent{.tracks = {track}}};
    for (const Note& note : song.Notes())
    {
        notes.push_back({note.startTick, note.endTick, note.key});
    }
    return notes;
}

bool AreSame(const std::vector<PlannedNote>& first, const std::vector<PlannedNote>& second)
{
    return std::ranges::equal(first, second, [](const PlannedNote& a, const PlannedNote& b) {
        return a.start == b.start && a.end == b.end && a.key == b.key;
    });
}

// Notes down what the keyboard sends: the key, or its negative when it is released.
struct Keyboard
{
    std::vector<int> sent;
    OnScreenKeyboard keys{[this](const MidiMessage& message) {
        sent.push_back(message.status == MidiStatus::NoteOn ? message.first : -message.first);
    }};
};

constexpr uint32_t PlaceOfY = 0x2C;
constexpr uint32_t PlaceOfComma = 0x33;
constexpr uint32_t PlaceOfQ = 0x10;

} // namespace

TEST_CLASS(RecordingTests)
{
public:
    TEST_METHOD(RecordsNotesPedalAndVelocity)
    {
        Recorder recorder{480, 3, L"Aufnahme"};
        recorder.Take(Strike(60, 77), 500);
        recorder.Take({MidiStatus::Controller, 64, 127}, 510);
        recorder.Take(Lift(60), 700);
        recorder.Take({MidiStatus::Controller, 64, 0}, 800);
        const Track track = recorder.Finish(1000);
        const std::vector<TrackEvent> expected{TrackNameEvent(L"Aufnahme"),
                                               {500, 0x93, 60, 77, {}},
                                               {510, 0xB3, 64, 127, {}},
                                               {700, 0x83, 60, 0, {}},
                                               {800, 0xB3, 64, 0, {}}};
        Assert::IsTrue(expected == track.events);
        Assert::AreEqual<int64_t>(1000, track.endTick);
    }

    TEST_METHOD(BeginsWithKeysHeldWhileItCountsIn)
    {
        Recorder recorder{480, 0, L""};
        // Only a try.
        recorder.Take(Strike(50), 480);
        recorder.Take(Lift(50), 480);
        Assert::IsFalse(recorder.HasNotes());
        recorder.Take(Strike(60), 480);
        Assert::IsTrue(recorder.HasNotes());
        recorder.Take(Strike(64), 490);
        recorder.Take(Lift(60), 600);
        Assert::IsTrue(AreSame({{480, 600, 60}, {490, 700, 64}}, NotesOf(recorder.Finish(700))));
    }

    TEST_METHOD(LeavesNothingHeld)
    {
        Recorder recorder{0, 0, L""};
        recorder.Take(Strike(60), 10);
        // The same key again, on another keyboard, and a release that comes in the same moment.
        recorder.Take(Strike(60), 50);
        recorder.Take(Strike(62), 60);
        recorder.Take(Lift(62), 60);
        recorder.Take({MidiStatus::Controller, 64, 100}, 70);
        // The time of a message may be a little earlier than that of the one before.
        recorder.Take(Lift(99), 65);
        const Track track = recorder.Finish(90);
        Assert::IsTrue(AreSame({{10, 50, 60}, {50, 90, 60}, {60, 61, 62}}, NotesOf(track)));
        Assert::IsTrue(std::ranges::is_sorted(track.events, {}, &TrackEvent::tick));
        Assert::IsTrue(track.events.back() == TrackEvent{90, MidiStatus::Controller, 64, 0, {}});
    }

    TEST_METHOD(ChoosesChannelThatNobodyUses)
    {
        SongContent content;
        for (uint8_t channel = 0; channel < 9; ++channel)
        {
            content.tracks.push_back(
                {.events = {{.status = static_cast<uint8_t>(MidiStatus::NoteOn | channel)}}});
        }
        Assert::AreEqual<int>(10, FreeChannel(content), L"The drums stay free");
        Assert::AreEqual<int>(0, FreeChannel({}));
    }

    TEST_METHOD(CreatesSongToRecord)
    {
        const Song song{CreateSong({.tempo = 90, .beats = 3})};
        Assert::AreEqual<int64_t>(960 * 3, song.Meter().SizeAt(0).length);
        Assert::AreEqual(3, song.Meter().SizeAt(0).beats);
        Assert::AreEqual(60.0, song.Tempo().Seconds(song.Tempo().TimeAt(960 * 90)), 0.001);
        Assert::IsTrue(ReadMidi(WriteMidi(song.Content()), L"").Value().song->Content() == song.Content());
    }

    TEST_METHOD(KeepsRecordingInFileWhileItGoesOn)
    {
        const TestFolder folder;
        const auto place = folder.Path() / L"Recordings";
        Assert::IsTrue(LeftRecordings(place).empty(), L"There is no folder yet");
        const SongContent song = CreateSong({});
        Recorder recorder{0, 0, L"Aufnahme"};
        auto started = RecordingBackup::Start(place, song);
        Assert::IsTrue(started.HasValue());
        RecordingBackup backup = std::move(started).Value();
        backup.Append(recorder.Events());
        recorder.Take(Strike(60), 100);
        backup.Append(std::span{recorder.Events()}.subspan(1));
        recorder.Take(Lift(60), 300);
        recorder.Take(Strike(64), 400);
        backup.Append(std::span{recorder.Events()}.subspan(2));
        // As after a crash: nothing was finished, and the file is still open.
        const std::vector<std::wstring> left = LeftRecordings(place);
        Assert::AreEqual<size_t>(1, left.size());
        const auto loaded = LoadMidi(left.front());
        Assert::IsTrue(loaded.HasValue());
        const SongContent& content = loaded.Value().song->Content();
        Assert::AreEqual<size_t>(2, content.tracks.size());
        Assert::IsTrue(song.tracks.front() == content.tracks.front());
        Assert::IsTrue(recorder.Events() == content.tracks.back().events);
        // A second one in the same second gets another name.
        const auto second = RecordingBackup::Start(place, song);
        Assert::AreEqual<size_t>(2, LeftRecordings(place).size());
        Assert::AreNotEqual(backup.Path(), second.Value().Path());
    }

    TEST_METHOD(ReportsFolderThatCannotBeCreated)
    {
        const TestFolder folder;
        const auto file = folder.Path() / L"file";
        std::ofstream{file} << "in the way";
        Assert::IsFalse(RecordingBackup::Start(file / L"Recordings", CreateSong({})).HasValue());
    }

    TEST_METHOD(StraightensToTheGrid)
    {
        const SongRef song = MakeSong({{470, 700, 60}, {130, 200, 62}, {1910, 1950, 64}});
        const NoteChange whole = Straighten(song->Meter(), song->Notes(), 240);
        std::vector<int64_t> starts;
        std::ranges::transform(whole.added, std::back_inserter(starts), &Note::startTick);
        Assert::IsTrue(std::vector<int64_t>{240, 480, 1920} == starts);
        Assert::AreEqual<int64_t>(710, whole.added[1].endTick, L"The length stays");
    }

    TEST_METHOD(PlaysWithComputerKeys)
    {
        Keyboard keyboard;
        keyboard.keys.Press(PlaceOfY);
        keyboard.keys.Press(PlaceOfY);
        keyboard.keys.Press(PlaceOfQ);
        // The same key of the piano, one row below.
        keyboard.keys.Press(PlaceOfComma);
        keyboard.keys.Release(PlaceOfQ);
        Assert::IsTrue(std::vector<int>{48, 60} == keyboard.sent, L"One of the two still holds it");
        keyboard.keys.Release(PlaceOfComma);
        keyboard.keys.SetOctave(4);
        keyboard.keys.Press(PlaceOfY);
        Assert::IsTrue(std::vector<int>{48, 60, -60, -48, 60} == keyboard.sent);
        constexpr uint32_t PlaceOfA = 0x1E;
        Assert::IsFalse(OnScreenKeyboard::IsPianoKey(PlaceOfA));
        keyboard.keys.SetOctave(99);
        Assert::AreEqual(OnScreenKeyboard::HighestOctave, keyboard.keys.Octave());
        for (int key = 0; key < 128; ++key)
        {
            if (const uint32_t code = keyboard.keys.ScanCodeOf(key))
            {
                keyboard.sent.clear();
                keyboard.keys.Press(code);
                keyboard.keys.Release(code);
                Assert::IsTrue(std::vector<int>{key, -key} == keyboard.sent);
            }
        }
    }

    TEST_METHOD(PlaysWithTheMouse)
    {
        Keyboard keyboard;
        keyboard.keys.Touch(1, 60, 80);
        keyboard.keys.Touch(1, 60, 80);
        keyboard.keys.Touch(1, 62, 80);
        keyboard.keys.Touch(2, 62, 80);
        keyboard.keys.Touch(1, std::nullopt, 80);
        keyboard.keys.Lift(1);
        Assert::IsTrue(std::vector<int>{60, -60, 62} == keyboard.sent);
        keyboard.keys.ReleaseAll();
        Assert::IsTrue(std::vector<int>{60, -60, 62, -62} == keyboard.sent);
    }

    TEST_METHOD(HandsLiveMessagesToSoundAndScreen)
    {
        LiveInput live;
        live.Send(LiveSource::Screen, {Strike(60), 20});
        live.Send(LiveSource::Device, {Strike(64), 10});
        Assert::AreEqual(WAIT_OBJECT_0, WaitForSingleObject(live.HasPlayed(), 0));
        Assert::AreEqual(WAIT_OBJECT_0, WaitForSingleObject(live.WakesSound().get(), 0));
        const std::vector<LiveMessage> played = live.TakePlayed();
        Assert::AreEqual<size_t>(2, played.size());
        Assert::AreEqual<int>(64, played.front().message.first, L"By time");
        Assert::IsTrue(live.NextToPlay().has_value() && live.NextToPlay().has_value());
        Assert::IsFalse(live.NextToPlay().has_value());
        Assert::IsFalse(live.HasLostSome());
        for (int count = 0; count < 9000; ++count)
        {
            live.Send(LiveSource::Device, {Strike(60), count});
        }
        Assert::IsTrue(live.HasLostSome());
        Assert::IsFalse(live.HasLostSome());
    }
};

} // namespace calloo::tests
