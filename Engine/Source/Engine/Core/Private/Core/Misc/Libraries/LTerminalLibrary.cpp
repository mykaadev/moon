#include "Core/Misc/Libraries/LTerminalLibrary.h"

#include "Core/Strings/Libraries/LWideTextLibrary.h"

#include <cstdio>
#include <iostream>
#include <string>

#if defined(_WIN32)
    #include <windows.h>
#endif

void LTerminalLibrary::WriteLine(FStringView Text, bool bError)
{
#if defined(_WIN32)
    // A window reads bytes in its own code page, so it gets UTF-16. A file or another program gets UTF-8
    const HANDLE Window = GetStdHandle(bError ? STD_ERROR_HANDLE : STD_OUTPUT_HANDLE);
    DWORD Mode;
    if (GetConsoleMode(Window, &Mode))
    {
        const std::wstring Line = LWideTextLibrary::FromUtf8(Text) + L'\n';
        DWORD Written;
        WriteConsoleW(Window, Line.data(), static_cast<DWORD>(Line.size()), &Written, nullptr);
        return;
    }
#endif
    std::FILE* const Stream = bError ? stderr : stdout;
    std::fwrite(Text.GetData(), 1, static_cast<size_t>(Text.Len()), Stream);
    std::fputc('\n', Stream);
    std::fflush(Stream);
}

#if defined(_WIN32)
/** The next line that a person types into Window */
static TOptional<FString> ReadTypedLine(HANDLE Window)
{
    std::wstring Line;
    while (!Line.ends_with(L'\n'))
    {
        wchar_t Part[256];
        DWORD Count = 0;
        if (!ReadConsoleW(Window, Part, static_cast<DWORD>(std::size(Part)), &Count, nullptr) || Count == 0)
        {
            return {};
        }
        Line.append(Part, Count);
    }

    // Ctrl+Z ends the input
    if (Line.starts_with(L'\x1A'))
    {
        return {};
    }
    return LWideTextLibrary::ToUtf8(std::wstring_view(Line).substr(0, Line.find_first_of(L"\r\n")));
}
#endif

TOptional<FString> LTerminalLibrary::ReadLine()
{
#if defined(_WIN32)
    const HANDLE Window = GetStdHandle(STD_INPUT_HANDLE);
    DWORD Mode;
    if (GetConsoleMode(Window, &Mode))
    {
        return ReadTypedLine(Window);
    }
#endif
    std::string Line;
    if (!std::getline(std::cin, Line))
    {
        return {};
    }
    return FString(MoveTemp(Line));
}

void LTerminalLibrary::CloseOwnWindow()
{
#if defined(_WIN32)
    // Only this program is in the window when it was made for it
    DWORD Others[2];
    if (GetConsoleProcessList(Others, 2) == 1)
    {
        FreeConsole();
    }
#endif
}
