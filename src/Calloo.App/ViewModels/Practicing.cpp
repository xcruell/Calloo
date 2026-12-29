#include "pch.h"
#include "ViewModels/Practicing.h"

#include "Language/Texts.h"
#include "Slipway/Composition/UiThread.h"
#include "Slipway.Core/Platform/PerformanceCounter.h"

namespace calloo
{

namespace
{

constexpr const wchar_t* ErrorContext = L"Practice";

PartSet OwnParts(const OpenSong& song)
{
    PartSet own;
    const PartSet unseen = song.switches.Unseen();
    const std::vector<Part>& parts = song.score->Piece().Parts().All();
    for (size_t index = 0; index < parts.size(); ++index)
    {
        own[index] = !unseen[index] && !parts[index].IsDrums();
    }
    return own;
}

} // namespace

Practicing::Practicing(PlaybackViewModel& playback, LivePlaying& live, UserSettings& settings,
                       const slipway::FileOperationService& files, slipway::Notices& notices,
                       slipway::ErrorReporter& errors)
    : m_playback{playback}, m_live{live}, m_settings{settings}, m_files{files}, m_notices{notices},
      m_errors{errors},
      m_dispatcher{winrt::Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread()},
      m_store{slipway::LocalDataDirectory(Identity) / L"practice", Identity},
      m_diskThread{[this] { m_errors.ReportCurrentException(ErrorContext); }}
{
    Disconnect();
    m_live.Listen([this](const LiveMessage& message) { Strike(message); });
    m_playback.Listen({.stopped = [this] { Stopped(); },
                       .jumped =
                           [this](int64_t time) {
                               if (m_session)
                               {
                                   CloseRound(m_lastTime);
                                   m_session->MoveTo(time);
                                   m_lastTime = time;
                                   SendPassed();
                               }
                           },
                       .changed = [this] { Begin(); }});
}

void Practicing::Connect(std::function<void()> changed, std::function<void(const Totals& totals)> finished)
{
    m_changed = std::move(changed);
    m_finished = std::move(finished);
}

void Practicing::Disconnect()
{
    m_changed = [] {};
    m_finished = [](const Totals&) {};
}

bool Practicing::IsOpen() const noexcept
{
    return m_isOpen;
}

void Practicing::Open(bool isOpen)
{
    if (isOpen != m_isOpen)
    {
        m_isOpen = isOpen;
        m_totals = {};
        Begin();
    }
}

void Practicing::ApplySettings()
{
    Begin();
}

void Practicing::Begin()
{
    if (m_session)
    {
        CloseRound(m_lastTime);
    }
    m_session.reset();
    m_latest.clear();
    const OpenSong* song = m_playback.Active();
    if (!m_isOpen || !song)
    {
        m_score.reset();
        m_playback.Practice({}, nullptr);
        m_changed();
        return;
    }
    const bool isOther = std::exchange(m_score, song->score) != song->score;
    const PartSet own = OwnParts(*song);
    m_lastTime = m_playback.TimeAt(slipway::CurrentCounter());
    m_session.emplace(m_score->Piece(), own, m_settings.Current().practice, m_lastTime);
    Prepare(own);
    if (isOther)
    {
        m_spots.clear();
        Remember({});
    }
    m_changed();
}

void Practicing::Prepare(const PartSet& own)
{
    m_playback.Practice(own, m_settings.Current().practice.waits
                                 ? std::make_shared<const std::vector<int64_t>>(m_session->HaltTimes())
                                 : nullptr);
}

PracticeSession::Moment Practicing::MomentOf(const PlaybackPosition& position, int64_t counter) const
{
    return {.time = position.time - position.countIn,
            .speed = position.speedPercent,
            .seconds = static_cast<double>(counter) / static_cast<double>(slipway::CounterFrequency())};
}

void Practicing::Strike(const LiveMessage& message)
{
    if (!m_session || !m_playback.IsPlaying() || m_playback.IsRecording() ||
        MessageKind(message.message.status) != MidiStatus::NoteOn)
    {
        return;
    }
    // The music may have begun again meanwhile.
    Advance();
    const std::optional<PlaybackPosition> heard = m_playback.HeardAt(message.counter);
    if (m_session && heard && heard->isRunning)
    {
        const PracticeSession::Moment moment = MomentOf(*heard, message.counter);
        // Whoever tries the keys while the metronome still counts makes no mistake.
        if (heard->countIn > 0 && m_score->Piece().Tempo().Seconds(heard->countIn) * 100 / moment.speed >
                                      m_settings.Current().practice.window)
        {
            return;
        }
        Show({m_session->Strike(message.message.first, moment)}, message.counter);
        SendPassed();
    }
}

void Practicing::Advance()
{
    if (!m_session || !m_playback.IsPlaying() || m_playback.IsRecording())
    {
        return;
    }
    const int64_t counter = slipway::CurrentCounter();
    const std::optional<PlaybackPosition> heard = m_playback.HeardAt(counter);
    if (!heard || !heard->isRunning)
    {
        return;
    }
    const PracticeSession::Moment moment = MomentOf(*heard, counter);
    if (m_isFresh)
    {
        m_isFresh = false;
        m_session->MoveTo(heard->time);
    }
    else if (const Loop loop = m_playback.CurrentLoop(); BeganAgain(loop, m_lastTime, heard->time))
    {
        CloseRound(loop.endTime);
        m_session->MoveTo(heard->time, true);
    }
    else if (heard->time < m_lastTime)
    {
        // The next picture will be ahead again.
        return;
    }
    m_lastTime = heard->time;
    if (heard->countIn == 0)
    {
        Show(m_session->Advance(moment), counter);
    }
    SendPassed();
}

void Practicing::SendPassed()
{
    for (const int64_t time : m_session->TakePassed())
    {
        m_playback.Pass(time);
    }
}

void Practicing::Show(const std::vector<Feedback>& feedback, int64_t counter)
{
    const auto oldest =
        counter - static_cast<int64_t>(FeedbackSeconds * static_cast<double>(slipway::CounterFrequency()));
    std::erase_if(m_latest, [oldest](const ShownFeedback& shown) { return shown.counter < oldest; });
    for (const Feedback& each : feedback)
    {
        // Another sign at the same key takes its place.
        std::erase_if(m_latest,
                      [&each](const ShownFeedback& shown) { return shown.feedback.key == each.key; });
        m_latest.push_back({each, counter});
        switch (each.verdict)
        {
        case Verdict::Right:
            ++m_totals.right;
            break;
        case Verdict::Early:
            ++m_totals.early;
            break;
        case Verdict::Late:
            ++m_totals.late;
            break;
        case Verdict::Wrong:
            ++m_totals.wrong;
            break;
        case Verdict::Missed:
            ++m_totals.missed;
            break;
        }
    }
    if (!feedback.empty())
    {
        m_changed();
    }
}

const std::vector<Practicing::ShownFeedback>& Practicing::Latest() const noexcept
{
    return m_latest;
}

const Practicing::Totals& Practicing::Current() const noexcept
{
    return m_totals;
}

void Practicing::Stopped()
{
    if (!m_session || std::exchange(m_isFresh, true))
    {
        return;
    }
    const bool isOver = m_lastTime >= m_score->EndTime() ||
                        m_playback.TimeAt(slipway::CurrentCounter()) >= m_score->EndTime();
    std::vector<MeasureResult> results = m_session->Finish(isOver ? m_score->EndTime() + 1 : m_lastTime);
    m_session->MoveTo(m_lastTime);
    // Whatever was struck ahead of its time has to be struck again.
    Prepare(OwnParts(*m_playback.Active()));
    if (isOver && m_totals.right + m_totals.early + m_totals.late + m_totals.wrong > 0)
    {
        m_overview = std::exchange(m_totals, {});
    }
    Remember(std::move(results));
    m_changed();
}

void Practicing::CloseRound(int64_t end)
{
    if (std::vector<MeasureResult> results = m_session->Finish(end); !results.empty())
    {
        Remember(std::move(results));
    }
}

void Practicing::Remember(std::vector<MeasureResult> results)
{
    m_diskThread.Post([this, score = m_score, results = std::move(results)] {
        const std::wstring name = PracticeNameOf(score->Piece().Content());
        const slipway::Result<PracticeHistory> loaded = m_store.Load(name);
        std::optional<slipway::FileError> failed;
        PracticeHistory history;
        if (!loaded.HasValue())
        {
            failed = loaded.Error();
        }
        else
        {
            history = loaded.Value();
        }
        if (!failed && !results.empty())
        {
            history.Add(results);
            failed = m_store.Save(name, history);
        }
        slipway::PostToUiThread(m_dispatcher, [this, score, failed, spots = history.Spots()] {
            m_errors.Guard(ErrorContext, [&] {
                if (failed)
                {
                    m_errors.Log(ErrorContext, failed->path);
                    m_notices.Show(
                        std::format(L"{} {}", CurrentTexts().practiceNotKept(), failed->Message()));
                }
                // The user may be somewhere else by now.
                if (score == m_score)
                {
                    m_spots = spots;
                    m_changed();
                }
                if (const auto overview = std::exchange(m_overview, std::nullopt))
                {
                    m_finished(*overview);
                }
            });
        });
    });
}

void Practicing::Finish()
{
    Open(false);
    std::promise<void> done;
    m_diskThread.Post([&done] { done.set_value(); });
    done.get_future().wait();
}

const std::vector<PracticeSpot>& Practicing::Spots() const noexcept
{
    return m_spots;
}

void Practicing::PracticeThis(const PracticeSpot& spot)
{
    if (!m_playback.Active())
    {
        return;
    }
    m_playback.SetLoop({std::max<int64_t>(spot.first - 1, 0), spot.last});
    m_playback.JumpTo(m_playback.CurrentLoop().startTime);
    if (!m_playback.IsPlaying())
    {
        m_playback.TogglePlaying();
    }
}

void Practicing::DeleteAll()
{
    m_diskThread.Post([this] {
        slipway::FileOperationOutcome outcome;
        if (std::filesystem::exists(m_store.Folder()))
        {
            outcome = m_files.RecycleNow({m_store.Folder().wstring()});
        }
        slipway::PostToUiThread(m_dispatcher, [this, outcome] {
            m_errors.Guard(ErrorContext, [&] {
                const bool isDeleted = !outcome.error && !outcome.needsPermanentDeletion;
                m_notices.Show(isDeleted ? std::wstring{CurrentTexts().practiceDeleted()}
                                         : std::format(L"{} {}", CurrentTexts().practiceNotDeleted(),
                                                       outcome.error ? outcome.error->Message()
                                                                     : m_store.Folder().wstring()));
                if (isDeleted)
                {
                    m_spots.clear();
                    m_changed();
                }
            });
        });
    });
}

} // namespace calloo
