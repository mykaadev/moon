#include "Misc/Library/FTerminal.h"

#include <cstdio>
#include <iostream>
#include <string>

void FTerminal::WriteLine(FStringView Text, bool bError)
{
    std::FILE* const Stream = bError ? stderr : stdout;
    std::fwrite(Text.GetData(), 1, static_cast<size_t>(Text.Len()), Stream);
    std::fputc('\n', Stream);
    std::fflush(Stream);
}

TOptional<FString> FTerminal::ReadLine()
{
    std::string Line;
    if (!std::getline(std::cin, Line))
    {
        return {};
    }
    return FString(MoveTemp(Line));
}
