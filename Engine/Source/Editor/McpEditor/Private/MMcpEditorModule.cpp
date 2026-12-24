#include "AssistantPanel/UI/SAssistantPanel.h"
#include "EditorRegistries/MEditorTools.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The AI Assistants window: an AI program that the person chose can ask the open editor, over the Model Context Protocol
class MMcpEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = SAssistantPanel::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<SAssistantPanel>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MMcpEditorModule)
