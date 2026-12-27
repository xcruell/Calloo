#pragma once

#include <optional>
#include <vector>

#include "Midi/Song.h"

namespace calloo
{

// Leads from one state of a song to another one and back. Holds only what differs, so that there can be any
// number of them.
class ContentDifference
{
public:
    // Both have the same division and the same unknown parts, because no action changes them.
    ContentDifference(const SongContent& before, const SongContent& after);

    [[nodiscard]] bool IsEmpty() const noexcept;
    void Redo(SongContent& content) const;
    void Undo(SongContent& content) const;

private:
    // What lies between the events that are the same in both.
    struct TrackDifference
    {
        size_t track;
        size_t firstEvent;
        std::vector<TrackEvent> before;
        std::vector<TrackEvent> after;
        int64_t endBefore;
        int64_t endAfter;
    };

    int m_formatBefore;
    int m_formatAfter;
    std::vector<TrackDifference> m_tracks;
    // At the end. One of them is empty.
    std::vector<Track> m_removedTracks;
    std::vector<Track> m_addedTracks;
};

} // namespace calloo
