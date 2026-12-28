#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <numbers>
#include <random>
#include <vector>

#include <Windows.h>
#include <CppUnitTest.h>
#include <wil/resource.h>

#include "Limiter.h"
#include "SoundFontFile.h"
#include "Synthesizer.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

namespace
{

constexpr int FrameRate = 48000;

// One of those that Calloo brings along.
SoundFontRef LoadShipped(const wchar_t* name)
{
    // This file lies in tests\Calloo.Audio.Tests.
    const auto path = std::filesystem::path{__FILEW__}.parent_path() / L"../../assets/soundfonts" / name;
    const auto loaded = SoundFont::Load(path.lexically_normal().wstring());
    Assert::IsTrue(loaded.HasValue(), name);
    return loaded.Value();
}

// A synthesizer with the piano that Calloo brings along.
struct Piano
{
    Piano()
    {
        font = LoadShipped(L"upright-piano-kw.sf2");
        sound.SetFrameRate(FrameRate);
        sound.Use(font.get());
    }

    SoundFontRef font;
    Synthesizer sound;
};

float Loudness(Synthesizer& sound, double seconds)
{
    std::vector<float> samples(static_cast<size_t>(seconds * FrameRate) * 2);
    sound.Render(samples);
    double sum = 0;
    for (const float sample : samples)
    {
        Assert::IsTrue(std::isfinite(sample));
        sum += double{sample} * sample;
    }
    return static_cast<float>(std::sqrt(sum / static_cast<double>(samples.size())));
}

constexpr float Silence = 1e-4f;

} // namespace

TEST_CLASS(SoundTests)
{
public:
    TEST_METHOD(SoundsAndFallsSilentAgain)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        Assert::AreEqual(0.0f, Loudness(sound, 0.1));
        sound.Send({MidiStatus::NoteOn, 60, 100});
        Assert::IsTrue(Loudness(sound, 0.3) > 0.01f);
        sound.Send({MidiStatus::NoteOff, 60, 0});
        (void)Loudness(sound, 2);
        Assert::IsTrue(Loudness(sound, 0.1) < Silence);
    }

    TEST_METHOD(HoldsSoundWithPedal)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        sound.Send({MidiStatus::Controller, 64, 127});
        sound.Send({MidiStatus::NoteOn, 48, 100});
        (void)Loudness(sound, 0.2);
        sound.Send({MidiStatus::NoteOff, 48, 0});
        (void)Loudness(sound, 1);
        Assert::IsTrue(Loudness(sound, 0.2) > 0.005f, L"The pedal is still down");
        sound.Send({MidiStatus::Controller, 64, 0});
        (void)Loudness(sound, 2);
        Assert::IsTrue(Loudness(sound, 0.1) < Silence);
    }

    TEST_METHOD(KeepsLiveNotesWhenTheSongStops)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        sound.SendLive({MidiStatus::NoteOn, 48, 100});
        (void)Loudness(sound, 0.2);
        sound.ReleaseAll();
        sound.ResetChannels();
        (void)Loudness(sound, 1);
        Assert::IsTrue(Loudness(sound, 0.2) > 0.005f, L"The user still holds the key");
        sound.SendLive({MidiStatus::NoteOff, 48, 0});
        (void)Loudness(sound, 2);
        Assert::IsTrue(Loudness(sound, 0.1) < Silence);
    }

    TEST_METHOD(ReleasesKeysAndPedals)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        for (uint8_t channel = 0; channel < 9; ++channel)
        {
            sound.Send({static_cast<uint8_t>(MidiStatus::Controller | channel), 64, 127});
            sound.Send({static_cast<uint8_t>(MidiStatus::NoteOn | channel),
                        static_cast<uint8_t>(40 + channel), 100});
        }
        Assert::IsTrue(Loudness(sound, 0.2) > 0.01f);
        sound.ReleaseAll();
        (void)Loudness(sound, 2);
        Assert::IsTrue(Loudness(sound, 0.1) < Silence);
    }

    TEST_METHOD(PlaysMissingInstrumentAsPianoButNoDrums)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        Assert::IsFalse(piano.font->HasDrums());
        sound.Send({MidiStatus::Program | 3, 73, 0});
        sound.Send({MidiStatus::NoteOn | 3, 60, 100});
        Assert::IsTrue(Loudness(sound, 0.2) > 0.01f);
        sound.ReleaseAll();
        (void)Loudness(sound, 2);
        sound.Send({MidiStatus::NoteOn | 9, 38, 100});
        Assert::IsTrue(Loudness(sound, 0.2) < Silence);
    }

    TEST_METHOD(TakesDrumsFromTheSecondSoundFont)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        const SoundFontRef drums = LoadShipped(L"fluid-drums.sf2");
        Assert::IsTrue(drums->HasDrums());
        sound.UseDrums(drums.get());
        // Bass drum, snare drum, closed cymbal, crash cymbal. As loud as the piano, more or less.
        sound.Send({MidiStatus::NoteOn, 60, 100});
        const float pianoLoudness = Loudness(sound, 0.2);
        sound.ReleaseAll();
        (void)Loudness(sound, 2);
        for (const uint8_t key : std::initializer_list<uint8_t>{36, 38, 42, 49})
        {
            sound.Send({MidiStatus::NoteOn | 9, key, 100});
            const float loudness = Loudness(sound, 0.2);
            Assert::IsTrue(loudness > pianoLoudness / 8 && loudness < pianoLoudness * 4,
                           std::format(L"{}: {} {}", key, loudness, pianoLoudness).c_str());
            sound.Send({MidiStatus::NoteOff | 9, key, 0});
            (void)Loudness(sound, 6);
        }
        // Another sound for the piano does not end them.
        sound.Send({MidiStatus::NoteOn | 9, 49, 100});
        sound.Use(nullptr);
        Assert::IsTrue(Loudness(sound, 0.2) > Silence);
        sound.UseDrums(nullptr);
        (void)Loudness(sound, 0.1);
        Assert::IsTrue(Loudness(sound, 0.1) < Silence);
    }

    TEST_METHOD(SurvivesMoreNotesThanVoices)
    {
        Piano piano;
        Synthesizer& sound = piano.sound;
        for (int round = 0; round < 20; ++round)
        {
            for (uint8_t key = 0; key < 128; ++key)
            {
                sound.Send({MidiStatus::NoteOn, key, 127});
            }
            (void)Loudness(sound, 0.01);
            sound.ReleaseAll();
        }
        (void)Loudness(sound, 3);
        Assert::IsTrue(Loudness(sound, 0.1) < Silence);
    }

    TEST_METHOD(ReportsWhatIsNoSoundFont)
    {
        const auto missing = SoundFont::Load(L"C:\\This file does not exist.sf2");
        Assert::IsTrue(missing.Error().kind == slipway::FileErrorKind::NotFound);
        // Any other file.
        const auto damaged = SoundFont::Load(__FILEW__);
        Assert::IsTrue(damaged.Error().kind == slipway::FileErrorKind::Damaged);
        Synthesizer sound;
        Assert::AreEqual(0.0f, Loudness(sound, 0.1), L"Without instruments, it is silent");
    }

    TEST_METHOD(ReadsSmallSoundFontAndRejectsPackedOne)
    {
        const auto font = SoundFont::Read(SoundFontFile(), L"small.sf2");
        Assert::IsTrue(font.HasValue());
        Synthesizer sound;
        sound.Use(font.Value().get());
        sound.Send({MidiStatus::NoteOn, 60, 100});
        Assert::IsTrue(Loudness(sound, 0.1) > 0.01f);

        constexpr uint16_t PackedSample = 0x10;
        const auto packed = SoundFont::Read(SoundFontFile(PackedSample), L"packed.sf3");
        Assert::IsTrue(packed.Error().kind == slipway::FileErrorKind::Unsupported);
    }

    TEST_METHOD(SurvivesDamagedSoundFonts)
    {
        const std::vector<std::byte> original = SoundFontFile();
        // The samples come first and are any numbers anyway.
        const size_t tables = original.size() - TablesSize;
        std::mt19937 random{3};
        size_t readable = 0;
        for (int round = 0; round < 20'000; ++round)
        {
            std::vector<std::byte> bytes = original;
            for (int change = random() % 4; change >= 0; --change)
            {
                const size_t place = random() % 8 == 0 ? random() % 64 : tables + random() % TablesSize;
                bytes[place] = static_cast<std::byte>(random() % 3 == 0 ? 0xFF : random());
            }
            if (random() % 10 == 0)
            {
                bytes.resize(random() % bytes.size());
            }
            const auto font = SoundFont::Read(bytes, L"damaged.sf2");
            if (!font.HasValue())
            {
                continue;
            }
            ++readable;
            Synthesizer sound;
            sound.Use(font.Value().get());
            for (const uint8_t key : std::initializer_list<uint8_t>{0, 60, 127})
            {
                sound.Send({MidiStatus::NoteOn, key, 100});
            }
            (void)Loudness(sound, 0.02);
            sound.ReleaseAll();
            (void)Loudness(sound, 0.02);
        }
        Assert::IsTrue(readable > 1000 && readable < 19'000, std::to_wstring(readable).c_str());
    }

    TEST_METHOD(ChangesSoundWithoutJump)
    {
        const auto first = SoundFont::Read(SoundFontFile(), L"first.sf2");
        const auto second = SoundFont::Read(SoundFontFile(), L"second.sf2");
        Synthesizer sound;
        sound.Use(first.Value().get());
        sound.Send({MidiStatus::NoteOn, 60, 100});
        std::vector<float> samples(9'600);
        sound.Render(std::span{samples}.first(4'800));
        sound.Use(second.Value().get());
        sound.Render(std::span{samples}.subspan(4'800));
        float largestStep = 0;
        for (size_t index = 2; index < samples.size(); ++index)
        {
            largestStep = std::max(largestStep, std::abs(samples[index] - samples[index - 2]));
        }
        Assert::IsTrue(largestStep < 0.05f, std::to_wstring(largestStep).c_str());
        Assert::AreEqual(0.0f, samples.back(), L"The note ends with its instrument");
    }

    TEST_METHOD(LimitsLoudChordsWithoutJumps)
    {
        Limiter limiter;
        std::vector<float> samples(size_t{FrameRate} * 2);
        // Quiet, then suddenly four times too loud, then quiet again.
        for (size_t frame = 0; frame < samples.size() / 2; ++frame)
        {
            const float volume = frame > 10000 && frame < 20000 ? 4.0f : 0.25f;
            const auto angle = static_cast<float>(frame) * 2 * std::numbers::pi_v<float> * 220 / FrameRate;
            samples[frame * 2] = volume * std::sin(angle);
            samples[frame * 2 + 1] = -samples[frame * 2];
        }
        const std::vector<float> before = samples;
        // In blocks as the device asks for them.
        for (size_t start = 0; start < samples.size(); start += 882)
        {
            limiter.Process(std::span{samples}.subspan(start, std::min<size_t>(882, samples.size() - start)));
        }
        Assert::IsTrue(
            std::ranges::all_of(samples, [](float sample) { return std::abs(sample) <= 0.9801f; }));
        // What is not too loud only comes later.
        for (size_t index = 0; index < 10000; ++index)
        {
            Assert::AreEqual(before[index], samples[index + Limiter::Delay * 2], 1e-6f);
        }
        // Within the second, the full volume is back.
        Assert::AreEqual(before[90000], samples[90000 + Limiter::Delay * 2], 0.01f);
    }

    TEST_METHOD(NeverExceedsCeiling)
    {
        Limiter limiter;
        std::mt19937 random{7};
        std::uniform_real_distribution<float> loud{-9, 9};
        std::vector<float> samples(200'000);
        for (float& sample : samples)
        {
            sample = random() % 50 == 0 ? loud(random) : 0.1f;
        }
        limiter.Process(samples);
        Assert::IsTrue(
            std::ranges::all_of(samples, [](float sample) { return std::abs(sample) <= 0.9801f; }));
    }
};

} // namespace calloo::tests
