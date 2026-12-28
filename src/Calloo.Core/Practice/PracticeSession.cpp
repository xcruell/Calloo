#include "Practice/PracticeSession.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace calloo
{

namespace
{

// Notes that start so close together are one chord, also if somebody has recorded them by hand.
constexpr double ChordSeconds = 0.03;
// How much of the window still counts as right.
constexpr double RightShare = 0.4;
// Whoever makes the music wait longer than this has done something else.
constexpr double LongestWait = 10;

} // namespace

bool PracticeSession::Step::IsComplete() const noexcept
{
    return struck == keys;
}

PracticeSession::PracticeSession(const Song& song, const PartSet& own, const PracticeOptions& options,
                                 int64_t time)
    : m_song{song}, m_options{options}
{
    const int64_t chordLength = song.Tempo().FromSeconds(ChordSeconds);
    for (const Note& note : song.Notes())
    {
        if (!own[song.Parts().IndexOf(note)] || note.channel == DrumChannel)
        {
            continue;
        }
        const int64_t start = song.Tempo().TimeAt(note.startTick);
        // A repeated key begins a new step, however fast it is.
        if (m_steps.empty() || start - m_steps.back().time > chordLength ||
            (m_steps.back().keys[note.key] && start > m_steps.back().time))
        {
            m_steps.push_back({.time = start, .measure = song.Meter().MeasureAt(note.startTick)});
        }
        m_steps.back().keys.set(note.key);
    }
    MoveTo(time);
}

std::vector<int64_t> PracticeSession::HaltTimes() const
{
    std::vector<int64_t> times;
    std::ranges::transform(m_steps, std::back_inserter(times), &Step::time);
    return times;
}

bool PracticeSession::HasNotes() const noexcept
{
    return !m_steps.empty();
}

double PracticeSession::DistanceTo(const Step& step, const Moment& moment) const noexcept
{
    return m_song.Tempo().Seconds(moment.time - step.time) * 100 / moment.speed;
}

MeasureResult& PracticeSession::ResultOf(int64_t measure)
{
    const auto place = std::ranges::lower_bound(m_results, measure, {}, &MeasureResult::measure);
    if (place != m_results.end() && place->measure == measure)
    {
        return *place;
    }
    return *m_results.insert(place, {.measure = measure});
}

PracticeSession::Step* PracticeSession::FindStep(uint8_t key, const Moment& moment)
{
    Step* nearest = nullptr;
    for (size_t index = m_open; index < m_steps.size(); ++index)
    {
        Step& step = m_steps[index];
        const double distance = DistanceTo(step, moment);
        if (distance < -m_options.window)
        {
            break;
        }
        if (distance <= m_options.window && !step.isMissed && step.keys[key] && !step.struck[key] &&
            (!nearest || std::abs(distance) < std::abs(DistanceTo(*nearest, moment))))
        {
            nearest = &step;
        }
    }
    return nearest;
}

Feedback PracticeSession::Strike(uint8_t key, const Moment& moment)
{
    Step* const step = FindStep(key, moment);
    if (!step)
    {
        const int64_t tick = std::max<int64_t>(m_song.Tempo().TickAt(std::max<int64_t>(moment.time, 0)), 0);
        ++ResultOf(m_song.Meter().MeasureAt(tick)).wrong;
        m_lateExtras.emplace_back(key, moment.seconds);
        return {key, Verdict::Wrong};
    }
    if (m_options.waits && step->struck.any() && moment.seconds - step->firstStrike > m_options.window)
    {
        // Too slow for a chord. What was struck before does not count.
        MeasureResult& result = ResultOf(step->measure);
        result.right -= static_cast<int>(step->struck.count());
        step->struck.reset();
    }
    if (step->struck.none())
    {
        step->firstStrike = moment.seconds;
    }
    step->struck.set(key);
    const double distance = DistanceTo(*step, moment);
    MeasureResult& result = ResultOf(step->measure);
    Verdict verdict = Verdict::Right;
    if (std::abs(distance) <= m_options.window * RightShare || m_options.waits)
    {
        ++result.right;
    }
    else
    {
        verdict = distance < 0 ? Verdict::Early : Verdict::Late;
        ++(distance < 0 ? result.early : result.late);
    }
    if (step->IsComplete() && step == &m_steps[m_next] && m_waitingSince)
    {
        const double waited = moment.seconds - *std::exchange(m_waitingSince, std::nullopt);
        result.waited += waited > LongestWait ? 0 : std::max(waited, 0.0);
    }
    Pass();
    return {key, verdict};
}

void PracticeSession::Pass()
{
    while (m_next < m_steps.size() && (m_steps[m_next].IsComplete() || m_steps[m_next].isMissed))
    {
        m_passed.push_back(m_steps[m_next].time);
        ++m_next;
    }
}

void PracticeSession::Miss(Step& step, std::vector<Feedback>& feedback)
{
    step.isMissed = true;
    const std::bitset<128> missing = step.keys & ~step.struck;
    ResultOf(step.measure).missed += static_cast<int>(missing.count());
    for (size_t key = 0; key < missing.size(); ++key)
    {
        if (missing[key])
        {
            feedback.push_back({static_cast<uint8_t>(key), Verdict::Missed});
        }
    }
}

std::vector<Feedback> PracticeSession::Advance(const Moment& moment)
{
    m_lastSeconds = moment.seconds;
    std::vector<Feedback> feedback;
    // While the music waits, it cannot get beyond a step. If it did, it was allowed to before the session
    // began.
    const double latest = m_options.waits ? 0 : m_options.window;
    for (; m_open < m_steps.size() && DistanceTo(m_steps[m_open], moment) > latest; ++m_open)
    {
        if (!m_steps[m_open].IsComplete())
        {
            Miss(m_steps[m_open], feedback);
        }
    }
    Pass();
    const bool isWaiting = m_options.waits && m_next < m_steps.size() && m_steps[m_next].time <= moment.time;
    if (!isWaiting)
    {
        m_waitingSince.reset();
    }
    else if (!m_waitingSince)
    {
        m_waitingSince = moment.seconds;
    }
    return feedback;
}

std::vector<int64_t> PracticeSession::TakePassed()
{
    return std::exchange(m_passed, {});
}

std::vector<MeasureResult> PracticeSession::Finish(int64_t end)
{
    std::vector<Feedback> nobodySees;
    size_t last = m_first;
    for (; last < m_steps.size() && m_steps[last].time < end; ++last)
    {
        if (!m_steps[last].IsComplete() && !m_steps[last].isMissed)
        {
            Miss(m_steps[last], nobodySees);
        }
        ResultOf(m_steps[last].measure).notes += static_cast<int>(m_steps[last].keys.count());
    }
    // A measure that was only played in part says little about it.
    std::vector<MeasureResult> results = std::exchange(m_results, {});
    std::erase_if(results, [&](const MeasureResult& result) {
        const bool beginsBefore = m_first > 0 && m_steps[m_first - 1].measure == result.measure;
        const bool endsLater = last < m_steps.size() && m_steps[last].measure == result.measure;
        return result.notes == 0 || beginsBefore || endsLater;
    });
    return results;
}

void PracticeSession::MoveTo(int64_t time, bool isRepeat)
{
    m_first = static_cast<size_t>(std::ranges::lower_bound(m_steps, time, {}, &Step::time) - m_steps.begin());
    m_next = m_first;
    m_open = m_first;
    m_passed.clear();
    m_waitingSince.reset();
    m_results.clear();
    for (Step& step : m_steps)
    {
        step.struck.reset();
        step.isMissed = false;
    }
    for (const auto& [key, seconds] : std::exchange(m_lateExtras, {}))
    {
        if (isRepeat && m_first < m_steps.size() && m_lastSeconds - seconds <= m_options.window)
        {
            Step& step = m_steps[m_first];
            if (step.time == time && step.keys[key] && !step.struck[key])
            {
                step.firstStrike = step.struck.none() ? seconds : step.firstStrike;
                step.struck.set(key);
                ++ResultOf(step.measure).right;
            }
        }
    }
    Pass();
}

bool BeganAgain(const Loop& loop, int64_t earlier, int64_t now) noexcept
{
    const int64_t length = loop.endTime - loop.startTime;
    return length > 0 && earlier - now > length / 2;
}

} // namespace calloo
