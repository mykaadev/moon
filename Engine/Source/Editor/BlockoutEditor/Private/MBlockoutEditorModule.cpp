#include "BlockoutPanel/UI/SBlockoutPanel.h"
#include "EditorRegistries/MEditorModes.h"
#include "EditorRegistries/MEditorTools.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// Blockout mode: draws shapes in the viewport, and pulls, cuts and joins them
class MBlockoutEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = SBlockoutPanel::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<SBlockoutPanel>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Desc));
        FEditorModeDesc Mode;
        Mode.Id = SBlockoutPanel::ModeId;
        Mode.Name = "Blockout";
        Mode.Description = "Builds levels of simple shapes: draws them, and pulls, cuts and joins them.";
        Mode.Icon = EUIIcon::Box;
        Mode.Panel = SBlockoutPanel::ToolId;
        Mode.Order = 20;
        Registries.GetRegistry<MEditorModes>().Register(MoveTemp(Mode));
    }
};

IMPLEMENT_MODULE(MBlockoutEditorModule)
