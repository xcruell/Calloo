#include "SoundFontCheck.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <string_view>
#include <vector>

namespace calloo
{

namespace
{

using Bytes = std::span<const std::byte>;

constexpr uint16_t InstrumentGenerator = 41;
constexpr uint16_t SampleGenerator = 53;
constexpr uint16_t PackedSample = 0x10;
// Large collections have about 50,000 regions. A small damaged file could ask for billions.
constexpr uint64_t MostRegions = 1'000'000;
constexpr size_t MostPresets = 16'384;

template <typename Value> Value ReadAt(Bytes bytes, size_t offset)
{
    Value value{};
    std::memcpy(&value, bytes.subspan(offset, sizeof(Value)).data(), sizeof(Value));
    return value;
}

struct Chunk
{
    std::string_view name;
    Bytes content;
};

// Takes the first chunk from the bytes. Empty if there is none or it is longer than what is left.
std::optional<Chunk> TakeChunk(Bytes& bytes)
{
    constexpr size_t NameSize = 4;
    constexpr size_t HeaderSize = NameSize + sizeof(uint32_t);
    if (bytes.size() < HeaderSize)
    {
        return std::nullopt;
    }
    const auto size = ReadAt<uint32_t>(bytes, NameSize);
    if (size > bytes.size() - HeaderSize)
    {
        return std::nullopt;
    }
    Chunk chunk{{reinterpret_cast<const char*>(bytes.data()), NameSize}, bytes.subspan(HeaderSize, size)};
    bytes = bytes.subspan(HeaderSize + size);
    if (chunk.name == "RIFF" || chunk.name == "LIST")
    {
        // Their real name is the beginning of the content.
        if (size < NameSize)
        {
            return std::nullopt;
        }
        chunk.name = {reinterpret_cast<const char*>(chunk.content.data()), NameSize};
        chunk.content = chunk.content.subspan(NameSize);
    }
    return chunk;
}

// Records of the same size. The last one only marks the end.
struct Table
{
    std::string_view name;
    size_t recordSize;
    Bytes bytes{};

    [[nodiscard]] size_t Count() const
    {
        return bytes.size() / recordSize;
    }

    template <typename Value> [[nodiscard]] Value Read(size_t record, size_t offset) const
    {
        return ReadAt<Value>(bytes, record * recordSize + offset);
    }
};

struct Tables
{
    Table presets{"phdr", 38};
    Table presetZones{"pbag", 4};
    Table presetModulators{"pmod", 10};
    Table presetGenerators{"pgen", 4};
    Table instruments{"inst", 22};
    Table instrumentZones{"ibag", 4};
    Table instrumentModulators{"imod", 10};
    Table instrumentGenerators{"igen", 4};
    Table samples{"shdr", 46};

    [[nodiscard]] std::array<Table*, 9> All()
    {
        return {&presets,     &presetZones,     &presetModulators,     &presetGenerators,
                &instruments, &instrumentZones, &instrumentModulators, &instrumentGenerators,
                &samples};
    }

    // False if one is missing, stands there twice or has half a record.
    [[nodiscard]] bool Collect(Bytes bytes)
    {
        while (const std::optional<Chunk> chunk = TakeChunk(bytes))
        {
            const auto all = All();
            const auto table = std::ranges::find(all, chunk->name, &Table::name);
            if (table == all.end())
            {
                continue;
            }
            if (!(*table)->bytes.empty() || chunk->content.size() % (*table)->recordSize != 0)
            {
                return false;
            }
            (*table)->bytes = chunk->content;
        }
        return std::ranges::all_of(All(), [](const Table* table) { return table->Count() > 0; });
    }
};

// Each record says where its part of the next table begins, and the following record says where it ends.
bool IsInOrder(const Table& table, size_t offset, const Table& next)
{
    uint16_t last = 0;
    for (size_t record = 0; record < table.Count(); ++record)
    {
        const auto start = table.Read<uint16_t>(record, offset);
        if (start < last || start >= next.Count())
        {
            return false;
        }
        last = start;
    }
    return true;
}

constexpr size_t PresetZoneOffset = 24;
constexpr size_t InstrumentZoneOffset = 20;

// How many regions each instrument has. Empty if one of them uses a sample that does not exist.
std::optional<std::vector<uint64_t>> CountRegions(const Tables& tables)
{
    std::vector<uint64_t> regions(tables.instruments.Count() - 1);
    for (size_t instrument = 0; instrument < regions.size(); ++instrument)
    {
        const auto zone = [&](size_t record) {
            return tables.instruments.Read<uint16_t>(record, InstrumentZoneOffset);
        };
        const auto first = tables.instrumentZones.Read<uint16_t>(zone(instrument), 0);
        const auto end = tables.instrumentZones.Read<uint16_t>(zone(instrument + 1), 0);
        for (size_t generator = first; generator < end; ++generator)
        {
            if (tables.instrumentGenerators.Read<uint16_t>(generator, 0) != SampleGenerator)
            {
                continue;
            }
            if (tables.instrumentGenerators.Read<uint16_t>(generator, 2) >= tables.samples.Count())
            {
                return std::nullopt;
            }
            ++regions[instrument];
        }
    }
    return regions;
}

bool ArePresetsUsable(const Tables& tables)
{
    if (tables.presets.Count() < 2 || tables.presets.Count() > MostPresets)
    {
        return false;
    }
    const std::optional<std::vector<uint64_t>> regions = CountRegions(tables);
    if (!regions)
    {
        return false;
    }
    uint64_t all = 0;
    const auto zone = [&](size_t record) { return tables.presets.Read<uint16_t>(record, PresetZoneOffset); };
    const auto first = tables.presetZones.Read<uint16_t>(zone(0), 0);
    const auto end = tables.presetZones.Read<uint16_t>(zone(tables.presets.Count() - 1), 0);
    for (size_t generator = first; generator < end; ++generator)
    {
        if (tables.presetGenerators.Read<uint16_t>(generator, 0) == InstrumentGenerator)
        {
            const auto instrument = tables.presetGenerators.Read<uint16_t>(generator, 2);
            // The last record is no instrument, but the library would take it for one.
            if (instrument >= regions->size())
            {
                return false;
            }
            all += (*regions)[instrument];
        }
    }
    return all > 0 && all <= MostRegions;
}

} // namespace

SoundFontFacts CheckSoundFont(Bytes bytes)
{
    const std::optional<Chunk> file = TakeChunk(bytes);
    if (!file || file->name != "sfbk")
    {
        return {};
    }
    Tables tables;
    bool hasTables = false;
    uint32_t sampleCount = 0;
    Bytes rest = file->content;
    while (const std::optional<Chunk> list = TakeChunk(rest))
    {
        if (list->name == "pdta")
        {
            if (hasTables || !tables.Collect(list->content))
            {
                return {};
            }
            hasTables = true;
        }
        else if (list->name == "sdta")
        {
            Bytes parts = list->content;
            while (const std::optional<Chunk> part = TakeChunk(parts))
            {
                if (part->name == "smpl" && sampleCount == 0)
                {
                    sampleCount = static_cast<uint32_t>(part->content.size() / sizeof(int16_t));
                }
            }
        }
    }
    if (!hasTables || sampleCount == 0 || !IsInOrder(tables.presets, PresetZoneOffset, tables.presetZones) ||
        !IsInOrder(tables.presetZones, 0, tables.presetGenerators) ||
        !IsInOrder(tables.instruments, InstrumentZoneOffset, tables.instrumentZones) ||
        !IsInOrder(tables.instrumentZones, 0, tables.instrumentGenerators) || !ArePresetsUsable(tables))
    {
        return {};
    }
    constexpr size_t SampleTypeOffset = 44;
    for (size_t sample = 0; sample + 1 < tables.samples.Count(); ++sample)
    {
        if ((tables.samples.Read<uint16_t>(sample, SampleTypeOffset) & PackedSample) != 0)
        {
            return {SoundFontState::Packed, sampleCount};
        }
    }
    return {SoundFontState::Usable, sampleCount};
}

} // namespace calloo
