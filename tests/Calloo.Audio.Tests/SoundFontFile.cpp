#include "SoundFontFile.h"

#include <cmath>
#include <cstring>
#include <initializer_list>
#include <numbers>
#include <string_view>

namespace calloo::tests
{

namespace
{

using Bytes = std::vector<std::byte>;

void Append(Bytes& target, const Bytes& part)
{
    target.insert(target.end(), part.begin(), part.end());
}

template <typename Value> Bytes Number(Value value)
{
    Bytes bytes(sizeof(Value));
    std::memcpy(bytes.data(), &value, sizeof(Value));
    return bytes;
}

Bytes Words(std::initializer_list<int> values)
{
    Bytes bytes;
    for (const int value : values)
    {
        Append(bytes, Number(static_cast<uint16_t>(value)));
    }
    return bytes;
}

Bytes Text(std::string_view text, size_t size)
{
    Bytes bytes(size);
    std::memcpy(bytes.data(), text.data(), text.size());
    return bytes;
}

Bytes Joined(std::initializer_list<Bytes> parts)
{
    Bytes bytes;
    for (const Bytes& part : parts)
    {
        Append(bytes, part);
    }
    return bytes;
}

Bytes Chunk(std::string_view name, const Bytes& content)
{
    return Joined({Text(name, 4), Number(static_cast<uint32_t>(content.size())), content});
}

} // namespace

std::vector<std::byte> SoundFontFile(uint16_t sampleType)
{
    constexpr uint32_t Period = 100;
    constexpr uint32_t SampleCount = Period * 20;
    constexpr uint32_t SampleRate = 26163;
    Bytes samples;
    for (uint32_t index = 0; index < SampleCount; ++index)
    {
        const double angle = 2 * std::numbers::pi * index / Period;
        Append(samples, Number(static_cast<int16_t>(20'000 * std::sin(angle))));
    }
    const Bytes nothing(12);
    const Bytes tables =
        Joined({Text("pdta", 4),
                Chunk("phdr", Joined({Text("Sine", 20), Words({0, 0, 0}), nothing, Text("EOP", 20),
                                      Words({0, 0, 1}), nothing})),
                Chunk("pbag", Words({0, 0, 1, 0})), Chunk("pmod", Bytes(10)),
                // The instrument 0.
                Chunk("pgen", Words({41, 0, 0, 0})),
                Chunk("inst", Joined({Text("Sine", 20), Words({0}), Text("EOI", 20), Words({1})})),
                Chunk("ibag", Words({0, 0, 2, 0})), Chunk("imod", Bytes(10)),
                // Repeats, and plays the sample 0.
                Chunk("igen", Words({54, 1, 53, 0, 0, 0})),
                Chunk("shdr", Joined({Text("Sine", 20), Number(0u), Number(SampleCount), Number(Period),
                                      Number(SampleCount - Period), Number(SampleRate),
                                      Words({60, 0, sampleType}), Text("EOS", 20), Bytes(26)}))});
    return Chunk("RIFF",
                 Joined({Text("sfbk", 4), Chunk("LIST", Joined({Text("sdta", 4), Chunk("smpl", samples)})),
                         Chunk("LIST", tables)}));
}

} // namespace calloo::tests
