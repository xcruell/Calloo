#pragma once

#include <cstddef>
#include <memory>
#include <span>
#include <string>

#include "Slipway.Core/Domain/FileError.h"
#include "Slipway.Core/Domain/Result.h"

struct tsf;

namespace calloo
{

// Beyond the 16 channels of a song, for what the user plays. The song never changes its sound or ends its notes.
inline constexpr int LiveChannel = 16;

class SoundFont;
using SoundFontRef = std::shared_ptr<SoundFont>;

// The instruments of a file, ready to play. Once a Synthesizer uses it, only the audio thread may touch it.
class SoundFont
{
public:
    struct Closer
    {
        void operator()(tsf* font) const noexcept;
    };
    using Font = std::unique_ptr<tsf, Closer>;

    // font never allocates again, neither for voices nor for channels.
    explicit SoundFont(Font font);

    // Any thread. Reads the whole file, which may take a while.
    [[nodiscard]] static slipway::Result<SoundFontRef> Load(const std::wstring& path);
    // The content of a file. path only appears in errors.
    [[nodiscard]] static slipway::Result<SoundFontRef> Read(std::span<const std::byte> bytes,
                                                            const std::wstring& path);

    // Without drums, their channel is silent. A piano would play nonsense.
    [[nodiscard]] bool HasDrums() const noexcept;
    [[nodiscard]] tsf* Handle() const noexcept;

private:
    Font m_font;
    bool m_hasDrums;
};

} // namespace calloo
