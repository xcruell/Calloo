#include "Editing/NoteChange.h"

#include <algorithm>
#include <iterator>
#include <map>

#include <wil/result.h>

#include "Midi/MidiMessage.h"
#include "Midi/NotePairs.h"

namespace calloo
{

namespace
{

int KeyOf(const Note& note)
{
    return note.channel * 128 + note.key;
}

// Changes one track.
class TrackChange
{
public:
    TrackChange(const Track& track, uint16_t index) : m_track{track}, m_pairs{track, index}
    {
        m_isDropped.resize(track.events.size());
        m_isKept.assign(m_pairs.pairs.size(), true);
    }

    void Remove(std::vector<Note> notes)
    {
        std::ranges::sort(notes);
        std::vector<bool> isFound(notes.size());
        for (size_t index = 0; index < m_pairs.pairs.size(); ++index)
        {
            const Note& note = m_pairs.pairs[index].note;
            for (auto found = std::ranges::lower_bound(notes, note); found != notes.end() && *found == note;
                 ++found)
            {
                const auto place = static_cast<size_t>(found - notes.begin());
                if (!isFound[place])
                {
                    isFound[place] = true;
                    m_isKept[index] = false;
                    break;
                }
            }
        }
        // Whoever asks for a note that is not there has the wrong song.
        FAIL_FAST_IF(std::ranges::find(isFound, false) != isFound.end());
    }

    // Returns how many met another one.
    size_t Add(const std::vector<Note>& notes)
    {
        struct Placed
        {
            Note note;
            // Of the pair it comes from.
            size_t origin;
        };
        constexpr size_t New = SIZE_MAX;
        std::map<int, std::vector<Placed>> byKey;
        for (Note note : notes)
        {
            FAIL_FAST_IF(note.key > 127 || note.startTick < 0);
            // Damaged files have notes without a length. They would sound until the end if they were written
            // anew.
            note.endTick = std::max(note.endTick, note.startTick + 1);
            byKey[KeyOf(note)].push_back({note, New});
        }
        for (size_t index = 0; index < m_pairs.pairs.size(); ++index)
        {
            const Note& note = m_pairs.pairs[index].note;
            if (const auto found = byKey.find(KeyOf(note)); found != byKey.end() && m_isKept[index])
            {
                found->second.push_back({note, index});
            }
        }
        size_t met = 0;
        for (auto& [key, places] : byKey)
        {
            std::ranges::stable_sort(places, {}, [](const Placed& placed) { return placed.note.startTick; });
            std::vector<Placed> result;
            for (Placed& placed : places)
            {
                if (result.empty() || result.back().note.endTick <= placed.note.startTick ||
                    (result.back().origin != New && placed.origin != New))
                {
                    result.push_back(placed);
                    continue;
                }
                ++met;
                Placed& before = result.back();
                const int64_t end = std::max(before.note.endTick, placed.note.endTick);
                Forget(before.origin);
                Forget(placed.origin);
                if (before.note.startTick == placed.note.startTick)
                {
                    before.note.endTick = end;
                    before.note.velocity = std::max(before.note.velocity, placed.note.velocity);
                    before.origin = New;
                    continue;
                }
                before.note.endTick = placed.note.startTick;
                before.origin = New;
                placed.note.endTick = end;
                result.push_back({placed.note, New});
            }
            for (const Placed& placed : result)
            {
                if (placed.origin == New)
                {
                    m_added.push_back(placed.note);
                }
            }
        }
        // They would cut off a note that is new there.
        for (const size_t index : m_pairs.looseEnds)
        {
            const TrackEvent& event = m_track.events[index];
            m_isDropped[index] =
                byKey.contains(MessageChannel(event.status) * 128 + static_cast<int>(event.first));
        }
        return met;
    }

    [[nodiscard]] const std::vector<Note>& Added() const noexcept
    {
        return m_added;
    }

    [[nodiscard]] Track Result()
    {
        std::vector<TrackEvent> events = NewEvents();
        Track result;
        result.endTick = m_track.endTick;
        // A key that is released comes first and one that is struck last, as the rest of the tick may be
        // meant for it.
        const auto isEarlier = [](const TrackEvent& left, const TrackEvent& right) {
            return left.tick < right.tick;
        };
        std::vector<TrackEvent> ends;
        std::vector<TrackEvent> starts;
        for (TrackEvent& event : events)
        {
            result.endTick = std::max(result.endTick, event.tick);
            (MessageKind(event.status) == MidiStatus::NoteOff ? ends : starts).push_back(std::move(event));
        }
        std::ranges::stable_sort(ends, isEarlier);
        std::ranges::stable_sort(starts, isEarlier);
        std::vector<TrackEvent> kept;
        for (size_t index = 0; index < m_track.events.size(); ++index)
        {
            if (!m_isDropped[index])
            {
                kept.push_back(m_track.events[index]);
            }
        }
        // Merging takes from the first list where both are equal.
        std::vector<TrackEvent> withEnds;
        std::ranges::merge(ends, kept, std::back_inserter(withEnds), isEarlier);
        std::ranges::merge(withEnds, starts, std::back_inserter(result.events), isEarlier);
        return result;
    }

private:
    void Forget(size_t pair)
    {
        if (pair < m_isKept.size())
        {
            m_isKept[pair] = false;
        }
    }

    [[nodiscard]] static TrackEvent End(const Note& note)
    {
        return {.tick = note.endTick,
                .status = static_cast<uint8_t>(MidiStatus::NoteOff | note.channel),
                .first = note.key};
    }

    // Also decides which ones are dropped.
    [[nodiscard]] std::vector<TrackEvent> NewEvents()
    {
        const auto isStrike = [this](size_t index) {
            const TrackEvent& event = m_track.events[index];
            return MessageKind(event.status) == MidiStatus::NoteOn && event.second > 0;
        };
        for (size_t index = 0; index < m_pairs.pairs.size(); ++index)
        {
            const NotePairs::Pair& pair = m_pairs.pairs[index];
            if (!m_isKept[index])
            {
                m_isDropped[pair.start] = true;
                if (pair.end != NotePairs::NoEvent && !isStrike(pair.end))
                {
                    m_isDropped[pair.end] = true;
                }
            }
        }
        const bool isLonger =
            std::ranges::any_of(m_added, [this](const Note& note) { return note.endTick > m_track.endTick; });
        std::vector<TrackEvent> events;
        for (size_t index = 0; index < m_pairs.pairs.size(); ++index)
        {
            // What ended it is gone now: another note, or the end of the track.
            const NotePairs::Pair& pair = m_pairs.pairs[index];
            if (m_isKept[index] && (pair.end == NotePairs::NoEvent ? isLonger : m_isDropped[pair.end]))
            {
                events.push_back(End(pair.note));
            }
        }
        for (const Note& note : m_added)
        {
            events.push_back({.tick = note.startTick,
                              .status = static_cast<uint8_t>(MidiStatus::NoteOn | note.channel),
                              .first = note.key,
                              .second = note.velocity});
            events.push_back(End(note));
        }
        return events;
    }

    const Track& m_track;
    NotePairs m_pairs;
    std::vector<bool> m_isKept;
    std::vector<bool> m_isDropped;
    std::vector<Note> m_added;
};

std::map<uint16_t, std::vector<Note>> ByTrack(const std::vector<Note>& notes)
{
    std::map<uint16_t, std::vector<Note>> tracks;
    for (const Note& note : notes)
    {
        tracks[note.track].push_back(note);
    }
    return tracks;
}

} // namespace

ChangedSong ApplyChange(const Song& song, const NoteChange& change)
{
    ChangedSong changed{.content = song.Content()};
    std::map<uint16_t, std::vector<Note>> removed = ByTrack(change.removed);
    std::map<uint16_t, std::vector<Note>> added = ByTrack(change.added);
    for (size_t index = 0; index < changed.content.tracks.size(); ++index)
    {
        const auto number = static_cast<uint16_t>(index);
        if (!removed.contains(number) && !added.contains(number))
        {
            continue;
        }
        TrackChange track{song.Content().tracks[index], number};
        track.Remove(std::move(removed[number]));
        changed.met += track.Add(added[number]);
        changed.added.insert(changed.added.end(), track.Added().begin(), track.Added().end());
        changed.content.tracks[index] = track.Result();
    }
    return changed;
}

} // namespace calloo
