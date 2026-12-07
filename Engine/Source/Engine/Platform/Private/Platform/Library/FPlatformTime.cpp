#include "Platform/Library/FPlatformTime.h"

#include <SDL3/SDL.h>

uint64 FPlatformTime::GetNanoseconds()
{
    return SDL_GetTicksNS();
}

double FPlatformTime::GetSecondsSince(uint64 Start)
{
    return static_cast<double>(GetNanoseconds() - Start) / 1.0e9;
}

void FPlatformTime::Sleep(uint32 Milliseconds)
{
    SDL_Delay(Milliseconds);
}

FString FPlatformTime::GetFileTimeStamp()
{
    SDL_Time Now = 0;
    SDL_DateTime Date{};
    if (!SDL_GetCurrentTime(&Now) || !SDL_TimeToDateTime(Now, &Date, true))
    {
        Date = SDL_DateTime{};
    }
    return FString::Format("{:04}-{:02}-{:02} {:02}-{:02}-{:02}", Date.year, Date.month, Date.day, Date.hour, Date.minute, Date.second);
}
