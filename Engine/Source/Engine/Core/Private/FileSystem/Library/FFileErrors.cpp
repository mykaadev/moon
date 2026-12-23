#include "FileSystem/Library/FFileErrors.h"

#include "Strings/Library/FWideText.h"

#if defined(_WIN32)
    #include <windows.h>
#endif

FString FFileErrors::GetReason(const std::error_condition& Error)
{
#if defined(_WIN32)
    // The library asks Windows for the text in the code page of the computer
    if (Error.category() == std::system_category())
    {
        wchar_t Text[512];
        const DWORD Length = FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, static_cast<DWORD>(Error.value()),
            MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), Text, static_cast<DWORD>(std::size(Text)), nullptr);
        if (Length > 0)
        {
            const FString Reason = FWideText::ToUtf8(std::wstring_view(Text, Length)).TrimStartAndEnd();
            return Reason.EndsWith(".") ? Reason.LeftChop(1) : Reason;
        }
    }
#endif
    return FString(Error.message());
}
