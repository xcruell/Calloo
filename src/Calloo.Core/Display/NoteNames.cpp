#include "Display/NoteNames.h"

#include <array>

namespace calloo
{

namespace
{

using Names = std::array<std::wstring_view, 12>;

constexpr Names InternationalSharps{L"C",  L"C#", L"D",  L"D#", L"E",  L"F",
                                    L"F#", L"G",  L"G#", L"A",  L"A#", L"B"};
constexpr Names InternationalFlats{L"C",  L"Db", L"D",  L"Eb", L"E",  L"F",
                                   L"Gb", L"G",  L"Ab", L"A",  L"Bb", L"B"};
constexpr Names GermanSharps{L"C",   L"Cis", L"D",   L"Dis", L"E",   L"F",
                             L"Fis", L"G",   L"Gis", L"A",   L"Ais", L"H"};
constexpr Names GermanFlats{L"C", L"Des", L"D", L"Es", L"E", L"F", L"Ges", L"G", L"As", L"A", L"B", L"H"};

} // namespace

std::wstring_view NameOf(int key, bool usesFlats, NoteNaming naming) noexcept
{
    const bool isGerman = naming == NoteNaming::German;
    const Names& names = usesFlats ? (isGerman ? GermanFlats : InternationalFlats)
                                   : (isGerman ? GermanSharps : InternationalSharps);
    return names[static_cast<size_t>(key % 12)];
}

} // namespace calloo
