#include "Practice/PracticeHistory.h"

#include <algorithm>
#include <iterator>

namespace calloo
{

namespace
{

// Playing at the wrong time is less of a mistake than playing the wrong key.
constexpr double TimingWeight = 0.4;
// So many seconds of waiting for a single note count like a mistake.
constexpr double WaitLikeMistake = 1.5;
// What the last round weighs against all others together.
constexpr double NewShare = 0.5;
constexpr double LeastTrouble = 0.02;
constexpr double DifficultTrouble = 0.15;
constexpr size_t MostSpots = 5;

double TroubleOf(const MeasureResult& result) noexcept
{
    const double mistakes = result.missed + result.wrong + TimingWeight * (result.early + result.late) +
                            result.waited / WaitLikeMistake;
    return std::min(mistakes / result.notes, 1.0);
}

} // namespace

void PracticeHistory::Add(const std::vector<MeasureResult>& round)
{
    for (const MeasureResult& result : round)
    {
        const auto old = m_troubles.find(result.measure);
        const double trouble = TroubleOf(result);
        SetTrouble(result.measure,
                   old == m_troubles.end() ? trouble : old->second + (trouble - old->second) * NewShare);
    }
}

std::vector<PracticeSpot> PracticeHistory::Spots() const
{
    struct Found
    {
        PracticeSpot spot;
        double trouble;
    };
    std::vector<Found> found;
    for (const auto& [measure, trouble] : m_troubles)
    {
        if (trouble < DifficultTrouble)
        {
            continue;
        }
        // One easy measure in between does not separate them.
        if (!found.empty() && measure - found.back().spot.last <= 2)
        {
            found.back().spot.last = measure;
            found.back().trouble = std::max(found.back().trouble, trouble);
        }
        else
        {
            found.push_back({{measure, measure}, trouble});
        }
    }
    std::ranges::stable_sort(found, std::ranges::greater{}, &Found::trouble);
    found.resize(std::min(found.size(), MostSpots));
    std::vector<PracticeSpot> spots;
    std::ranges::transform(found, std::back_inserter(spots), &Found::spot);
    std::ranges::sort(spots, {}, &PracticeSpot::first);
    return spots;
}

const std::map<int64_t, double>& PracticeHistory::Troubles() const noexcept
{
    return m_troubles;
}

void PracticeHistory::SetTrouble(int64_t measure, double trouble)
{
    if (trouble < LeastTrouble)
    {
        m_troubles.erase(measure);
    }
    else
    {
        m_troubles[measure] = std::min(trouble, 1.0);
    }
}

} // namespace calloo
