#include "Misc/FCheck.h"

#include "Logging/FLog.h"

#include <cstdlib>

void FCheck::Fail(const char* Expression, const char* File, int32 Line, const char* Message)
{
    if (Message == nullptr || Message[0] == '\0')
    {
        FLog::Error(LogCore, "Check failed: {} ({}:{}).", Expression, File, Line);
    }
    else
    {
        FLog::Error(LogCore, "Check failed: {} ({}:{}). {}", Expression, File, Line, Message);
    }

    // Under a debugger this stops here, with the failing call on the stack
    std::abort();
}
