#include "AgentPanel/Library/FAgentSession.h"

#include "Application/MApplication.h"
#include "MEditor.h"

void FAgentSession::Start(FAgentData& Data, MEditor& Editor)
{
    Data.Policy = Editor.GetApplication().GetSettings().Register<FString>(
        {
            .Name = "editor.AgentPolicy",
            .Description = "What an AI agent may do in the editor without asking: ask, destructive or all",
            .Options = {"ask", "destructive", "all"},
        },
        FString("destructive"));
}

void FAgentSession::Stop(MEditor& Editor)
{
    Editor.GetApplication().GetSettings().Unregister("editor.AgentPolicy");
}

int32 FAgentSession::GetPolicy(const FAgentData& Data)
{
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (Data.Policy.Get() == PolicyIds[Index])
        {
            return Index;
        }
    }
    return 1;
}

void FAgentSession::SetPolicy(MEditor& Editor, int32 Index)
{
    Editor.GetApplication().SetUserSetting("editor.AgentPolicy", PolicyIds[FMath::Clamp(Index, 0, 2)]);
}
