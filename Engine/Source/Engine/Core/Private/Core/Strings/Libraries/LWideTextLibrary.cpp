#include "Core/Strings/Libraries/LWideTextLibrary.h"

#if defined(_WIN32)
    #include <windows.h>

std::wstring LWideTextLibrary::FromUtf8(FStringView Text)
{
    // No letter takes more parts in UTF-16 than in UTF-8
    std::wstring Wide(static_cast<size_t>(Text.Len()), L'\0');
    Wide.resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, Text.GetData(), Text.Len(), Wide.data(), Text.Len())));
    return Wide;
}

FString LWideTextLibrary::ToUtf8(std::wstring_view Text)
{
    static constexpr size_t MostBytes = 3;
    const int Length = static_cast<int>(Text.size());
    std::string Utf8(Text.size() * MostBytes, '\0');
    Utf8.resize(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, Text.data(), Length, Utf8.data(), static_cast<int>(Utf8.size()), nullptr, nullptr)));
    return FString(MoveTemp(Utf8));
}

#endif
