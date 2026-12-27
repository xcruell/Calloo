#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace calloo::tests
{

// The content of a file with one instrument, a sine that repeats. The tables stand at its end.
[[nodiscard]] std::vector<std::byte> SoundFontFile(uint16_t sampleType = 1);

inline constexpr size_t TablesSize = 414;

} // namespace calloo::tests
