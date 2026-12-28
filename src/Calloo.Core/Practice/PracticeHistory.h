#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "Practice/PracticeSession.h"

namespace calloo
{

// Measures that belong together because they are difficult. Both are part of it.
struct PracticeSpot
{
    int64_t first{};
    int64_t last{};

    [[nodiscard]] bool operator==(const PracticeSpot&) const = default;
};

// How much trouble each measure of a song makes. The last rounds count most, so that a spot disappears once
// it is learned.
class PracticeHistory
{
public:
    void Add(const std::vector<MeasureResult>& round);

    // The most difficult ones, in the order of the song.
    [[nodiscard]] std::vector<PracticeSpot> Spots() const;

    // From 0 to 1, by measure. Those without any trouble are left out.
    [[nodiscard]] const std::map<int64_t, double>& Troubles() const noexcept;
    void SetTrouble(int64_t measure, double trouble);

private:
    std::map<int64_t, double> m_troubles;
};

} // namespace calloo
