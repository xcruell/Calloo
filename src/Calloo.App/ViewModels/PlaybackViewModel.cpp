#include "pch.h"
#include "ViewModels/PlaybackViewModel.h"

#include "Language/Texts.h"
#include "Slipway.Core/Domain/FolderPath.h"
#include "Slipway.Core/Platform/ProgramFolders.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Audio/AudioOutput.h"
#include "Slipway.Core/Platform/PerformanceCounter.h"

namespace calloo
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Playback";

std::filesystem::path ShippedPiano()
{
    return slipway::ProgramDirectory() / L"soundfonts" / L"upright-piano-kw.sf2";
}

std::filesystem::path ShippedDrums()
{
    return slipway::ProgramDirectory() / L"soundfonts" / L"fluid-drums.sf2";
}

std::filesystem::path ShippedExample()
{
    return slipway::ProgramDirectory() / L"songs" / L"bach-prelude-c-major.mid";
}

// Loading a file may throw as well. Everything that is cleaned up on the way belongs to the UI thread, so the
// exception waits for it.
template <typename Load> auto LoadHere(const std::wstring& path, Load load)
{
    std::packaged_task<decltype(load(path))()> task{[&] { return load(path); }};
    auto outcome = task.get_future().share();
    task();
    return outcome;
}

std::wstring ReasonOf(const slipway::FileError& error)
{
    switch (error.kind)
    {
    case slipway::FileErrorKind::Damaged:
        return std::wstring{CurrentTexts().notMidi()};
    case slipway::FileErrorKind::Unsupported:
        return std::wstring{CurrentTexts().unsupportedMidi()};
    default:
        return error.Message();
    }
}

void AddLine(std::wstring& text, const std::wstring& line)
{
    if (!text.empty() && !line.empty())
    {
        text += L'\n';
    }
    text += line;
}

} // namespace

PlaybackViewModel::PlaybackViewModel(UserSettings& settings, slipway::RecentFiles& recentFiles,
                                     slipway::Notices& notices, slipway::Logger& logger,
                                     slipway::ErrorReporter& errors, LiveInput& live)
    : m_settings{settings}, m_recentFiles{recentFiles}, m_notices{notices}, m_logger{logger},
      m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()}
{
    Disconnect();
    m_player.emplace(
        live,
        [this](const slipway::OutputChange& change) {
            slipway::PostToUiThread(m_dispatcher, [this, change] {
                m_errors.Guard(ErrorContext, [&] { OutputChanged(change); });
            });
        },
        [this] {
            m_errors.ReportCurrentException(L"Sound");
            // Nobody takes orders any more.
            slipway::PostToUiThread(m_dispatcher, [this] {
                m_errors.Guard(ErrorContext, [&] {
                    m_player.reset();
                    HasStopped();
                });
            });
        });
    // Also the first sound if the user has another one: a large file takes a while, or may be gone.
    const auto load = [this](const std::filesystem::path& file, void (Player::*use)(SoundFontRef),
                             const wchar_t* missing) {
        const slipway::Result<SoundFontRef> font = SoundFont::Load(file.wstring());
        if (font.HasValue())
        {
            ((*m_player).*use)(font.Value());
            return;
        }
        m_errors.Log(L"SoundFont", font.Error().path);
        m_waitingNotices.push_back(std::format(L"{} {}", missing, font.Error().Message()));
    };
    load(ShippedPiano(), &Player::SetSound, CurrentTexts().soundMissing());
    load(ShippedDrums(), &Player::SetDrums, CurrentTexts().drumsMissing());
    ApplySettings();
}

void PlaybackViewModel::Connect(std::function<void()> songsChanged, std::function<void()> playbackChanged)
{
    m_songsChanged = std::move(songsChanged);
    m_playbackChanged = std::move(playbackChanged);
    for (const std::wstring& notice : std::exchange(m_waitingNotices, {}))
    {
        m_notices.Show(notice);
    }
    if (const std::wstring& own = m_settings.Current().soundFont; m_soundChoice == 0 && !own.empty())
    {
        ChooseSound(own);
    }
}

void PlaybackViewModel::Disconnect()
{
    m_songsChanged = [] {};
    m_playbackChanged = [] {};
}

void PlaybackViewModel::Listen(Listener listener)
{
    m_listeners.push_back(std::move(listener));
}

const slipway::TabList<OpenSongRef>& PlaybackViewModel::All() const noexcept
{
    return m_songs;
}

const OpenSong* PlaybackViewModel::Active() const noexcept
{
    return m_songs.All().empty() ? nullptr : m_songs.Active().get();
}

const OpenSongRef& PlaybackViewModel::ActiveRef() const
{
    return m_songs.Active();
}

winrt::fire_and_forget PlaybackViewModel::Open(std::vector<std::wstring> paths)
{
    try
    {
        std::wstring notices;
        const winrt::apartment_context uiThread;
        for (const std::wstring& path : paths)
        {
            if (ActivateIfOpen(path))
            {
                continue;
            }
            const auto work = m_notices.ShowWork(CurrentTexts().opening(slipway::NameIn(path)), {});
            co_await winrt::resume_background();
            const auto outcome = LoadHere(path, LoadMidi);
            co_await uiThread;
            const slipway::Result<LoadedSong>& result = outcome.get();
            AddLine(notices, result.HasValue()
                                 ? Add(path, result.Value())
                                 : std::format(L"{} {}", CurrentTexts().notOpened(slipway::NameIn(path)),
                                               ReasonOf(result.Error())));
        }
        // A new notice takes the place of the one before, so all of them have to be one.
        if (!notices.empty())
        {
            m_notices.Show(notices);
        }
    }
    catch (...)
    {
        m_errors.ReportCurrentException(L"Open song");
    }
}

void PlaybackViewModel::OpenExample()
{
    Open({ShippedExample().wstring()});
}

bool PlaybackViewModel::ActivateIfOpen(const std::wstring& path)
{
    const auto open = std::ranges::find_if(
        m_songs.All(), [&path](const OpenSongRef& song) { return slipway::IsSamePath(song->path, path); });
    if (open == m_songs.All().end())
    {
        return false;
    }
    Activate(static_cast<size_t>(open - m_songs.All().begin()));
    return true;
}

std::wstring PlaybackViewModel::Add(const std::wstring& path, LoadedSong loaded)
{
    const bool isExample = path == ShippedExample();
    const auto song = std::make_shared<OpenSong>(
        path, loaded.song, isExample ? OpenSong::Origin::Program : OpenSong::Origin::File);
    Show(song);
    if (!isExample)
    {
        m_recentFiles.Add(path);
    }
    return NoticeOf(*song, loaded.repairs);
}

void PlaybackViewModel::Show(const OpenSongRef& song)
{
    LeaveActive();
    m_songs.Add(song);
    m_songs.Activate(song);
    ShowActive();
}

std::wstring PlaybackViewModel::NoticeOf(const OpenSong& song, const MidiRepairs& repairs) const
{
    const Texts& texts = CurrentTexts();
    std::wstring found;
    const auto add = [&found](const Phrase<1>& phrase, size_t count) {
        if (count > 0)
        {
            found += (found.empty() ? L"" : L", ") + phrase(count);
        }
    };
    add(texts.unfinishedNotes, repairs.unfinishedNotes);
    add(texts.wrongTrackLengths, repairs.wrongTrackLengths);
    add(texts.cutOffTracks, repairs.cutOffTracks);
    add(texts.missingTracks, repairs.missingTracks);
    return found.empty() ? std::wstring{} : std::wstring{texts.repaired(song.name, found)};
}

void PlaybackViewModel::Activate(size_t tab)
{
    const std::optional<OpenSongRef> song = m_songs.At(tab);
    THROW_HR_IF(E_INVALIDARG, !song);
    if (song->get() == Active())
    {
        // Choosing a tab also leaves the settings.
        m_songsChanged();
        return;
    }
    LeaveActive();
    m_songs.Activate(*song);
    ShowActive();
}

void PlaybackViewModel::ActivateNeighbor(int distance)
{
    Activate(m_songs.IndexOf(distance > 0 ? m_songs.Next() : m_songs.Previous()).value());
}

void PlaybackViewModel::Close(size_t tab)
{
    const std::optional<OpenSongRef> song = m_songs.At(tab);
    THROW_HR_IF(E_INVALIDARG, !song);
    const bool wasActive = song->get() == Active();
    if (wasActive)
    {
        Stop();
    }
    m_songs.Remove(*song);
    if (wasActive)
    {
        ShowActive();
        return;
    }
    m_songsChanged();
}

void PlaybackViewModel::LeaveActive()
{
    Stop();
    if (const OpenSong* song = Active(); song && &song->score->Piece() != song->editor.Current().get())
    {
        m_songs.Active()->Show(song->editor.Current());
    }
}

void PlaybackViewModel::ShowActive()
{
    const OpenSong* song = Active();
    m_wantedTime = song ? song->time : 0;
    if (m_player)
    {
        m_player->SetScore(song ? song->score : nullptr, m_wantedTime);
        if (song)
        {
            m_player->SetSpeed(song->speed);
            m_ownParts.reset();
            SendMuted();
            SendLoop();
        }
    }
    TellChanged();
    m_songsChanged();
    m_playbackChanged();
}

void PlaybackViewModel::ShowState(const SongRef& song)
{
    m_wantedTime = TimeAt(slipway::CurrentCounter());
    OpenSong& active = *m_songs.Active();
    active.Show(song);
    if (m_player)
    {
        m_player->ExchangeScore(active.score);
        // Until the listeners know the parts of the new state.
        m_ownParts.reset();
        SendMuted();
    }
    TellChanged();
    m_songsChanged();
}

bool PlaybackViewModel::IsPlaying() const noexcept
{
    return m_isPlaying;
}

void PlaybackViewModel::TogglePlaying()
{
    if (!Active() || !m_player)
    {
        return;
    }
    if (m_isPlaying)
    {
        Stop();
        return;
    }
    if (!CanPlay())
    {
        return;
    }
    m_wantedTime = TimeAt(slipway::CurrentCounter());
    if (m_wantedTime >= Active()->score->EndTime())
    {
        m_wantedTime = 0;
    }
    m_player->Play();
    m_isPlaying = true;
    m_playbackChanged();
}

bool PlaybackViewModel::CanPlay()
{
    if (m_output != slipway::OutputState::NoDevice && m_output != slipway::OutputState::InUse)
    {
        return true;
    }
    m_notices.Show(m_output == slipway::OutputState::NoDevice ? CurrentTexts().noDevice()
                                                              : CurrentTexts().deviceInUse());
    // Any order makes the output look for a device again.
    m_player->Pause();
    return false;
}

bool PlaybackViewModel::Record()
{
    if (!Active() || !m_player || !CanPlay())
    {
        return false;
    }
    Stop();
    m_player->SetOpenEnd(true);
    m_player->Play();
    m_isRecording = true;
    m_isPlaying = true;
    m_playbackChanged();
    return true;
}

bool PlaybackViewModel::IsRecording() const noexcept
{
    return m_isRecording;
}

void PlaybackViewModel::HasStopped()
{
    m_isPlaying = false;
    if (std::exchange(m_isRecording, false) && m_player)
    {
        m_player->SetOpenEnd(false);
    }
    for (const Listener& listener : m_listeners)
    {
        listener.stopped();
    }
    m_playbackChanged();
}

void PlaybackViewModel::Stop()
{
    if (!Active() || !m_player)
    {
        return;
    }
    m_wantedTime = TimeAt(slipway::CurrentCounter());
    m_songs.Active()->time = m_wantedTime;
    if (m_isPlaying)
    {
        m_player->Pause();
        HasStopped();
    }
}

void PlaybackViewModel::JumpTo(int64_t time)
{
    if (Active() && m_player)
    {
        if (m_isRecording)
        {
            // A recording has no gaps.
            Stop();
        }
        m_wantedTime = std::clamp<int64_t>(time, 0, Active()->score->EndTime());
        m_player->JumpTo(m_wantedTime);
        for (const Listener& listener : m_listeners)
        {
            listener.jumped(m_wantedTime);
        }
        m_playbackChanged();
    }
}

void PlaybackViewModel::JumpBySeconds(double seconds)
{
    if (const OpenSong* song = Active())
    {
        JumpTo(TimeAt(slipway::CurrentCounter()) + song->score->Piece().Tempo().FromSeconds(seconds));
    }
}

void PlaybackViewModel::SetSpeed(int percent)
{
    if (Active() && m_player)
    {
        m_songs.Active()->speed = std::clamp(percent, SlowestSpeed, FastestSpeed);
        m_player->SetSpeed(m_songs.Active()->speed);
        m_playbackChanged();
    }
}

void PlaybackViewModel::ChangeSpeed(int difference)
{
    if (const OpenSong* song = Active())
    {
        SetSpeed(song->speed + difference);
    }
}

int64_t PlaybackViewModel::CurrentMeasure()
{
    const int64_t time = TimeAt(slipway::CurrentCounter());
    return Active()->MeasureAt(time);
}

void PlaybackViewModel::SetLoop(const MeasureRange& range)
{
    if (Active())
    {
        m_songs.Active()->loop = range;
        m_songs.Active()->isLooping = true;
        SendLoop();
        m_playbackChanged();
    }
}

void PlaybackViewModel::ToggleLoop()
{
    const OpenSong* song = Active();
    if (!song)
    {
        return;
    }
    if (!song->loop)
    {
        const int64_t measure = CurrentMeasure();
        SetLoop({measure, measure});
        return;
    }
    m_songs.Active()->isLooping = !song->isLooping;
    SendLoop();
    m_playbackChanged();
}

void PlaybackViewModel::StartLoopHere()
{
    if (const OpenSong* song = Active())
    {
        const int64_t measure = CurrentMeasure();
        SetLoop({measure, song->loop ? std::max(song->loop->last, measure) : measure});
    }
}

void PlaybackViewModel::EndLoopHere()
{
    if (const OpenSong* song = Active())
    {
        const int64_t measure = CurrentMeasure();
        SetLoop({song->loop ? std::min(song->loop->first, measure) : measure, measure});
    }
}

void PlaybackViewModel::SendLoop()
{
    if (Active() && m_player)
    {
        m_player->SetLoop(CurrentLoop());
    }
}

Loop PlaybackViewModel::CurrentLoop() const
{
    const OpenSong* song = Active();
    Loop loop;
    if (song && song->isLooping && song->loop)
    {
        const Song& piece = song->score->Piece();
        const LoopSettings& settings = m_settings.Current().loop;
        loop.startTime = piece.Tempo().TimeAt(piece.Meter().StartOf(song->loop->first));
        loop.endTime = std::min(piece.Tempo().TimeAt(piece.Meter().StartOf(song->loop->last + 1)),
                                song->score->EndTime());
        loop.speedStep = settings.getsFaster ? settings.speedStep : 0;
        loop.targetSpeed = settings.targetSpeed;
    }
    return loop;
}

void PlaybackViewModel::SetSwitches(const PartSwitches& switches)
{
    if (Active() && m_player)
    {
        m_songs.Active()->switches = switches;
        SendMuted();
        TellChanged();
        m_playbackChanged();
    }
}

void PlaybackViewModel::SendMuted()
{
    m_player->SetMuted(Active()->switches.Muted() | m_ownParts);
}

void PlaybackViewModel::TellChanged()
{
    for (const Listener& listener : m_listeners)
    {
        listener.changed();
    }
}

void PlaybackViewModel::Practice(const PartSet& own, std::shared_ptr<const std::vector<int64_t>> halts)
{
    if (m_player && Active())
    {
        m_ownParts = own;
        SendMuted();
        m_player->SetHalts(std::move(halts));
    }
}

void PlaybackViewModel::Pass(int64_t halt)
{
    if (m_player)
    {
        m_player->Pass(halt);
    }
}

void PlaybackViewModel::ApplySettings()
{
    if (m_player)
    {
        m_player->SetMetronome(m_settings.Current().metronome);
        SendLoop();
        m_playbackChanged();
    }
}

void PlaybackViewModel::ToggleMetronome()
{
    m_settings.Change([](Settings& settings) { settings.metronome.isOn = !settings.metronome.isOn; });
    ApplySettings();
}

winrt::fire_and_forget PlaybackViewModel::ChooseSound(std::wstring path)
{
    try
    {
        const int choice = ++m_soundChoice;
        const std::wstring file = path.empty() ? ShippedPiano().wstring() : path;
        const auto work = m_notices.ShowWork(CurrentTexts().opening(slipway::NameIn(file)), {});
        const winrt::apartment_context uiThread;
        co_await winrt::resume_background();
        const auto outcome = LoadHere(file, SoundFont::Load);
        co_await uiThread;
        const slipway::Result<SoundFontRef>& font = outcome.get();
        if (choice != m_soundChoice || !m_player)
        {
            co_return;
        }
        if (!font.HasValue())
        {
            const auto& error = font.Error();
            m_errors.Log(L"SoundFont", error.path);
            const bool isUnreadable = error.kind == slipway::FileErrorKind::Damaged ||
                                      error.kind == slipway::FileErrorKind::Unsupported;
            m_notices.Show(std::format(L"{} {}", CurrentTexts().soundNotUsed(slipway::NameIn(file)),
                                       isUnreadable ? CurrentTexts().notSoundFont() : error.Message()));
            co_return;
        }
        m_player->SetSound(font.Value());
        if (m_settings.Current().soundFont != path)
        {
            m_settings.Change([&path](Settings& settings) { settings.soundFont = path; });
        }
    }
    catch (...)
    {
        m_errors.ReportCurrentException(L"SoundFont");
    }
}

int64_t PlaybackViewModel::TimeAt(int64_t counter)
{
    if (!m_player || !m_player->IsUpToDate(counter))
    {
        return m_wantedTime;
    }
    const PlaybackPosition position = m_player->At(counter);
    if (!Active() || position.score != Active()->score.get())
    {
        return m_wantedTime;
    }
    m_wantedTime = position.time;
    if (m_player->HasFollowedAll(counter))
    {
        // A loop may have changed it.
        m_songs.Active()->speed = position.speedPercent;
    }
    if (m_isPlaying && !position.isRunning)
    {
        HasStopped();
    }
    return m_wantedTime;
}

std::optional<PlaybackPosition> PlaybackViewModel::HeardAt(int64_t counter) const
{
    const int64_t heard = counter - SoundDelay();
    if (m_player && Active() && m_player->IsUpToDate(heard))
    {
        const PlaybackPosition position = m_player->At(heard);
        if (position.score == Active()->score.get())
        {
            return position;
        }
    }
    return std::nullopt;
}

int64_t PlaybackViewModel::SoundDelay() const noexcept
{
    return static_cast<int64_t>(m_settings.Current().stage.soundDelay / 1000 *
                                static_cast<double>(slipway::CounterFrequency()));
}

bool PlaybackViewModel::IsMoving(int64_t counter) const noexcept
{
    return m_player && (m_isPlaying || !m_player->IsUpToDate(counter));
}

void PlaybackViewModel::OutputChanged(const slipway::OutputChange& change)
{
    m_logger.Write(slipway::LogLevel::Info, L"Sound",
                   change.state == slipway::OutputState::Ready ? change.description
                                                               : L"No device can be used");
    const bool wasPlaying = m_isPlaying;
    m_output = change.state;
    if (change.state == slipway::OutputState::Ready)
    {
        // The music rests after every change.
        if (change.isOtherDevice && wasPlaying)
        {
            m_notices.Show(CurrentTexts().deviceChanged());
        }
    }
    else if (wasPlaying)
    {
        m_notices.Show(change.state == slipway::OutputState::InUse ? CurrentTexts().deviceInUse()
                                                                   : CurrentTexts().noDevice());
    }
    if (wasPlaying)
    {
        HasStopped();
        return;
    }
    m_playbackChanged();
}

} // namespace calloo
