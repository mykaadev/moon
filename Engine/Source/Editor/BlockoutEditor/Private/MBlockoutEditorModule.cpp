#include "BlockoutEditor/BlockoutPanel/Tools/MBlockoutTool.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"

// Blockout mode: draws shapes in the viewport, and pulls, cuts and joins them
class MBlockoutEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = MBlockoutTool::ToolId;
        Desc.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MBlockoutTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Desc));
        FEditorModeDesc Mode;
        Mode.Id = MBlockoutTool::ModeId;
        Mode.Name = "Blockout";
        Mode.Description = "Builds levels of simple shapes: draws them, and pulls, cuts and joins them.";
        Mode.Icon = EUIIcon::Box;
        Mode.Panel = MBlockoutTool::ToolId;
        Mode.Order = 20;
        Registries.GetRegistry<MEditorModeRegistry>().Register(MoveTemp(Mode));
    }
};

IMPLEMENT_MODULE(MBlockoutEditorModule)
