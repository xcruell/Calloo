#include "MidiInput.h"

#include <algorithm>

#include "Slipway.Core/Platform/PerformanceCounter.h"

namespace calloo
{

namespace
{

constexpr uint8_t BankHigh = 0;
constexpr uint8_t BankLow = 32;
// Those from here on are commands and not values.
constexpr uint8_t FirstCommand = 120;
constexpr uint8_t AllSoundOff = 120;
constexpr uint8_t AllNotesOff = 123;

} // namespace

MidiInput::MidiInput(std::unique_ptr<MidiPort> port, Send send)
    : m_port{std::move(port)}, m_send{std::move(send)}
{
}

MidiInput::~MidiInput()
{
    Close();
}

void MidiInput::Choose(std::wstring name)
{
    m_wanted = std::move(name);
    Update();
}

void MidiInput::Update()
{
    m_state.names = m_port->Names();
    const auto isThere = [this](const std::wstring& name) {
        return std::ranges::find(m_state.names, name) != m_state.names.end();
    };
    std::wstring next = m_wanted;
    if (!isThere(m_wanted))
    {
        // Any keyboard is better than none until the chosen one is back.
        next = m_state.names.empty() ? std::wstring{} : m_state.names.front();
    }
    if (m_state.port == MidiPortState::Open && next == m_state.used)
    {
        return;
    }
    Close();
    m_state.used = next;
    if (!next.empty())
    {
        m_state.port = m_port->Open(next, *this);
    }
}

const MidiInputState& MidiInput::State() const noexcept
{
    return m_state;
}

void MidiInput::Receive(uint32_t packed) noexcept
{
    const MidiMessage message{static_cast<uint8_t>(packed), static_cast<uint8_t>(packed >> 8 & 0x7F),
                              static_cast<uint8_t>(packed >> 16 & 0x7F)};
    if (!IsChannelMessage(message.status))
    {
        // The clock and signs of life, many times a second.
        return;
    }
    // Some keyboards send on several channels. For whoever plays, it is one instrument.
    MidiMessage plain = message;
    plain.status = MessageKind(message.status);
    switch (plain.status)
    {
    case MidiStatus::NoteOn:
    case MidiStatus::NoteOff:
        if (message.second == 0)
        {
            plain.status = MidiStatus::NoteOff;
        }
        m_heldKeys.set(plain.first, plain.status == MidiStatus::NoteOn);
        Pass(plain);
        break;
    case MidiStatus::Controller:
        if (plain.first == AllSoundOff || plain.first >= AllNotesOff)
        {
            ReleaseAll();
        }
        else if (plain.first < FirstCommand && plain.first != BankHigh && plain.first != BankLow)
        {
            m_usedControllers.set(plain.first, plain.second != 0);
            Pass(plain);
        }
        break;
    case MidiStatus::PitchBend:
        Pass(plain);
        break;
    default:
        // The sound is chosen in Calloo, and it does not know pressure.
        break;
    }
}

void MidiInput::Close() noexcept
{
    if (m_state.port == MidiPortState::Open)
    {
        m_port->Close();
        // Whoever pulls out the plug may still hold a key.
        ReleaseAll();
    }
    m_state.port = MidiPortState::Closed;
}

void MidiInput::ReleaseAll() noexcept
{
    constexpr uint8_t SustainPedal = 64;
    constexpr uint8_t LastPedal = 69;
    for (uint8_t key = 0; key < m_heldKeys.size(); ++key)
    {
        if (m_heldKeys[key])
        {
            Pass({MidiStatus::NoteOff, key, 0});
        }
    }
    m_heldKeys.reset();
    for (uint8_t pedal = SustainPedal; pedal <= LastPedal; ++pedal)
    {
        if (m_usedControllers[pedal])
        {
            Pass({MidiStatus::Controller, pedal, 0});
        }
    }
    m_usedControllers.reset();
}

void MidiInput::Pass(const MidiMessage& message) noexcept
{
    m_send({message, slipway::CurrentCounter()});
}

} // namespace calloo
