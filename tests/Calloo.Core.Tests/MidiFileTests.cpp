#include <CppUnitTest.h>

#include <algorithm>
#include <fstream>
#include <future>
#include <random>
#include <thread>

#include "Midi/MidiCopy.h"
#include "Midi/MidiReader.h"
#include "Midi/MidiWriter.h"
#include "MidiFile.h"
#include "TestFolder.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;
using slipway::FileErrorKind;

namespace calloo::tests
{

namespace
{

const Bytes EndOfTrack{0x00, 0xFF, 0x2F, 0x00};

Bytes Joined(std::initializer_list<Bytes> parts)
{
    Bytes bytes;
    for (const Bytes& part : parts)
    {
        Append(bytes, part);
    }
    return bytes;
}

LoadedSong Read(const Bytes& bytes)
{
    slipway::Result<LoadedSong> result = ReadMidi(bytes, L"test.mid");
    Assert::IsTrue(result.HasValue(), L"The file should be readable");
    return std::move(result).Value();
}

void ExpectError(const Bytes& bytes, FileErrorKind kind)
{
    const auto result = ReadMidi(bytes, L"test.mid");
    Assert::IsFalse(result.HasValue());
    Assert::IsTrue(result.Error().kind == kind);
}

// With everything that Calloo does not show: names, lyrics, system exclusive messages, controllers and a
// part that is no track.
Bytes RichFile()
{
    const Bytes first = Joined({{0x00, 0xFF, 0x03, 0x05, 'P', 'i', 'a', 'n', 'o'},
                                {0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20},
                                {0x00, 0xFF, 0x58, 0x04, 0x03, 0x02, 0x18, 0x08},
                                {0x81, 0x40, 0xFF, 0x05, 0x02, 'l', 'a'},
                                EndOfTrack});
    const Bytes second = Joined({{0x00, 0xF0, 0x04, 0x43, 0x12, 0x00, 0xF7},
                                 {0x00, 0xC0, 0x05},
                                 {0x00, 0xB0, 0x40, 0x7F},
                                 {0x10, 0x90, 0x3C, 0x64},
                                 {0x20, 0xA0, 0x3C, 0x11},
                                 {0x05, 0xD0, 0x22},
                                 {0x05, 0xE0, 0x00, 0x50},
                                 {0x60, 0x80, 0x3C, 0x40},
                                 {0x83, 0x60, 0xFF, 0x2F, 0x00}});
    Bytes bytes = MidiFile(1, 480, {first, second});
    Append(bytes, Chunk("XFIH", {1, 2, 3}));
    return bytes;
}

// Returns how many of them could be read nevertheless.
size_t ReadDamagedFiles(unsigned seed, unsigned rounds)
{
    std::mt19937 random{seed};
    const Bytes original = RichFile();
    size_t readable = 0;
    for (unsigned round = 0; round < rounds; ++round)
    {
        Bytes bytes = original;
        for (int change = random() % 6; change >= 0; --change)
        {
            bytes[random() % bytes.size()] = static_cast<uint8_t>(random());
        }
        if (random() % 3 == 0)
        {
            bytes.resize(random() % bytes.size());
        }
        const auto result = ReadMidi(bytes, L"test.mid");
        if (!result.HasValue())
        {
            continue;
        }
        ++readable;
        const Song& song = *result.Value().song;
        Assert::IsTrue(std::ranges::all_of(song.Notes(), [&song](const Note& note) {
            return note.key < 128 && note.startTick <= note.endTick && note.endTick <= song.EndTick();
        }));
        // Whatever could be read can also be written and is the same then.
        Assert::IsTrue(song.Content() == Read(WriteMidi(song.Content())).song->Content());
    }
    return readable;
}

} // namespace

TEST_CLASS(MidiFileTests)
{
public:
    TEST_METHOD(ReadsNotesOfFormat0)
    {
        const LoadedSong loaded =
            Read(MidiFile(0, 96, {Joined({{0x00, 0x90, 0x3C, 0x40}, {0x60, 0x80, 0x3C, 0x00}, EndOfTrack})}));
        Assert::IsFalse(loaded.repairs.IsAny());
        Assert::AreEqual<size_t>(1, loaded.song->Notes().size());
        const Note expected{
            .startTick = 0, .endTick = 96, .key = 60, .velocity = 64, .channel = 0, .track = 0};
        Assert::IsTrue(expected == loaded.song->Notes()[0]);
    }

    TEST_METHOD(FollowsRunningStatusAndVelocityZero)
    {
        // The second and third message leave out the status. The third releases the key.
        const LoadedSong loaded = Read(MidiFile(0, 96,
                                                {Joined({{0x00, 0x93, 0x3C, 0x40},
                                                         {0x10, 0x40, 0x41},
                                                         {0x10, 0x3C, 0x00},
                                                         {0x10, 0x40, 0x00},
                                                         EndOfTrack})}));
        Assert::IsFalse(loaded.repairs.IsAny());
        const auto& notes = loaded.song->Notes();
        Assert::AreEqual<size_t>(2, notes.size());
        Assert::AreEqual<int64_t>(32, notes[0].endTick);
        Assert::AreEqual<int64_t>(48, notes[1].endTick);
        Assert::AreEqual<int>(3, notes[1].channel);
    }

    TEST_METHOD(EndsNoteWhenItsKeyIsStruckAgain)
    {
        const LoadedSong loaded = Read(MidiFile(
            0, 96, {Joined({{0x00, 0x90, 0x3C, 0x40}, {0x10, 0x3C, 0x50}, {0x10, 0x3C, 0x00}, EndOfTrack})}));
        const auto& notes = loaded.song->Notes();
        Assert::AreEqual<size_t>(2, notes.size());
        Assert::AreEqual<int64_t>(16, notes[0].endTick);
        Assert::AreEqual<int64_t>(16, notes[1].startTick);
    }

    TEST_METHOD(KeepsEverythingWhenWritten)
    {
        const SongContent before = Read(RichFile()).song->Content();
        Assert::AreEqual<size_t>(1, before.unknownChunks.size());
        const Bytes written = WriteMidi(before);
        const LoadedSong again = Read(written);
        Assert::IsFalse(again.repairs.IsAny());
        Assert::IsTrue(before == again.song->Content());
        // This file already looks the way Calloo writes.
        Assert::IsTrue(RichFile() == written);
    }

    TEST_METHOD(WritesLongPauses)
    {
        for (const int64_t tick : {0ll, 127ll, 128ll, 16383ll, 16384ll, 2097151ll, 2097152ll, 268435455ll})
        {
            const SongContent content{
                .tracks = {
                    {.events = {{.tick = tick, .status = 0x90, .first = 60, .second = 1}}, .endTick = tick}}};
            Assert::IsTrue(content == Read(WriteMidi(content)).song->Content());
        }
    }

    TEST_METHOD(RejectsWhatIsNoMidi)
    {
        ExpectError({}, FileErrorKind::Damaged);
        ExpectError({'M', 'T', 'h', 'd'}, FileErrorKind::Damaged);
        ExpectError(Bytes(1000, 0x55), FileErrorKind::Damaged);
        // No tracks, and no ticks in a quarter.
        ExpectError(MidiFile(1, 480, {}), FileErrorKind::Damaged);
        ExpectError(MidiFile(0, 0, {EndOfTrack}), FileErrorKind::Damaged);
        ExpectError(MidiFile(0, 0xE700, {EndOfTrack}), FileErrorKind::Damaged);
    }

    TEST_METHOD(RejectsFormat2)
    {
        ExpectError(MidiFile(2, 480, {EndOfTrack}), FileErrorKind::Unsupported);
    }

    TEST_METHOD(AcceptsSongWithoutNotes)
    {
        const LoadedSong loaded = Read(MidiFile(0, 480, {EndOfTrack}));
        Assert::IsFalse(loaded.repairs.IsAny());
        Assert::IsTrue(loaded.song->Notes().empty());
        Assert::AreEqual<int64_t>(0, loaded.song->EndTick());
    }

    TEST_METHOD(ReportsNoteWithoutEnd)
    {
        const LoadedSong loaded =
            Read(MidiFile(0, 96, {Joined({{0x00, 0x90, 0x3C, 0x40}, {0x60, 0xFF, 0x2F, 0x00}})}));
        Assert::IsTrue(MidiRepairs{.unfinishedNotes = 1} == loaded.repairs);
        Assert::AreEqual<int64_t>(96, loaded.song->Notes()[0].endTick);
    }

    TEST_METHOD(RepairsWrongTrackLength)
    {
        const Bytes track = Joined({{0x00, 0x90, 0x3C, 0x40}, {0x60, 0x3C, 0x00}, EndOfTrack});
        for (const uint8_t length : {uint8_t{3}, uint8_t{200}})
        {
            Bytes bytes = MidiFile(1, 96, {track, track});
            bytes[14 + 7] = length;
            const LoadedSong loaded = Read(bytes);
            Assert::IsTrue(MidiRepairs{.wrongTrackLengths = 1} == loaded.repairs);
            Assert::AreEqual<size_t>(2, loaded.song->Notes().size());
        }
    }

    TEST_METHOD(KeepsBeginningOfCutOffFile)
    {
        Bytes bytes = MidiFile(
            1, 96, {Joined({{0x00, 0x90, 0x3C, 0x40}, {0x60, 0x3C, 0x00}, {0x00, 0x40, 0x40}}), EndOfTrack});
        // Ends within the first track.
        bytes.resize(14 + 8 + 8);
        const LoadedSong loaded = Read(bytes);
        Assert::AreEqual<size_t>(1, loaded.song->Notes().size());
        Assert::AreEqual<size_t>(1, loaded.repairs.cutOffTracks);
        Assert::AreEqual<size_t>(1, loaded.repairs.missingTracks);
    }

    TEST_METHOD(SurvivesDamagedFiles)
    {
        constexpr int RoundCount = 60000;
        const unsigned threadCount = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
        std::vector<std::future<size_t>> results;
        for (unsigned thread = 0; thread < threadCount; ++thread)
        {
            // Always the same numbers, so that a failure can be repeated.
            results.push_back(std::async(std::launch::async, ReadDamagedFiles, 20261226 + thread,
                                         RoundCount / threadCount));
        }
        size_t readable = 0;
        for (std::future<size_t>& result : results)
        {
            readable += result.get();
        }
        Assert::IsTrue(readable > 1000, L"Hardly any file got past the header");
    }

    TEST_METHOD(LoadsFileAndReportsMissingOne)
    {
        const TestFolder folder;
        const std::filesystem::path path = folder.Path() / L"Lied mit Ümläuten 曲.mid";
        const Bytes bytes = RichFile();
        std::ofstream{path, std::ios::binary}.write(reinterpret_cast<const char*>(bytes.data()),
                                                    static_cast<std::streamsize>(bytes.size()));
        Assert::IsTrue(LoadMidi(path.wstring()).HasValue());
        const auto missing = LoadMidi((folder.Path() / L"missing.mid").wstring());
        Assert::IsFalse(missing.HasValue());
        Assert::IsTrue(missing.Error().kind == FileErrorKind::NotFound);
    }

    TEST_METHOD(SavesCopiesBesideTheOriginal)
    {
        const TestFolder folder;
        const std::filesystem::path original = folder.Path() / L"Lied (2).mid";
        std::ofstream{original} << "original";
        const SongContent content = Read(RichFile()).song->Content();
        for (const wchar_t* name : {L"Lied (2) (Calloo).mid", L"Lied (2) (Calloo 2).mid"})
        {
            const auto saved = SaveMidiCopy(content, original.wstring());
            Assert::IsTrue(saved.HasValue());
            Assert::AreEqual((folder.Path() / name).c_str(), saved.Value().path.c_str());
            Assert::IsTrue(content == LoadMidi(saved.Value().path).Value().song->Content());
        }
        // A copy of a copy only counts on.
        const auto third = SaveMidiCopy(content, (folder.Path() / L"Lied (2) (Calloo 2).mid").wstring());
        Assert::AreEqual((folder.Path() / L"Lied (2) (Calloo 3).mid").c_str(), third.Value().path.c_str());
        std::string untouched;
        std::ifstream{original} >> untouched;
        Assert::AreEqual("original", untouched.c_str());
    }

    TEST_METHOD(DoesNotReplaceAChangedCopy)
    {
        const TestFolder folder;
        const SongContent content = Read(RichFile()).song->Content();
        const SavedMidi first = SaveMidiCopy(content, (folder.Path() / L"a.mid").wstring()).Value();
        Assert::IsTrue(SaveMidi(content, first.path, first.file.stamp).HasValue());
        std::ofstream{first.path} << "somebody else";
        const auto second = SaveMidi(content, first.path, first.file.stamp);
        Assert::IsTrue(second.Error().kind == FileErrorKind::AlreadyExists);
    }
};

} // namespace calloo::tests
