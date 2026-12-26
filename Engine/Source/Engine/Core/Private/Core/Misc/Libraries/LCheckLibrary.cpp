#include "Core/Misc/Libraries/LCheckLibrary.h"

#include "Core/Logging/Libraries/LLogLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

#include <cstdlib>

bool LCheckLibrary::Report(const char* Expression, const char* File, int32 Line, const char* Message)
{
    if (Message == nullptr || Message[0] == '\0')
    {
        LLogLibrary::Error(LogCore, "Check failed: {} ({}:{}).", Expression, File, Line);
    }
    else
    {
        LLogLibrary::Error(LogCore, "Check failed: {} ({}:{}). {}", Expression, File, Line, Message);
    }

    return LSystemLibrary::IsDebuggerAttached();
}

void LCheckLibrary::Stop()
{
    std::abort();
}
