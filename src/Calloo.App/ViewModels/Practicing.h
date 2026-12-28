#pragma once

#include "Practice/PracticeStore.h"
#include "Slipway.Core/Operations/FileOperationService.h"
#include "ViewModels/LivePlaying.h"
#include "ViewModels/PlaybackViewModel.h"

namespace calloo
{

// While the user practices the active song: compares, remembers, and lets the music wait. The user plays the
// parts that are visible, everything else sounds by itself. Lives longer than the window. Use it only on the
// UI thread.
class Practicing
{
public:
    // How long a sign stays in the picture.
    static constexpr double FeedbackSeconds = 1;

    // What went well and what did not, since the last overview.
    struct Totals
    {
        int right{};
        int early{};
        int late{};
        int missed{};
        int wrong{};
    };
    struct ShownFeedback
    {
        Feedback feedback;
        // Of QueryPerformanceCounter.
        int64_t counter{};
    };

    Practicing(PlaybackViewModel& playback, LivePlaying& live, UserSettings& settings,
               const slipway::FileOperationService& files, slipway::Notices& notices,
               slipway::ErrorReporter& errors);
    Practicing(const Practicing&) = delete;
    Practicing& operator=(const Practicing&) = delete;

    // For a window. changed runs when there is something new to show, finished at the end of the song.
    void Connect(std::function<void()> changed, std::function<void(const Totals& totals)> finished);
    void Disconnect();

    [[nodiscard]] bool IsOpen() const noexcept;
    void Open(bool isOpen);
    // The options have changed.
    void ApplySettings();

    // The time that is shown moves on.
    void Advance();
    // Those of the last moments.
    [[nodiscard]] const std::vector<ShownFeedback>& Latest() const noexcept;
    [[nodiscard]] const Totals& Current() const noexcept;

    [[nodiscard]] const std::vector<PracticeSpot>& Spots() const noexcept;
    // Repeats it, with a measure before it to get into it.
    void PracticeThis(const PracticeSpot& spot);
    // To the recycle bin.
    void DeleteAll();
    // Waits until everything is stored. The program is about to end.
    void Finish();

private:
    // For the song and the parts as they are now.
    void Begin();
    // The parts of the user and where the music waits for them.
    void Prepare(const PartSet& own);
    void Strike(const LiveMessage& message);
    void Stopped();
    void Show(const std::vector<Feedback>& feedback, int64_t counter);
    void SendPassed();
    // What was played until end goes into the history.
    void CloseRound(int64_t end);
    // Adds the results to the history of the active song, and shows its spots.
    void Remember(std::vector<MeasureResult> results);
    [[nodiscard]] PracticeSession::Moment MomentOf(const PlaybackPosition& position, int64_t counter) const;

    PlaybackViewModel& m_playback;
    LivePlaying& m_live;
    UserSettings& m_settings;
    const slipway::FileOperationService& m_files;
    slipway::Notices& m_notices;
    slipway::ErrorReporter& m_errors;
    winrt::Microsoft::UI::Dispatching::DispatcherQueue m_dispatcher;
    std::function<void()> m_changed;
    std::function<void(const Totals&)> m_finished;
    bool m_isOpen{};
    // The session refers to the song.
    std::shared_ptr<const Score> m_score;
    std::optional<PracticeSession> m_session;
    // Nothing was played since the music has stopped.
    bool m_isFresh{true};
    int64_t m_lastTime{};
    std::vector<ShownFeedback> m_latest;
    Totals m_totals;
    // The song is over. Shown as soon as its spots are known.
    std::optional<Totals> m_overview;
    std::vector<PracticeSpot> m_spots;
    PracticeStore m_store;
    // Last member: it uses the store.
    slipway::ShellThread m_diskThread;
};

} // namespace calloo
