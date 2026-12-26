#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "McpEditor/AssistantPanel/Tools/MAssistantTool.h"

// The AI Assistants window: an AI program that the person chose can ask the open editor, over the Model Context Protocol
class MMcpEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = MAssistantTool::ToolId;
        Desc.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MAssistantTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MMcpEditorModule)
