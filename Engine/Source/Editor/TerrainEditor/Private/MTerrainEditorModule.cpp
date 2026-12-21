#include "EditorRegistries/MEditorTools.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "TerrainPanel/UI/STerrainPanel.h"

// The Terrain panel, whose brushes sculpt the ground in the viewport
class MTerrainEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Desc;
        Desc.Id = STerrainPanel::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<STerrainPanel>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MTerrainEditorModule)
