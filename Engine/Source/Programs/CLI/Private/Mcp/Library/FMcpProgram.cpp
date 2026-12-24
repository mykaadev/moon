#include "Mcp/Library/FMcpProgram.h"

#include "Mcp/MEditorLink.h"
#include "Mcp/MMcpInput.h"
#include "Mcp/MMcpServer.h"
#include "Misc/Library/FSystem.h"
#include "Misc/Library/FTerminal.h"

void FMcpProgram::Run(FStringView ContentDirectory)
{
    MEditorLink Editor(ContentDirectory);
    MMcpInput Input;
    bool bCancelled = false;
    MMcpServer Server([&Editor, &Input, &bCancelled](const FString& Request, const FJsonValue& Id)
    {
        return Editor.Ask(Request, [&Input, &bCancelled, &Id]()
        {
            bCancelled = Input.IsCancelled(Id);
            return bCancelled;
        });
    });
    while (!Input.HasEnded())
    {
        const TOptional<FString> Line = Input.TakeLine();
        if (!Line.IsSet())
        {
            FSystem::Sleep(0.005);
            continue;
        }

        // A client that gave up on a request gets no answer to it
        bCancelled = false;
        if (const TOptional<FString> Answer = Server.Answer(Line.GetValue()); Answer.IsSet() && !bCancelled)
        {
            FTerminal::WriteLine(Answer.GetValue());
        }
    }
}
