#pragma once

#include <array>
#include <functional>
#include <map>
#include <optional>

#include "Midi/MidiMessage.h"

namespace calloo
{

// Makes a piano of the mouse and of the computer keyboard. Knows which of them holds which key, so that a key
// that two of them hold sounds until both have released it.
class OnScreenKeyboard
{
public:
    static constexpr int LowestOctave = 1;
    static constexpr int HighestOctave = 6;

    using Send = std::function<void(const MidiMessage& message)>;

    explicit OnScreenKeyboard(Send send);

    // A mouse button or finger is down on a key, or moves on to another one. Without a key, it is beside them.
    void Touch(uint32_t pointer, std::optional<int> key, uint8_t velocity);
    void Lift(uint32_t pointer);

    // Computer keys count by their place and not by their letter: the lower row starts with the C of the
    // octave, the upper one with the next C. Scan codes are those of Windows.
    [[nodiscard]] static bool IsPianoKey(uint32_t scanCode) noexcept;
    // Holding a computer key repeats it. Only the first time counts.
    void Press(uint32_t scanCode);
    void Release(uint32_t scanCode);
    // The number of the octave as in the names of the notes. Held keys end.
    void SetOctave(int octave);
    [[nodiscard]] int Octave() const noexcept;
    // The scan code for a key of the piano. The upper row counts where both have it. 0 without one.
    [[nodiscard]] uint32_t ScanCodeOf(int key) const noexcept;

    void ReleaseAll();

private:
    // Pointers and computer keys, told apart by their upper half.
    using Holder = uint64_t;

    void Hold(Holder holder, int key, uint8_t velocity);
    void LetGo(Holder holder);

    Send m_send;
    int m_octave{3};
    std::map<Holder, int> m_held;
};

} // namespace calloo
