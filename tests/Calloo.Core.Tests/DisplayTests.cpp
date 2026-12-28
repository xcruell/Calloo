#include <CppUnitTest.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>

#include "Display/FeedbackColors.h"
#include "Display/KeyLayout.h"
#include "Display/NoteNames.h"
#include "Display/NotePalette.h"
#include "MidiFile.h"
#include "Platform/StartFiles.h"

using Microsoft::VisualStudio::CppUnitTestFramework::Assert;

namespace calloo::tests
{

TEST_CLASS(DisplayTests)
{
public:
    TEST_METHOD(LaysOutWholePiano)
    {
        const KeyLayout layout{{}, 520};
        // 52 white keys without gaps.
        float left = 0;
        for (int key = LowestPianoKey; key <= HighestPianoKey; ++key)
        {
            const KeyLayout::Place place = layout.Of(key);
            if (!IsBlackKey(key))
            {
                Assert::AreEqual(left, place.left, 0.01f);
                Assert::AreEqual(10.0f, place.width, 0.01f);
                left += 10;
                continue;
            }
            // Black keys lie on the line between their neighbors and leave room for each other.
            Assert::IsTrue(place.left < left && place.left + place.width > left);
            Assert::IsTrue(place.left > layout.Of(key - 1).left && place.width < 10);
        }
        Assert::AreEqual(520.0f, left, 0.01f);
    }

    TEST_METHOD(NamesOctaves)
    {
        Assert::AreEqual(4, OctaveOf(60));
        Assert::AreEqual(3, OctaveOf(59));
        Assert::AreEqual(-1, OctaveOf(0));
        Assert::AreEqual(8, OctaveOf(HighestPianoKey));
    }

    TEST_METHOD(KeepsNotesVisibleInAllStyles)
    {
        // Large shapes need a contrast of 3.
        constexpr double ShapeContrast = 3;
        for (const slipway::ColorStyle& style : slipway::ColorStyles())
        {
            for (const bool isDark : {true, false})
            {
                const slipway::ColorPalette& colors = isDark ? style.dark : style.light;
                const NotePalette palette{colors.accent, isDark};
                for (int voice = 0; voice < 4; ++voice)
                {
                    for (const slipway::ColorValue color :
                         {palette.Of(voice).onWhiteKey, palette.Of(voice).onBlackKey})
                    {
                        const double contrast = slipway::Contrast(color, colors.windowBackground);
                        Assert::IsTrue(contrast >= ShapeContrast,
                                       std::format(L"{} {} voice {}: {:.2f}", style.id,
                                                   isDark ? L"dark" : L"light", voice, contrast)
                                           .c_str());
                    }
                }
                // Hands differ in brightness, also for those who do not see the colors.
                Assert::IsTrue(
                    slipway::Contrast(palette.Of(0).onWhiteKey, palette.Of(1).onWhiteKey) >= 1.7,
                    std::format(L"{} {}", style.id,
                                slipway::Contrast(palette.Of(0).onWhiteKey, palette.Of(1).onWhiteKey))
                        .c_str());
            }
        }
    }

    TEST_METHOD(KeepsFeedbackVisibleInAllStyles)
    {
        for (const slipway::ColorStyle& style : slipway::ColorStyles())
        {
            for (const bool isDark : {true, false})
            {
                const slipway::ColorPalette& palette = isDark ? style.dark : style.light;
                const slipway::ColorValue stage = slipway::Blend(palette.surface, palette.windowBackground);
                for (const Verdict verdict :
                     {Verdict::Right, Verdict::Early, Verdict::Late, Verdict::Wrong, Verdict::Missed})
                {
                    const double contrast = slipway::Contrast(FeedbackColors{isDark}.Of(verdict), stage);
                    Assert::IsTrue(contrast >= 3, std::format(L"{} {} {}: {:.2f}", style.id, isDark,
                                                              static_cast<int>(verdict), contrast)
                                                      .c_str());
                }
            }
        }
    }

    TEST_METHOD(FindsTheKeyBelowThePointer)
    {
        const KeyLayout layout{{}, 520};
        for (int key = LowestPianoKey; key <= HighestPianoKey; ++key)
        {
            const KeyLayout::Place place = layout.Of(key);
            const float middle = place.left + place.width / 2;
            const float depth = IsBlackKey(key) ? 0.3f : 0.9f;
            Assert::IsTrue(layout.KeyAt(middle, depth) == key);
        }
        // Below a black key, the white ones begin.
        const KeyLayout::Place black = layout.Of(61);
        Assert::IsTrue(layout.KeyAt(black.left + 0.5f, 0.9f) == 60);
        Assert::IsFalse(layout.KeyAt(100, -0.1f).has_value());
        Assert::IsFalse(layout.KeyAt(100, 1.1f).has_value());
        Assert::IsFalse(layout.KeyAt(-1, 0.9f).has_value());
    }

    TEST_METHOD(NamesNotes)
    {
        using enum NoteNaming;
        Assert::AreEqual(L"B", std::wstring{NameOf(71, false, International)}.c_str());
        Assert::AreEqual(L"Bb", std::wstring{NameOf(70, true, International)}.c_str());
        Assert::AreEqual(L"H", std::wstring{NameOf(71, true, German)}.c_str());
        Assert::AreEqual(L"B", std::wstring{NameOf(70, true, German)}.c_str());
        Assert::AreEqual(L"Ais", std::wstring{NameOf(70, false, German)}.c_str());
        Assert::AreEqual(L"Es", std::wstring{NameOf(3, true, German)}.c_str());
    }

    TEST_METHOD(ReadsFilesOfStart)
    {
        Assert::IsTrue(StartFiles(L"Calloo.exe").empty());
        Assert::IsTrue(std::vector<std::wstring>{L"C:\\Lieder\\Für Elise.mid", L"D:\\b.mid"} ==
                       StartFiles(L"\"C:\\x y\\Calloo.exe\" -- \"C:\\Lieder\\Für Elise.mid\" D:/a/../b.mid"));
        const std::filesystem::path here = std::filesystem::current_path();
        Assert::IsTrue(std::vector<std::wstring>{here / L"-odd.mid"} == StartFiles(L"Calloo.exe -odd.mid"));
    }
};

} // namespace calloo::tests
