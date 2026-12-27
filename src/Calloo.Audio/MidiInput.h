#pragma once

#include <bitset>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "Live/LiveInput.h"

namespace calloo
{

// Gets what a keyboard sends, on a thread that Windows chooses.
class MidiReceiver
{
public:
    virtual ~MidiReceiver() = default;

    // A short message as Windows packs it. Must neither wait nor allocate.
    virtual void Receive(uint32_t packed) noexcept = 0;
};

enum class MidiPortState
{
    Closed,
    Open,
    // Another program uses the keyboard alone.
    InUse,
};

// The keyboards that Windows knows, or those of a test.
class MidiPort
{
public:
    virtual ~MidiPort() = default;

    [[nodiscard]] virtual std::vector<std::wstring> Names() const = 0;
    // Closed if the keyboard has just disappeared. receiver outlives the connection.
    [[nodiscard]] virtual MidiPortState Open(const std::wstring& name, MidiReceiver& receiver) = 0;
    // Afterwards, nothing arrives any more.
    virtual void Close() noexcept = 0;
};

// By WinMM, which exists in Windows 10 as well as in Windows 11.
[[nodiscard]] std::unique_ptr<MidiPort> CreateWindowsMidiPort();

// For any thread that may wait: some drivers need a while to open.
struct MidiInputState
{
    // All keyboards that are connected.
    std::vector<std::wstring> names;
    // The one that is chosen, or the first one. Empty if there is none.
    std::wstring used;
    MidiPortState port{};

    [[nodiscard]] bool operator==(const MidiInputState&) const = default;
};

// A keyboard with MIDI. Whatever it sends goes to the sound at once, in the form that LiveMessage describes.
// All functions apart from Receive belong to one thread.
class MidiInput : private MidiReceiver
{
public:
    using Send = std::function<void(const LiveMessage& message)>;

    // send must neither wait nor throw.
    MidiInput(std::unique_ptr<MidiPort> port, Send send);
    ~MidiInput();
    MidiInput(const MidiInput&) = delete;
    MidiInput& operator=(const MidiInput&) = delete;

    // Without a name, the first keyboard counts. One that is not connected is used as soon as it is.
    void Choose(std::wstring name);
    // Call it when something was plugged in or out.
    void Update();
    [[nodiscard]] const MidiInputState& State() const noexcept;

private:
    void Receive(uint32_t packed) noexcept override;
    void Close() noexcept;
    void ReleaseAll() noexcept;
    void Pass(const MidiMessage& message) noexcept;

    std::unique_ptr<MidiPort> m_port;
    Send m_send;
    std::wstring m_wanted;
    MidiInputState m_state;
    // Belong to the thread of the port while it is open.
    std::bitset<128> m_heldKeys;
    std::bitset<128> m_usedControllers;
};

} // namespace calloo
