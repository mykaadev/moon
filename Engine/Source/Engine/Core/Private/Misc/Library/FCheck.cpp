#include "Misc/Library/FCheck.h"

#include "Logging/Library/FLog.h"
#include "Misc/Library/FSystem.h"

#include <cstdlib>

bool FCheck::Report(const char* Expression, const char* File, int32 Line, const char* Message)
{
    if (Message == nullptr || Message[0] == '\0')
    {
        FLog::Error(LogCore, "Check failed: {} ({}:{}).", Expression, File, Line);
    }
    else
    {
        FLog::Error(LogCore, "Check failed: {} ({}:{}). {}", Expression, File, Line, Message);
    }

    return FSystem::IsDebuggerAttached();
}

void FCheck::Stop()
{
    std::abort();
}
