#include "Platform/ComputerKeys.h"

#include <Windows.h>

namespace calloo
{

uint32_t ScanCodeOfKey(uint32_t virtualKey) noexcept
{
    return MapVirtualKeyW(virtualKey, MAPVK_VK_TO_VSC);
}

std::wstring TextOnKey(uint32_t scanCode)
{
    // The uppermost bit says that the character waits for a second one, like an accent.
    constexpr UINT OnlyCharacter = 0x7FFF'FFFF;
    const UINT character =
        MapVirtualKeyW(MapVirtualKeyW(scanCode, MAPVK_VSC_TO_VK), MAPVK_VK_TO_CHAR) & OnlyCharacter;
    return character == 0 ? std::wstring{} : std::wstring(1, static_cast<wchar_t>(character));
}

} // namespace calloo
