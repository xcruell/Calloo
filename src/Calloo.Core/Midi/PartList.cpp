#include "Midi/PartList.h"

#include <algorithm>
#include <map>
#include <set>

#include <Windows.h>

#include "Midi/MidiMessage.h"
#include "Midi/Song.h"

namespace calloo
{

namespace
{

constexpr size_t ChannelCount = 16;

std::wstring Decode(const std::vector<uint8_t>& bytes, unsigned codePage, unsigned long flags)
{
    const auto text = reinterpret_cast<const char*>(bytes.data());
    const int size = static_cast<int>(bytes.size());
    std::wstring decoded(static_cast<size_t>(MultiByteToWideChar(codePage, flags, text, size, nullptr, 0)),
                         L'\0');
    MultiByteToWideChar(codePage, flags, text, size, decoded.data(), static_cast<int>(decoded.size()));
    return decoded;
}

std::wstring NameOf(const Track& track)
{
    for (const TrackEvent& event : track.events)
    {
        if (event.status != TrackEvent::Meta || event.first != MetaType::TrackName || event.data.empty())
        {
            continue;
        }
        // The format does not say how texts are written. Old programs used the language of their Windows.
        std::wstring name = Decode(event.data, CP_UTF8, MB_ERR_INVALID_CHARS);
        if (name.empty())
        {
            name = Decode(event.data, CP_ACP, 0);
        }
        std::ranges::replace_if(name, [](wchar_t character) { return character < L' '; }, L' ');
        const size_t start = name.find_first_not_of(L' ');
        if (start != std::wstring::npos)
        {
            return name.substr(start, name.find_last_not_of(L' ') + 1 - start);
        }
    }
    return {};
}

} // namespace

bool Part::IsDrums() const noexcept
{
    return channel == DrumChannel;
}

PartList::PartList(const SongContent& content, const std::vector<Note>& notes)
    : m_indexes(content.tracks.size() * ChannelCount, NoPart)
{
    for (const Note& note : notes)
    {
        m_indexes[note.track * ChannelCount + note.channel] = 0;
    }
    for (size_t place = 0; place < m_indexes.size(); ++place)
    {
        if (m_indexes[place] == NoPart)
        {
            continue;
        }
        if (m_parts.size() < MostParts)
        {
            const size_t track = place / ChannelCount;
            m_parts.push_back({.track = static_cast<uint16_t>(track),
                               .channel = static_cast<uint8_t>(place % ChannelCount),
                               .name = NameOf(content.tracks[track])});
        }
        m_indexes[place] = static_cast<uint16_t>(m_parts.size() - 1);
    }
    ChooseColors(notes);
}

void PartList::ChooseColors(const std::vector<Note>& notes)
{
    // A track is one hand or one instrument, also if it uses several channels. Only if everything is in a
    // single track, the channels tell them apart.
    std::set<uint16_t> tracks;
    for (const Part& part : m_parts)
    {
        if (!part.IsDrums())
        {
            tracks.insert(part.track);
        }
    }
    const auto groupOf = [hasTracks = tracks.size() > 1](const auto& source) {
        return hasTracks ? int{source.track} : int{source.channel};
    };
    struct Pitch
    {
        double sum{};
        int count{};
    };
    std::map<int, Pitch> pitches;
    for (const Note& note : notes)
    {
        if (note.channel != DrumChannel)
        {
            Pitch& pitch = pitches[groupOf(note)];
            pitch.sum += note.key;
            ++pitch.count;
        }
    }
    // The average of each group and the group, the highest one first.
    std::vector<std::pair<double, int>> heights;
    for (const auto& [group, pitch] : pitches)
    {
        heights.emplace_back(pitch.sum / pitch.count, group);
    }
    std::ranges::stable_sort(heights, std::ranges::greater{}, &std::pair<double, int>::first);
    for (Part& part : m_parts)
    {
        if (part.IsDrums())
        {
            continue;
        }
        const auto place = std::ranges::find(heights, groupOf(part), &std::pair<double, int>::second);
        part.voice = static_cast<int>(place - heights.begin());
        // What lies in between goes to the nearer hand.
        part.hand = heights.front().first - place->first > place->first - heights.back().first ? 1 : 0;
    }
}

const std::vector<Part>& PartList::All() const noexcept
{
    return m_parts;
}

uint16_t PartList::IndexOf(uint16_t track, uint8_t channel) const noexcept
{
    const size_t place = track * ChannelCount + channel;
    return place < m_indexes.size() ? m_indexes[place] : NoPart;
}

uint16_t PartList::IndexOf(const Note& note) const noexcept
{
    return IndexOf(note.track, note.channel);
}

} // namespace calloo
