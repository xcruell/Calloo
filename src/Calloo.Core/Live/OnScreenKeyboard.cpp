#include "Live/OnScreenKeyboard.h"

#include <algorithm>
#include <span>

namespace calloo
{

namespace
{

// From C on, one semitone after the other. 0 where a piano has no black key.
// Z S X D C V G B H N J M , L . ; /
constexpr std::array<uint32_t, 17> LowerRow{0x2C, 0x1F, 0x2D, 0x20, 0x2E, 0x2F, 0x22, 0x30, 0x23,
                                            0x31, 0x24, 0x32, 0x33, 0x26, 0x34, 0x27, 0x35};
// Q 2 W 3 E R 5 T 6 Y 7 U I 9 O 0 P [ = ]
constexpr std::array<uint32_t, 20> UpperRow{0x10, 0x03, 0x11, 0x04, 0x12, 0x13, 0x06, 0x14, 0x07, 0x15,
                                            0x08, 0x16, 0x17, 0x0A, 0x18, 0x0B, 0x19, 0x1A, 0x0D, 0x1B};
constexpr int KeysPerOctave = 12;
constexpr uint8_t ComputerVelocity = 90;
constexpr uint64_t ComputerHolder = 1ull << 32;

std::optional<int> PlaceIn(std::span<const uint32_t> row, uint32_t scanCode) noexcept
{
    const auto found = std::ranges::find(row, scanCode);
    return found == row.end() ? std::nullopt : std::optional{static_cast<int>(found - row.begin())};
}

// In semitones above the C where the lower row starts.
std::optional<int> DistanceOf(uint32_t scanCode) noexcept
{
    if (const std::optional<int> lower = PlaceIn(LowerRow, scanCode))
    {
        return lower;
    }
    const std::optional<int> upper = PlaceIn(UpperRow, scanCode);
    return upper ? std::optional{*upper + KeysPerOctave} : std::nullopt;
}

} // namespace

OnScreenKeyboard::OnScreenKeyboard(Send send) : m_send{std::move(send)} {}

void OnScreenKeyboard::Touch(uint32_t pointer, std::optional<int> key, uint8_t velocity)
{
    if (key)
    {
        Hold(pointer, *key, velocity);
    }
    else
    {
        LetGo(pointer);
    }
}

void OnScreenKeyboard::Lift(uint32_t pointer)
{
    LetGo(pointer);
}

bool OnScreenKeyboard::IsPianoKey(uint32_t scanCode) noexcept
{
    return DistanceOf(scanCode).has_value();
}

void OnScreenKeyboard::Press(uint32_t scanCode)
{
    if (const std::optional<int> distance = DistanceOf(scanCode))
    {
        Hold(ComputerHolder | scanCode, (m_octave + 1) * KeysPerOctave + *distance, ComputerVelocity);
    }
}

void OnScreenKeyboard::Release(uint32_t scanCode)
{
    LetGo(ComputerHolder | scanCode);
}

void OnScreenKeyboard::SetOctave(int octave)
{
    ReleaseAll();
    m_octave = std::clamp(octave, LowestOctave, HighestOctave);
}

int OnScreenKeyboard::Octave() const noexcept
{
    return m_octave;
}

uint32_t OnScreenKeyboard::ScanCodeOf(int key) const noexcept
{
    const int distance = key - (m_octave + 1) * KeysPerOctave;
    if (distance < 0)
    {
        return 0;
    }
    const auto upper = static_cast<size_t>(distance - KeysPerOctave);
    if (distance >= KeysPerOctave && upper < UpperRow.size())
    {
        return UpperRow[upper];
    }
    const auto lower = static_cast<size_t>(distance);
    return lower < LowerRow.size() ? LowerRow[lower] : 0;
}

void OnScreenKeyboard::ReleaseAll()
{
    while (!m_held.empty())
    {
        LetGo(m_held.begin()->first);
    }
}

void OnScreenKeyboard::Hold(Holder holder, int key, uint8_t velocity)
{
    if (const auto held = m_held.find(holder); held != m_held.end() && held->second == key)
    {
        return;
    }
    LetGo(holder);
    const bool isDown = std::ranges::any_of(m_held, [key](const auto& held) { return held.second == key; });
    m_held.emplace(holder, key);
    if (!isDown)
    {
        m_send({MidiStatus::NoteOn, static_cast<uint8_t>(key), velocity});
    }
}

void OnScreenKeyboard::LetGo(Holder holder)
{
    const auto held = m_held.find(holder);
    if (held == m_held.end())
    {
        return;
    }
    const int key = held->second;
    m_held.erase(held);
    if (std::ranges::none_of(m_held, [key](const auto& other) { return other.second == key; }))
    {
        m_send({MidiStatus::NoteOff, static_cast<uint8_t>(key), 0});
    }
}

} // namespace calloo
