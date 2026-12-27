#pragma once

#include <cstdint>
#include <vector>

namespace calloo
{

struct KeySignature
{
    int64_t tick{};
    // Below 0, so many flats. Above, so many sharps.
    int sharps{};
};

// Tells which way the notes are written.
class KeySignatureMap
{
public:
    explicit KeySignatureMap(std::vector<KeySignature> signatures);

    // Whether black keys are lowered notes. Without a signature, they are raised ones.
    [[nodiscard]] bool UsesFlats(int64_t tick) const noexcept;

private:
    std::vector<KeySignature> m_signatures;
};

} // namespace calloo
