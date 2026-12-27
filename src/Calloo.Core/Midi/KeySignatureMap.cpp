#include "Midi/KeySignatureMap.h"

#include <algorithm>

namespace calloo
{

KeySignatureMap::KeySignatureMap(std::vector<KeySignature> signatures) : m_signatures{std::move(signatures)}
{
    std::ranges::stable_sort(m_signatures, {}, &KeySignature::tick);
}

bool KeySignatureMap::UsesFlats(int64_t tick) const noexcept
{
    const auto next = std::ranges::upper_bound(m_signatures, tick, {}, &KeySignature::tick);
    if (m_signatures.empty())
    {
        return false;
    }
    // What stands before the first one is most likely in the same key.
    return (next == m_signatures.begin() ? *next : *std::prev(next)).sharps < 0;
}

} // namespace calloo
