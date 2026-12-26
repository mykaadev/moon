#include "CLI/Mcp/Objects/MEditorLink.h"

#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Platform/Objects/MLocalPipe.h"

/** What the client is told when no editor listens */
static constexpr FStringView Closed = "The editor does not answer. Ask the person to open the project in the moon editor, and to choose Read or Full "
                                      "in Window > AI Assistants.";

MEditorLink::MEditorLink(FStringView ContentDirectory)
    : PipeName(MLocalPipe::MakeName("assistant", ContentDirectory))
{
}

TResult<TUniquePtr<MLocalPipe>> MEditorLink::Connect(const TFunction<bool()>& IsCancelled) const
{
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    while (true)
    {
        TResult<TUniquePtr<MLocalPipe>> Pipe = MLocalPipe::Connect(PipeName);
        if (Pipe.IsOk())
        {
            return Pipe;
        }

        // Somebody else who asks makes it busy for a moment
        const bool bExists = MLocalPipe::Exists(PipeName);
        if (LSystemLibrary::GetSecondsSince(Start) > (bExists || bAnswered ? RestartSeconds : 0.5))
        {
            return bExists ? MakeError("{}", Pipe.GetError().Message) : MakeError("{}", Closed);
        }
        if (IsCancelled())
        {
            return MakeError("Cancelled.");
        }
        LSystemLibrary::Sleep(LookSeconds * 10.0);
    }
}

TResult<FString> MEditorLink::Ask(FStringView Request, const TFunction<bool()>& IsCancelled)
{
    TResult<TUniquePtr<MLocalPipe>> Connected = Connect(IsCancelled);
    ENGINE_RETURN_IF_ERROR(Connected);
    const TUniquePtr<MLocalPipe> Pipe = Connected.StealValue();
    Pipe->WriteLine(Request);

    // The editor sends an empty line when it begins, then its answer
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    bool bBegan = false;
    while (true)
    {
        const bool bOpen = Pipe->Update();
        if (TOptional<FString> Line = Pipe->ReadLine())
        {
            if (!Line->IsEmpty())
            {
                bAnswered = true;
                return MoveTemp(Line.GetValue());
            }
            bBegan = true;
            continue;
        }
        if (!bOpen)
        {
            return MakeError("The editor closed before it answered. If it starts again after a build, ask again.");
        }
        if (IsCancelled())
        {
            return MakeError("Cancelled.");
        }
        if (!bBegan && LSystemLibrary::GetSecondsSince(Start) > BeginSeconds)
        {
            return MakeError("The editor is minimized or busy, so nothing was done. Ask the person to show its window, then ask again.");
        }
        LSystemLibrary::Sleep(LookSeconds);
    }
}
