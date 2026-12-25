#include "Assistants/MAssistantHost.h"

#include "Misc/Library/FSystem.h"
#include "Platform/MLocalPipe.h"

MAssistantHost::MAssistantHost(FStringView ContentDirectory)
    : PipeName(MLocalPipe::MakeName("assistant", ContentDirectory))
{
}

MAssistantHost::~MAssistantHost() = default;

void MAssistantHost::Update(bool bOpen)
{
    if (!bOpen)
    {
        Pipe.Reset();
        Problem = FString();
        TriedAt = 0;
        ActiveAt = 0;
        bWaiting = false;
        return;
    }
    if (!Pipe.IsValid())
    {
        if (TriedAt != 0 && FSystem::GetSecondsSince(TriedAt) < RetrySeconds)
        {
            return;
        }
        TriedAt = FSystem::GetMonotonicNanoseconds();
        TResult<TUniquePtr<MLocalPipe>> Opened = MLocalPipe::Listen(PipeName);
        Problem = Opened.IsError() ? FString("Another editor of this project already answers AI programs. Close it to use this one.") : FString();
        if (Opened.IsError())
        {
            return;
        }
        Pipe = Opened.StealValue();
    }

    if (!Pipe->Update())
    {
        ActiveAt = 0;
        bWaiting = false;
        return;
    }
    if (ActiveAt == 0)
    {
        ActiveAt = FSystem::GetMonotonicNanoseconds();
    }

    // The other side leaves when it has its answer. One that does not would keep the others out
    if (!bWaiting && FSystem::GetSecondsSince(ActiveAt) > IdleSeconds)
    {
        Pipe->Disconnect();
        ActiveAt = 0;
    }
}

TOptional<FString> MAssistantHost::TakeRequest()
{
    if (!Pipe.IsValid() || bWaiting)
    {
        return {};
    }
    TOptional<FString> Request = Pipe->ReadLine();
    if (!Request.IsSet())
    {
        return {};
    }

    // An empty line tells the other side that its request was taken. One that gave up was told that nothing was done, so
    // nothing is
    Pipe->WriteLine("");
    if (!Pipe->Update())
    {
        ActiveAt = 0;
        return {};
    }
    bWaiting = true;
    return Request;
}

void MAssistantHost::Answer(FStringView Text)
{
    if (!bWaiting)
    {
        return;
    }
    Pipe->WriteLine(Text);
    (void)Pipe->Update();
    ActiveAt = FSystem::GetMonotonicNanoseconds();
    bWaiting = false;
}
