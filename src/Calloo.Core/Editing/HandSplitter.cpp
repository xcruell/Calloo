#include "Editing/HandSplitter.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>

#include <Windows.h>
#include <wil/result.h>

#include "Editing/Strikes.h"
#include "Midi/MidiMessage.h"

namespace calloo
{

namespace
{

// All costs are only compared with each other. A semitone that a hand moves is the smallest one.
constexpr double MoveCost = 0.25;
constexpr double CrossCost = 0.6;
// What most hands reach, and what only few do.
constexpr int EasyReach = 12;
constexpr int WidestReach = 16;
constexpr double WideCost = 2;
constexpr double ImpossibleCost = 12;
constexpr int Fingers = 5;
// Hands prefer their own side of the keyboard, but only slightly.
constexpr int HighForLeft = 62;
constexpr int LowForRight = 57;
constexpr double SideCost = 0.12;
constexpr double UncertainBelow = 2;

// Where a hand is.
struct Position
{
    double center;
    int lowest;
    int highest;
    // Until then it holds its keys.
    int64_t end;
};

// Low hand first.
using Hands = std::array<Position, 2>;

constexpr Hands StartPosition{Position{48, 48, 48, 0}, Position{72, 72, 72, 0}};

double Excess(int value, int limit)
{
    return std::max(value - limit, 0);
}

// Lets a hand play the keys and returns what this costs.
double Play(Position& hand, std::span<const Note> keys)
{
    if (keys.empty())
    {
        return 0;
    }
    int lowest = keys.front().key;
    int highest = keys.back().key;
    const double center = (lowest + highest) / 2.0;
    double cost = std::abs(center - hand.center) * MoveCost;
    // Keys that are still held limit the reach. A short overlap only means that somebody plays legato.
    const int64_t start = keys.front().startTick;
    if (hand.end - start > (keys.front().endTick - start) / 2)
    {
        lowest = std::min(lowest, hand.lowest);
        highest = std::max(highest, hand.highest);
    }
    const int reach = highest - lowest;
    cost += Excess(reach, EasyReach) * WideCost + Excess(reach, WidestReach) * ImpossibleCost;
    cost += Excess(static_cast<int>(keys.size()), Fingers) * ImpossibleCost;
    hand = {center, keys.front().key, keys.back().key,
            std::ranges::max_element(keys, {}, &Note::endTick)->endTick};
    return cost;
}

// Gives the lower notes of a strike to the left hand.
double Play(Hands& hands, std::span<const Note> strike, size_t lowCount)
{
    const std::span<const Note> low = strike.first(lowCount);
    const std::span<const Note> high = strike.subspan(lowCount);
    double cost = 0;
    if (!low.empty())
    {
        cost += Excess(low.back().key, hands[1].lowest) * CrossCost;
        cost += Excess(low.back().key, HighForLeft) * SideCost;
    }
    if (!high.empty())
    {
        cost += Excess(hands[0].highest, high.front().key) * CrossCost;
        cost += Excess(LowForRight, high.front().key) * SideCost;
    }
    return cost + Play(hands[0], low) + Play(hands[1], high);
}

// The cheapest way through the song that ends with a certain division of a strike.
struct Way
{
    double cost{std::numeric_limits<double>::infinity()};
    Hands hands{};
    size_t before{};
};

std::vector<std::vector<Way>> FindWays(const std::vector<std::vector<Note>>& strikes)
{
    std::vector<std::vector<Way>> ways;
    std::vector<Way> before{{.cost = 0, .hands = StartPosition}};
    for (const std::vector<Note>& strike : strikes)
    {
        std::vector<Way> after(strike.size() + 1);
        for (size_t lowCount = 0; lowCount < after.size(); ++lowCount)
        {
            for (size_t from = 0; from < before.size(); ++from)
            {
                Hands hands = before[from].hands;
                const double cost = before[from].cost + Play(hands, strike, lowCount);
                if (cost < after[lowCount].cost)
                {
                    after[lowCount] = {cost, hands, from};
                }
            }
        }
        ways.push_back(after);
        before = std::move(after);
    }
    return ways;
}

std::vector<uint8_t> Encode(const std::wstring& text)
{
    const int size = static_cast<int>(text.size());
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), size, nullptr, 0, nullptr, nullptr);
    std::vector<uint8_t> bytes(static_cast<size_t>(length));
    WideCharToMultiByte(CP_UTF8, 0, text.data(), size, reinterpret_cast<char*>(bytes.data()), length, nullptr,
                        nullptr);
    return bytes;
}

Track NamedTrack(const std::wstring& name, int64_t endTick)
{
    return {.events = {{.status = TrackEvent::Meta, .first = MetaType::TrackName, .data = Encode(name)}},
            .endTick = endTick};
}

} // namespace

std::vector<HandChoice> SuggestHands(const Song& song)
{
    const std::vector<std::vector<Note>> strikes = StrikesOf(song);
    if (strikes.empty())
    {
        return {};
    }
    const std::vector<std::vector<Way>> ways = FindWays(strikes);
    // From the cheapest end back to the start.
    std::vector<size_t> lowCounts(strikes.size());
    const auto best = std::ranges::min_element(ways.back(), {}, &Way::cost);
    lowCounts.back() = static_cast<size_t>(best - ways.back().begin());
    for (size_t index = strikes.size() - 1; index > 0; --index)
    {
        lowCounts[index - 1] = ways[index][lowCounts[index]].before;
    }
    std::vector<HandChoice> choices;
    Hands hands = StartPosition;
    for (size_t index = 0; index < strikes.size(); ++index)
    {
        // Also with the next strike, because a hand that has moved has to come back.
        const auto costOf = [&](size_t lowCount) {
            Hands after = hands;
            double cost = Play(after, strikes[index], lowCount);
            if (index + 1 < strikes.size())
            {
                cost += Play(after, strikes[index + 1], lowCounts[index + 1]);
            }
            return cost;
        };
        const size_t lowCount = lowCounts[index];
        const double cost = costOf(lowCount);
        for (size_t note = 0; note < strikes[index].size(); ++note)
        {
            const bool isLow = note < lowCount;
            // The division that is nearest to this one and gives the note to the other hand.
            const double otherCost = costOf(isLow ? note : note + 1);
            choices.push_back(
                {strikes[index][note], isLow ? Hand::Left : Hand::Right, otherCost - cost < UncertainBelow});
        }
        Play(hands, strikes[index], lowCount);
    }
    return choices;
}

SongContent SplitIntoHands(const Song& song, const std::vector<HandChoice>& choices,
                           const std::wstring& rightName, const std::wstring& leftName)
{
    SongContent content = song.Content();
    const size_t rightTrack = content.tracks.size();
    THROW_HR_IF(E_INVALIDARG, rightTrack + 1 > UINT16_MAX);
    // Only one track is allowed in format 0.
    content.format = std::max(content.format, 1);
    content.tracks.push_back(NamedTrack(rightName, song.EndTick()));
    content.tracks.push_back(NamedTrack(leftName, song.EndTick()));
    NoteChange change;
    for (const HandChoice& choice : choices)
    {
        Note note = choice.note;
        change.removed.push_back(note);
        note.track = static_cast<uint16_t>(rightTrack + (choice.hand == Hand::Left ? 1 : 0));
        change.added.push_back(note);
    }
    return ApplyChange(Song{std::move(content)}, change).content;
}

} // namespace calloo
