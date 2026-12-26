#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "LocalizationEditor/LocalizationPanel/Tools/MLocalizationTool.h"

// The Localization window: the texts of the project for players, and their translations
class MLocalizationEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = MLocalizationTool::ToolId;
        Desc.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MLocalizationTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MLocalizationEditorModule)
