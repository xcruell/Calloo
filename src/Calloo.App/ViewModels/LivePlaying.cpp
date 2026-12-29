#include "pch.h"
#include "ViewModels/LivePlaying.h"

#include "Language/Texts.h"
#include "Platform/ComputerKeys.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Platform/PerformanceCounter.h"

namespace calloo
{

namespace
{

constexpr const wchar_t* ErrorContext = L"MIDI keyboard";

} // namespace

LivePlaying::LivePlaying(UserSettings& settings, slipway::Notices& notices, slipway::ErrorReporter& errors)
    : m_settings{settings}, m_notices{notices}, m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_keys{[this](const MidiMessage& message) {
          m_live.Send(LiveSource::Screen, {message, slipway::CurrentCounter()});
      }},
      m_input{CreateWindowsMidiPort(),
              [this](const LiveMessage& message) { m_live.Send(LiveSource::Device, message); }},
      m_deviceThread{[this] { m_errors.ReportCurrentException(ErrorContext); }},
      m_deviceChanges{[this] { Ask([](MidiInput& input) { input.Update(); }); }},
      m_wait{CreateThreadpoolWait(&LivePlaying::AfterWait, this, nullptr)}
{
    THROW_LAST_ERROR_IF_NULL(m_wait);
    Disconnect();
    m_keys.SetOctave(m_settings.Current().live.octave);
    ChooseDevice(m_settings.Current().live.midiKeyboard);
    WaitForMore();
}

LiveInput& LivePlaying::Input() noexcept
{
    return m_live;
}

void LivePlaying::Listen(Listener listener)
{
    m_listeners.push_back(std::move(listener));
}

void LivePlaying::Connect(Listener played, std::function<void()> changed)
{
    m_played = std::move(played);
    m_changed = std::move(changed);
}

void LivePlaying::Disconnect()
{
    m_played = [](const LiveMessage&) {};
    m_changed = [] {};
}

void LivePlaying::WaitForMore()
{
    SetThreadpoolWait(m_wait.get(), m_live.HasPlayed(), nullptr);
}

void CALLBACK LivePlaying::AfterWait(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) noexcept
{
    const auto playing = static_cast<LivePlaying*>(context);
    slipway::PostToUiThread(playing->m_dispatcher, [playing] {
        playing->m_errors.Guard(ErrorContext, [&] {
            // Before it takes anything, so that nothing is missed in between.
            playing->WaitForMore();
            playing->Deliver();
        });
    });
}

void LivePlaying::Deliver()
{
    const std::vector<LiveMessage> played = m_live.TakePlayed();
    for (const LiveMessage& message : played)
    {
        const uint8_t kind = MessageKind(message.message.status);
        if (kind == MidiStatus::NoteOn || kind == MidiStatus::NoteOff)
        {
            m_held.set(message.message.first, kind == MidiStatus::NoteOn);
        }
        for (const Listener& listener : m_listeners)
        {
            listener(message);
        }
        m_played(message);
    }
    if (!played.empty())
    {
        m_changed();
    }
}

bool LivePlaying::HasLostSome() noexcept
{
    return m_live.HasLostSome();
}

const std::bitset<128>& LivePlaying::HeldKeys() const noexcept
{
    return m_held;
}

const MidiInputState& LivePlaying::Devices() const noexcept
{
    return m_devices;
}

void LivePlaying::ChooseDevice(const std::wstring& name)
{
    if (m_settings.Current().live.midiKeyboard != name)
    {
        m_settings.Change([&name](Settings& settings) { settings.live.midiKeyboard = name; });
    }
    Ask([name](MidiInput& input) { input.Choose(name); });
}

void LivePlaying::Ask(std::function<void(MidiInput& input)> work)
{
    m_deviceThread.Post([this, work = std::move(work)] {
        work(m_input);
        slipway::PostToUiThread(m_dispatcher, [this, state = m_input.State()] {
            m_errors.Guard(ErrorContext, [&] { ShowDevices(state); });
        });
    });
}

void LivePlaying::ShowDevices(MidiInputState state)
{
    const bool wasInUse = m_devices.port == MidiPortState::InUse && m_devices.used == state.used;
    m_devices = std::move(state);
    if (m_devices.port == MidiPortState::InUse && !wasInUse)
    {
        m_notices.Show(CurrentTexts().midiInUse(m_devices.used));
    }
    m_changed();
}

OnScreenKeyboard& LivePlaying::Keys() noexcept
{
    return m_keys;
}

bool LivePlaying::UsesComputerKeys() const noexcept
{
    return m_usesComputerKeys;
}

void LivePlaying::UseComputerKeys(bool isOn)
{
    m_keys.ReleaseAll();
    m_usesComputerKeys = isOn;
    ReadKeyTexts();
    m_changed();
}

void LivePlaying::SetOctave(int octave)
{
    m_keys.SetOctave(octave);
    ReadKeyTexts();
    m_settings.Change([this](Settings& settings) { settings.live.octave = m_keys.Octave(); });
    m_changed();
}

void LivePlaying::ReadKeyTexts()
{
    for (int key = 0; key < static_cast<int>(m_keyTexts.size()); ++key)
    {
        const uint32_t scanCode = m_keys.ScanCodeOf(key);
        m_keyTexts[key] = scanCode == 0 ? std::wstring{} : TextOnKey(scanCode);
    }
}

const std::array<std::wstring, 128>& LivePlaying::ComputerKeyTexts() const noexcept
{
    return m_keyTexts;
}

KeyRange LivePlaying::ComputerKeyRange() const noexcept
{
    KeyRange range{HighestPianoKey, LowestPianoKey};
    for (uint8_t key = 0; key < m_keyTexts.size(); ++key)
    {
        if (m_keys.ScanCodeOf(key) != 0)
        {
            range = {std::min(range.lowest, key), std::max(range.highest, key)};
        }
    }
    return range;
}

} // namespace calloo
