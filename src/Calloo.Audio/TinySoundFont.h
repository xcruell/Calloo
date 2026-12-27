#pragma once

#include <cstdint>

struct tsf;

namespace calloo
{

// TinySoundFont believes a file where its samples begin and end, and also looks at the one after the last.
// Cuts off whatever would lie outside.
void KeepInsideSamples(tsf* font, uint32_t sampleCount) noexcept;

} // namespace calloo
