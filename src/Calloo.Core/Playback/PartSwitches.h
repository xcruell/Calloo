#pragma once

#include "Midi/PartList.h"

namespace calloo
{

// Which parts of a song the user hears and sees. The two are independent of each other.
struct PartSwitches
{
    PartSet silent;
    PartSet hidden;
    // As long as there is one of these, all others are neither heard nor seen.
    PartSet alone;

    [[nodiscard]] PartSet Muted() const noexcept
    {
        return alone.any() ? silent | ~alone : silent;
    }

    [[nodiscard]] PartSet Unseen() const noexcept
    {
        return alone.any() ? hidden | ~alone : hidden;
    }
};

} // namespace calloo
