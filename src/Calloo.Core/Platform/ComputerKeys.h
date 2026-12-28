#pragma once

#include <cstdint>
#include <string>

namespace calloo
{

// Where the key lies, as a scan code of Windows. 0 if the keyboard has none.
[[nodiscard]] uint32_t ScanCodeOfKey(uint32_t virtualKey) noexcept;

// What is written on the key, in the layout that the user has chosen in Windows.
[[nodiscard]] std::wstring TextOnKey(uint32_t scanCode);

} // namespace calloo
