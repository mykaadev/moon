#include "EditorRegistries/MEditorTools.h"
#include "LocalizationPanel/UI/SLocalizationPanel.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The Localization window: the texts of the project for players, and their translations
class MLocalizationEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = SLocalizationPanel::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<SLocalizationPanel>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MLocalizationEditorModule)
