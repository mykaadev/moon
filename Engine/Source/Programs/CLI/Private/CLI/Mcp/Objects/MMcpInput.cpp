#include "CLI/Mcp/Objects/MMcpInput.h"

#include "Core/Json/Libraries/LJsonReaderLibrary.h"
#include "Core/Misc/Libraries/LTerminalLibrary.h"

MMcpInput::MMcpInput()
    : Reader([this]()
    {
        ReadLines();
    })
{
}

MMcpInput::~MMcpInput()
{
    Reader.join();
}

void MMcpInput::ReadLines()
{
    while (TOptional<FString> Line = LTerminalLibrary::ReadLine())
    {
        const MScopeLock Lock(Mutex);
        Lines.Add(MoveTemp(Line.GetValue()));
    }
    const MScopeLock Lock(Mutex);
    bEnded = true;
}

TOptional<FString> MMcpInput::TakeLine()
{
    const MScopeLock Lock(Mutex);
    if (Lines.IsEmpty())
    {
        return {};
    }
    const FString Line = Lines[0];
    Lines.RemoveAt(0);
    return Line;
}

bool MMcpInput::HasEnded()
{
    const MScopeLock Lock(Mutex);
    return bEnded && Lines.IsEmpty();
}

bool MMcpInput::IsCancelled(const FJsonValue& Id)
{
    const MScopeLock Lock(Mutex);
    for (const FString& Line : Lines)
    {
        if (!Line.Contains("notifications/cancelled"))
        {
            continue;
        }
        const TResult<FJsonValue> Message = LJsonReaderLibrary::Read(Line);
        const FJsonValue* const Inputs = Message.IsOk() ? Message->Find("params") : nullptr;
        const FJsonValue* const Cancelled = Inputs != nullptr ? Inputs->Find("requestId") : nullptr;
        if (Cancelled != nullptr && Cancelled->ToText() == Id.ToText())
        {
            return true;
        }
    }
    return bEnded;
}
