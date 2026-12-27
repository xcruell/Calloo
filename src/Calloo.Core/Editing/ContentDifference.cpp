#include "Editing/ContentDifference.h"

#include <algorithm>

#include <wil/result.h>

namespace calloo
{

namespace
{

void Replace(std::vector<TrackEvent>& events, size_t first, size_t count,
             const std::vector<TrackEvent>& replacement)
{
    FAIL_FAST_IF(first + count > events.size());
    const auto start = events.begin() + static_cast<ptrdiff_t>(first);
    const auto place = events.erase(start, start + static_cast<ptrdiff_t>(count));
    events.insert(place, replacement.begin(), replacement.end());
}

void ReplaceTracks(std::vector<Track>& tracks, size_t count, const std::vector<Track>& replacement)
{
    FAIL_FAST_IF(count > tracks.size());
    tracks.resize(tracks.size() - count);
    tracks.insert(tracks.end(), replacement.begin(), replacement.end());
}

} // namespace

ContentDifference::ContentDifference(const SongContent& before, const SongContent& after)
    : m_formatBefore{before.format}, m_formatAfter{after.format}
{
    const size_t common = std::min(before.tracks.size(), after.tracks.size());
    for (size_t index = 0; index < common; ++index)
    {
        const Track& old = before.tracks[index];
        const Track& changed = after.tracks[index];
        if (old == changed)
        {
            continue;
        }
        const auto [oldFirst, newFirst] = std::ranges::mismatch(old.events, changed.events);
        auto oldLast = old.events.end();
        auto newLast = changed.events.end();
        while (oldLast != oldFirst && newLast != newFirst && *(oldLast - 1) == *(newLast - 1))
        {
            --oldLast;
            --newLast;
        }
        m_tracks.push_back({.track = index,
                            .firstEvent = static_cast<size_t>(oldFirst - old.events.begin()),
                            .before = {oldFirst, oldLast},
                            .after = {newFirst, newLast},
                            .endBefore = old.endTick,
                            .endAfter = changed.endTick});
    }
    m_removedTracks.assign(before.tracks.begin() + static_cast<ptrdiff_t>(common), before.tracks.end());
    m_addedTracks.assign(after.tracks.begin() + static_cast<ptrdiff_t>(common), after.tracks.end());
}

bool ContentDifference::IsEmpty() const noexcept
{
    return m_formatBefore == m_formatAfter && m_tracks.empty() && m_removedTracks.empty() &&
           m_addedTracks.empty();
}

void ContentDifference::Redo(SongContent& content) const
{
    content.format = m_formatAfter;
    for (const TrackDifference& difference : m_tracks)
    {
        Track& track = content.tracks[difference.track];
        Replace(track.events, difference.firstEvent, difference.before.size(), difference.after);
        track.endTick = difference.endAfter;
    }
    ReplaceTracks(content.tracks, m_removedTracks.size(), m_addedTracks);
}

void ContentDifference::Undo(SongContent& content) const
{
    content.format = m_formatBefore;
    for (const TrackDifference& difference : m_tracks)
    {
        Track& track = content.tracks[difference.track];
        Replace(track.events, difference.firstEvent, difference.after.size(), difference.before);
        track.endTick = difference.endBefore;
    }
    ReplaceTracks(content.tracks, m_addedTracks.size(), m_removedTracks);
}

} // namespace calloo
