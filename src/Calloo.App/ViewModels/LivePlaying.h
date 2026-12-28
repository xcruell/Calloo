#pragma once

#include <bitset>

#include "Composition/UserSettings.h"
#include "DeviceChanges.h"
#include "Live/OnScreenKeyboard.h"
#include "Midi/SongShape.h"
#include "MidiInput.h"
#include "Slipway.Core/Platform/ShellThread.h"
#include "Slipway/Controls/Notices.h"

namespace calloo
{

// Everything that the user plays: on a keyboard with MIDI, with the mouse and on the computer keyboard. The
// sound does not wait for it. Lives longer than the window. Use it only on the UI thread.
class LivePlaying
{
public:
    using Listener = std::function<void(const LiveMessage& message)>;

    LivePlaying(UserSettings& settings, slipway::Notices& notices, slipway::ErrorReporter& errors);
    LivePlaying(const LivePlaying&) = delete;
    LivePlaying& operator=(const LivePlaying&) = delete;

    // For the player.
    [[nodiscard]] LiveInput& Input() noexcept;

    // For those that live as long as this object. They come before the window.
    void Listen(Listener listener);
    // For a window. changed runs when other keys are held or another keyboard is used.
    void Connect(Listener played, std::function<void()> changed);
    void Disconnect();
    // Tells the listeners what was played until now. Also happens by itself.
    void Deliver();
    // Whether some of it is missing. Asking forgets it.
    [[nodiscard]] bool HasLostSome() noexcept;

    [[nodiscard]] const std::bitset<128>& HeldKeys() const noexcept;

    [[nodiscard]] const MidiInputState& Devices() const noexcept;
    void ChooseDevice(const std::wstring& name);

    // The mouse and the computer keys.
    [[nodiscard]] OnScreenKeyboard& Keys() noexcept;
    [[nodiscard]] bool UsesComputerKeys() const noexcept;
    void UseComputerKeys(bool isOn);
    void SetOctave(int octave);
    // What is written on the computer keys, by the key of the piano that they play.
    [[nodiscard]] const std::array<std::wstring, 128>& ComputerKeyTexts() const noexcept;
    // The keys that they reach.
    [[nodiscard]] KeyRange ComputerKeyRange() const noexcept;

private:
    static void CALLBACK AfterWait(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) noexcept;
    void WaitForMore();
    // Runs work with the keyboards on their thread, and shows what has become of it.
    void Ask(std::function<void(MidiInput& input)> work);
    void ShowDevices(MidiInputState state);
    void ReadKeyTexts();

    UserSettings& m_settings;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    LiveInput m_live;
    OnScreenKeyboard m_keys;
    std::vector<Listener> m_listeners;
    Listener m_played;
    std::function<void()> m_changed;
    std::bitset<128> m_held;
    MidiInputState m_devices;
    bool m_usesComputerKeys{};
    std::array<std::wstring, 128> m_keyTexts;
    // Belongs to the thread below, because some drivers take a while.
    MidiInput m_input;
    slipway::ShellThread m_deviceThread;
    DeviceChanges m_deviceChanges;
    // Last, because it ends the waiting before anything else goes.
    wil::unique_threadpool_wait m_wait;
};

} // namespace calloo
