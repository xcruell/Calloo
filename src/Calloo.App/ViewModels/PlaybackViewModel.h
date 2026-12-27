#pragma once

#include "Composition/UserSettings.h"
#include "Midi/MidiReader.h"
#include "Player.h"
#include "Slipway.Core/Domain/TabList.h"
#include "Slipway.Core/Platform/Logger.h"
#include "Slipway/Composition/RecentFiles.h"
#include "Slipway/Controls/Notices.h"
#include "ViewModels/OpenSong.h"

namespace calloo
{

// The open songs, and the one that plays. Lives longer than the window. Use it only on the UI thread.
class PlaybackViewModel
{
public:
    PlaybackViewModel(UserSettings& settings, slipway::RecentFiles& recentFiles, slipway::Notices& notices,
                      slipway::Logger& logger, slipway::ErrorReporter& errors);
    PlaybackViewModel(const PlaybackViewModel&) = delete;
    PlaybackViewModel& operator=(const PlaybackViewModel&) = delete;

    // For a window. songsChanged runs whenever other tabs exist or another one is active, playbackChanged
    // when the music starts, stops or jumps.
    void Connect(std::function<void()> songsChanged, std::function<void()> playbackChanged);
    void Disconnect();

    [[nodiscard]] const slipway::TabList<OpenSongRef>& All() const noexcept;
    // Null if no song is open.
    [[nodiscard]] const OpenSong* Active() const noexcept;

    // Only while a song is open.
    [[nodiscard]] const OpenSongRef& ActiveRef() const;
    // Another state of the active song, while everything goes on.
    void ShowState(const SongRef& song);

    // Files that are already open only become active.
    // One after the other. The last one becomes the active song.
    winrt::fire_and_forget Open(std::vector<std::wstring> paths);
    void OpenExample();
    void Activate(size_t tab);
    void ActivateNeighbor(int distance);
    void Close(size_t tab);

    [[nodiscard]] bool IsPlaying() const noexcept;
    void TogglePlaying();
    // In the unit of the TempoMap of the active song.
    void JumpTo(int64_t time);
    void JumpBySeconds(double seconds);

    // These belong to the active song and do nothing without one.
    void SetSpeed(int percent);
    void ChangeSpeed(int difference);
    // Also turns it on.
    void SetLoop(const MeasureRange& range);
    // Without a range, the measure that plays.
    void ToggleLoop();
    void StartLoopHere();
    void EndLoopHere();
    void SetSwitches(const PartSwitches& switches);

    // The options of the loop or the metronome have changed in the settings.
    void ApplySettings();
    void ToggleMetronome();
    // Empty for the piano that Calloo brings along. Keeps the sound if the file cannot be used.
    winrt::fire_and_forget ChooseSound(std::wstring path);

    // The time to show at this moment of QueryPerformanceCounter. Also notices when the song is over.
    [[nodiscard]] int64_t TimeAt(int64_t counter);
    // Whether another time will follow.
    [[nodiscard]] bool IsMoving(int64_t counter) const noexcept;

private:
    [[nodiscard]] bool ActivateIfOpen(const std::wstring& path);
    // Both return what the user should know about the song.
    std::wstring Add(const std::wstring& path, LoadedSong loaded);
    [[nodiscard]] std::wstring NoticeOf(const OpenSong& song, const MidiRepairs& repairs) const;
    void ShowActive();
    // Another song takes its place. What was only tried does not wait for it.
    void LeaveActive();
    [[nodiscard]] int64_t CurrentMeasure();
    void SendLoop();
    void Stop();
    void OutputChanged(const OutputChange& change);

    UserSettings& m_settings;
    slipway::RecentFiles& m_recentFiles;
    slipway::Notices& m_notices;
    slipway::Logger& m_logger;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    std::function<void()> m_songsChanged;
    std::function<void()> m_playbackChanged;
    // Shown as soon as there is a window.
    std::vector<std::wstring> m_waitingNotices;
    slipway::TabList<OpenSongRef> m_songs;
    bool m_isPlaying{};
    // Shown until the audio thread has caught up.
    int64_t m_wantedTime{};
    OutputState m_output{OutputState::Starting};
    // For what the user should know about it. It plays in the audio thread.
    bool m_hasDrums{};
    // Counts the choices, because a large file may be ready later than a small one.
    int m_soundChoice{};
    // Empty only while this object is created. Last member: its thread uses the others.
    std::optional<Player> m_player;
};

} // namespace calloo
