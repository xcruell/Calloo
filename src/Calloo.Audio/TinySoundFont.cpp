#include "TinySoundFont.h"

#include <algorithm>

// The one place that contains the code of TinySoundFont, and that may look into it.
#define TSF_NO_STDIO
#define TSF_IMPLEMENTATION
#include <TinySoundFont/tsf.h>

namespace calloo
{

void KeepInsideSamples(tsf* font, uint32_t sampleCount) noexcept
{
    for (int preset = 0; preset < font->presetNum; ++preset)
    {
        tsf_preset& instrument = font->presets[preset];
        for (int index = 0; index < instrument.regionNum; ++index)
        {
            tsf_region& region = instrument.regions[index];
            region.end = std::min(region.end, sampleCount - 1);
            // A region without samples falls silent at once.
            region.offset = std::min(region.offset, region.end);
            region.loop_start = std::min(region.loop_start, region.end);
            region.loop_end = std::min(region.loop_end, region.end);
        }
    }
}

} // namespace calloo
