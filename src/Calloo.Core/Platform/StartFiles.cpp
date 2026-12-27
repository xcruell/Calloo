#include "Platform/StartFiles.h"

#include <filesystem>
#include <span>

#include <Windows.h>
#include <shellapi.h>
#include <wil/resource.h>
#include <wil/result.h>

namespace calloo
{

std::vector<std::wstring> StartFiles(const wchar_t* commandLine)
{
    int count = 0;
    const wil::unique_hlocal_ptr<PWSTR[]> arguments{CommandLineToArgvW(commandLine, &count)};
    THROW_LAST_ERROR_IF(!arguments);
    std::vector<std::wstring> files;
    bool isFirst = true;
    // The first one is the program.
    for (const std::wstring_view argument : std::span{arguments.get(), static_cast<size_t>(count)}.subspan(1))
    {
        const bool isMark = isFirst && argument == L"--";
        isFirst = false;
        if (!isMark && !argument.empty())
        {
            std::error_code error;
            const std::filesystem::path complete = std::filesystem::absolute(argument, error);
            // Not a path at all. Opening it then reports the error.
            files.push_back(error ? std::wstring{argument} : complete.lexically_normal().wstring());
        }
    }
    return files;
}

} // namespace calloo
