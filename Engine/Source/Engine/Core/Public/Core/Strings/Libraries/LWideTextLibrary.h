#pragma once

#include "Core/Strings/Types/FString.h"
#include "Core/Strings/Types/FStringView.h"

#include <string>
#include <string_view>

#if defined(_WIN32)

// Text as Windows takes and gives it, in UTF-16. The functions of Windows that take a char use the code page of the
// computer instead, which lacks most letters
class LWideTextLibrary final
{
public: // Functions
    LWideTextLibrary() = delete;

    /** Text for Windows */
    [[nodiscard]] static std::wstring FromUtf8(FStringView Text);

    /** Text from Windows */
    [[nodiscard]] static FString ToUtf8(std::wstring_view Text);
};

#endif
