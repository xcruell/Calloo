#pragma once

#include <bitset>
#include <cstdint>
#include <optional>
#include <vector>

#include "Midi/Song.h"
#include "Playback/Sequencer.h"

namespace calloo
{

enum class Verdict
{
    Right,
    Early,
    Late,
    Wrong,
    Missed,
};

struct Feedback
{
    uint8_t key{};
    Verdict verdict{};

    [[nodiscard]] bool operator==(const Feedback&) const = default;
};

struct PracticeOptions
{
    static constexpr double NarrowestWindow = 0.1;
    static constexpr double WidestWindow = 0.6;

    // The music stands still until the right keys are struck.
    bool waits{true};
    // How many seconds a key may be struck before and after its time. The keys of a chord also have to come
    // within this time.
    double window{0.25};
};

// How it went in one measure, in one round.
struct MeasureResult
{
    int64_t measure{};
    // What there was to play.
    int notes{};
    int right{};
    int early{};
    int late{};
    int missed{};
    // Keys that were struck although nobody asked for them.
    int wrong{};
    // In seconds, without the pauses that one makes on purpose.
    double waited{};

    [[nodiscard]] bool operator==(const MeasureResult&) const = default;
};

// Compares what the user strikes with what the song asks for, from one position to the end or to the next
// jump. Knows no clock: everybody who calls it says when something was heard.
class PracticeSession
{
public:
    struct Moment
    {
        // In the unit of the TempoMap.
        int64_t time{};
        // In percent of the written tempo.
        int speed{100};
        // Of a clock that never stands still.
        double seconds{};
    };

    // own are the parts that the user plays. The session starts at time.
    PracticeSession(const Song& song, const PartSet& own, const PracticeOptions& options, int64_t time);

    // Where the music has to wait, sorted. Also if it does not have to at the moment.
    [[nodiscard]] std::vector<int64_t> HaltTimes() const;
    // Whether there is anything to play for the user.
    [[nodiscard]] bool HasNotes() const noexcept;

    [[nodiscard]] Feedback Strike(uint8_t key, const Moment& moment);
    // Notices what was missed until now. The moments never go back, unless MoveTo comes in between.
    [[nodiscard]] std::vector<Feedback> Advance(const Moment& moment);
    // The times that the music may pass now, since the last call.
    [[nodiscard]] std::vector<int64_t> TakePassed();

    // How the measures went that were played completely. Whatever the user did not strike before end is
    // missed. Only MoveTo may follow.
    [[nodiscard]] std::vector<MeasureResult> Finish(int64_t end);
    // Starts again at another place. Keys that were struck a moment before still count if the music repeats
    // from the end of a loop.
    void MoveTo(int64_t time, bool isRepeat = false);

private:
    // Notes that are struck together.
    struct Step
    {
        int64_t time{};
        int64_t measure{};
        std::bitset<128> keys;
        std::bitset<128> struck;
        // When the first of them was struck.
        double firstStrike{};
        bool isMissed{};

        [[nodiscard]] bool IsComplete() const noexcept;
    };

    // How many seconds lie between a step and this moment. Negative before the step.
    [[nodiscard]] double DistanceTo(const Step& step, const Moment& moment) const noexcept;
    [[nodiscard]] MeasureResult& ResultOf(int64_t measure);
    // Nothing if no step near this moment asks for the key.
    [[nodiscard]] Step* FindStep(uint8_t key, const Moment& moment);
    void Miss(Step& step, std::vector<Feedback>& feedback);
    void Pass();

    const Song& m_song;
    PracticeOptions m_options;
    std::vector<Step> m_steps;
    // The first one of this round, the first one that the music may not pass yet, and the first one that can
    // still be missed.
    size_t m_first{};
    size_t m_next{};
    size_t m_open{};
    std::vector<int64_t> m_passed;
    // Since when the music waits.
    std::optional<double> m_waitingSince;
    std::vector<MeasureResult> m_results;
    // Keys for which nobody asked, and when they were struck.
    std::vector<std::pair<uint8_t, double>> m_lateExtras;
    double m_lastSeconds{};
};

// Whether the loop has started again between two times. What is heard is estimated from the sound device, and
// the estimate sometimes goes back a little. That is no new round.
[[nodiscard]] bool BeganAgain(const Loop& loop, int64_t earlier, int64_t now) noexcept;

} // namespace calloo
