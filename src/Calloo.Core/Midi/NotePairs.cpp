#include "Midi/NotePairs.h"

#include "Midi/MidiMessage.h"

namespace calloo
{

NotePairs::NotePairs(const Track& track, uint16_t trackIndex)
{
    // The sounding note of each key, by channel.
    std::vector<size_t> sounding(16 * 128, NoEvent);
    for (size_t index = 0; index < track.events.size(); ++index)
    {
        const TrackEvent& event = track.events[index];
        const uint8_t kind = MessageKind(event.status);
        if (kind != MidiStatus::NoteOn && kind != MidiStatus::NoteOff)
        {
            continue;
        }
        const uint8_t channel = MessageChannel(event.status);
        // A velocity of 0 means that the key is released.
        const bool isStart = kind == MidiStatus::NoteOn && event.second > 0;
        size_t& current = sounding[channel * 128 + event.first];
        if (current != NoEvent)
        {
            pairs[current].note.endTick = event.tick;
            pairs[current].end = index;
            current = NoEvent;
        }
        else if (!isStart)
        {
            looseEnds.push_back(index);
        }
        if (isStart)
        {
            current = pairs.size();
            pairs.push_back({.note = {.startTick = event.tick,
                                      .endTick = track.endTick,
                                      .key = event.first,
                                      .velocity = event.second,
                                      .channel = channel,
                                      .track = trackIndex},
                             .start = index,
                             .end = NoEvent});
        }
    }
}

} // namespace calloo
