#pragma once

#include <string>
#include <vector>

namespace calloo
{

// The files in Calloo.exe [--] <file> [<file> ...], with complete paths. Everything is a file, also what
// starts with a dash: there are no options.
[[nodiscard]] std::vector<std::wstring> StartFiles(const wchar_t* commandLine);

} // namespace calloo
