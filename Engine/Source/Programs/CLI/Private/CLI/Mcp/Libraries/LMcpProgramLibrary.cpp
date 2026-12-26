#include "CLI/Mcp/Libraries/LMcpProgramLibrary.h"

#include "CLI/Mcp/Objects/MEditorLink.h"
#include "CLI/Mcp/Objects/MMcpInput.h"
#include "CLI/Mcp/Objects/MMcpServer.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Misc/Libraries/LTerminalLibrary.h"

void LMcpProgramLibrary::Run(FStringView ContentDirectory)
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
            LSystemLibrary::Sleep(0.005);
            continue;
        }

        // A client that gave up on a request gets no answer to it
        bCancelled = false;
        if (const TOptional<FString> Answer = Server.Answer(Line.GetValue()); Answer.IsSet() && !bCancelled)
        {
            LTerminalLibrary::WriteLine(Answer.GetValue());
        }
    }
}
