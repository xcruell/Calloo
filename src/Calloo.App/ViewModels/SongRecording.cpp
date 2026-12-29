#include "pch.h"
#include "ViewModels/SongRecording.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Platform/PerformanceCounter.h"

namespace calloo
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Recording";

std::filesystem::path BackupFolder()
{
    return slipway::LocalDataDirectory(Identity) / L"recordings";
}

std::vector<Note> NotesOf(const Song& song, uint16_t track)
{
    std::vector<Note> notes;
    std::ranges::copy_if(song.Notes(), std::back_inserter(notes),
                         [track](const Note& note) { return note.track == track; });
    return notes;
}

} // namespace

SongRecording::SongRecording(PlaybackViewModel& playback, LivePlaying& live, SongEditing& editing,
                             const slipway::FileOperationService& files, slipway::Notices& notices,
                             slipway::ErrorReporter& errors)
    : m_playback{playback}, m_live{live}, m_editing{editing}, m_files{files}, m_notices{notices},
      m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_diskThread{[this] { m_errors.ReportCurrentException(L"Backup of a recording"); }}
{
    m_live.Listen([this](const LiveMessage& message) { Take(message); });
    m_playback.Listen({.stopped = [this] { Complete(); }, .jumped = [](int64_t) {}, .changed = [] {}});
}

bool SongRecording::IsRunning() const noexcept
{
    return m_recorder.has_value();
}

void SongRecording::Toggle()
{
    if (IsRunning())
    {
        Stop();
    }
    else
    {
        Start();
    }
}

void SongRecording::Stop()
{
    if (IsRunning())
    {
        m_playback.TogglePlaying();
    }
}

void SongRecording::Start()
{
    m_editing.EndTrying();
    // Whatever comes before does not belong to it.
    m_live.Deliver();
    static_cast<void>(m_live.HasLostSome());
    if (!m_playback.Record())
    {
        return;
    }
    const SongRef song = m_playback.ActiveRef()->editor.Current();
    m_startTime = m_playback.TimeAt(slipway::CurrentCounter());
    m_recorder.emplace(song->Tempo().TickAt(m_startTime), FreeChannel(song->Content()),
                       CurrentTexts().recording());
    m_backupPath = std::make_shared<std::wstring>();
    m_kept = 0;
    m_diskThread.Post([this, song, path = m_backupPath] {
        auto started = RecordingBackup::Start(BackupFolder(), song->Content());
        if (started.HasValue())
        {
            m_backup = std::move(started).Value();
            *path = m_backup->Path();
            return;
        }
        ShowLater([error = started.Error()] {
            return std::format(L"{} {}", CurrentTexts().notBackedUp(), error.Message());
        });
    });
}

void SongRecording::Take(const LiveMessage& message)
{
    if (!m_recorder)
    {
        return;
    }
    if (const std::optional<PlaybackPosition> heard = m_playback.HeardAt(message.counter))
    {
        const TempoMap& tempo = m_playback.Active()->score->Piece().Tempo();
        m_recorder->Take(message.message, tempo.TickAt(heard->time));
        Keep(m_recorder->Events());
    }
}

void SongRecording::Keep(std::span<const TrackEvent> events)
{
    if (events.size() == m_kept)
    {
        return;
    }
    const std::span<const TrackEvent> added = events.subspan(m_kept);
    m_kept = events.size();
    m_diskThread.Post([this, added = std::vector<TrackEvent>{added.begin(), added.end()}] {
        if (!m_backup)
        {
            return;
        }
        // If the disk is full, it stays with what is there.
        auto failed = wil::scope_exit([this] { m_backup.reset(); });
        m_backup->Append(added);
        failed.release();
    });
}

void SongRecording::Complete()
{
    if (!m_recorder)
    {
        return;
    }
    m_live.Deliver();
    OpenSong& song = *m_playback.ActiveRef();
    const TempoMap& tempo = song.score->Piece().Tempo();
    const bool hasNotes = m_recorder->HasNotes();
    Track track = m_recorder->Finish(tempo.TickAt(m_playback.TimeAt(slipway::CurrentCounter())));
    m_recorder.reset();
    Keep(track.events);
    m_diskThread.Post([this] { m_backup.reset(); });
    if (!hasNotes)
    {
        Remove({m_backupPath});
        m_notices.Show(CurrentTexts().nothingRecorded());
        return;
    }
    song.backups.push_back(m_backupPath);
    SongContent content = WithTrack(song.editor.Current()->Content(), std::move(track));
    const Song recorded{content};
    // Selected, so that they can be straightened at once.
    m_editing.Apply(std::move(content),
                    NotesOf(recorded, static_cast<uint16_t>(recorded.Content().tracks.size() - 1)));
    m_playback.JumpTo(m_startTime);
    if (m_live.HasLostSome())
    {
        m_notices.Show(CurrentTexts().partlyRecorded());
    }
}

void SongRecording::TidyUp()
{
    for (const OpenSongRef& song : m_playback.All().All())
    {
        if (!song->editor.HasUnsavedChanges() && !song->backups.empty())
        {
            Remove(std::exchange(song->backups, {}));
        }
    }
}

void SongRecording::Remove(std::vector<BackupPath> paths)
{
    m_diskThread.Post([this, paths = std::move(paths)] {
        std::vector<std::wstring> files;
        for (const BackupPath& path : paths)
        {
            // Empty if there never was a file.
            if (!path->empty())
            {
                files.push_back(*path);
            }
        }
        if (files.empty())
        {
            return;
        }
        const auto outcome = m_files.RecycleNow(files);
        if (outcome.error || outcome.needsPermanentDeletion)
        {
            // Nothing is lost. It is offered again at the next start.
            m_errors.Log(L"Backup of a recording", outcome.error
                                                       ? outcome.error->Message()
                                                       : L"There is no recycle bin for " + files[0]);
        }
    });
}

void SongRecording::Finish()
{
    std::promise<void> done;
    m_diskThread.Post([&done] { done.set_value(); });
    done.get_future().wait();
}

void SongRecording::ShowLater(std::function<std::wstring()> notice)
{
    slipway::PostToUiThread(m_dispatcher, [this, notice = std::move(notice)] {
        m_errors.Guard(ErrorContext, [&] { m_notices.Show(notice()); });
    });
}

void SongRecording::FindLeft(std::function<void(std::vector<LeftRecording> recordings)> found)
{
    m_diskThread.Post([this, found = std::move(found)] {
        std::vector<LeftRecording> recordings;
        for (const std::wstring& path : LeftRecordings(BackupFolder()))
        {
            const slipway::Result<LoadedSong> loaded = LoadMidi(path);
            if (loaded.HasValue())
            {
                recordings.push_back({path, loaded.Value().song});
            }
            else
            {
                m_errors.Log(L"Backup of a recording",
                             std::format(L"{}: {}", path, loaded.Error().Message()));
            }
        }
        if (!recordings.empty())
        {
            slipway::PostToUiThread(m_dispatcher, [this, found, recordings] {
                m_errors.Guard(ErrorContext, [&] { found(recordings); });
            });
        }
    });
}

void SongRecording::Restore(const std::vector<LeftRecording>& recordings)
{
    for (const LeftRecording& recording : recordings)
    {
        const auto song = std::make_shared<OpenSong>(slipway::NameIn(recording.path), recording.song,
                                                     OpenSong::Origin::Unsaved);
        song->backups.push_back(std::make_shared<std::wstring>(recording.path));
        m_playback.Show(song);
    }
}

void SongRecording::Discard(const std::vector<LeftRecording>& recordings)
{
    std::vector<BackupPath> paths;
    for (const LeftRecording& recording : recordings)
    {
        paths.push_back(std::make_shared<std::wstring>(recording.path));
    }
    Remove(std::move(paths));
}

} // namespace calloo
