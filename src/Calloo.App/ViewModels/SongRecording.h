#pragma once

#include "Recording/Recorder.h"
#include "Recording/RecordingBackup.h"
#include "Slipway.Core/Operations/FileOperationService.h"
#include "ViewModels/LivePlaying.h"
#include "ViewModels/SongEditing.h"

namespace calloo
{

// A recording that was not saved, because Calloo ended too early.
struct LeftRecording
{
    std::wstring path;
    SongRef song;
};

// Records what the user plays as a new track of the active song. A copy on the disk grows with it, and stays
// until the song is saved or the user does not want it. Use it only on the UI thread.
class SongRecording
{
public:
    SongRecording(PlaybackViewModel& playback, LivePlaying& live, SongEditing& editing,
                  const slipway::FileOperationService& files, slipway::Notices& notices,
                  slipway::ErrorReporter& errors);
    SongRecording(const SongRecording&) = delete;
    SongRecording& operator=(const SongRecording&) = delete;

    [[nodiscard]] bool IsRunning() const noexcept;
    // Goes on where the song is. Needs an active song. Stopping the music in any way ends the recording.
    void Toggle();
    void Stop();

    // Removes the copies of songs that are saved by now.
    void TidyUp();
    // Waits until nothing is left to do. The program is about to end.
    void Finish();

    // Looks once at the start of the program. found does not run if there are none.
    void FindLeft(std::function<void(std::vector<LeftRecording> recordings)> found);
    void Restore(const std::vector<LeftRecording>& recordings);
    // To the recycle bin.
    void Discard(const std::vector<LeftRecording>& recordings);

private:
    void Start();
    void Take(const LiveMessage& message);
    void Keep(std::span<const TrackEvent> events);
    // The music has stopped.
    void Complete();
    void Remove(std::vector<BackupPath> paths);
    void ShowLater(std::function<std::wstring()> notice);

    PlaybackViewModel& m_playback;
    LivePlaying& m_live;
    SongEditing& m_editing;
    const slipway::FileOperationService& m_files;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    std::optional<Recorder> m_recorder;
    // In the unit of the TempoMap.
    int64_t m_startTime{};
    // How many events of the recorder are on their way to the disk.
    size_t m_kept{};
    BackupPath m_backupPath;
    // Belongs to the thread below, so that a slow disk disturbs nobody.
    std::optional<RecordingBackup> m_backup;
    // Last member: it uses the others.
    slipway::ShellThread m_diskThread;
};

} // namespace calloo
