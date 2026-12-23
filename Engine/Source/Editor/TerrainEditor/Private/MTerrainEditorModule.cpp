#include "EditorRegistries/MEditorModes.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MGroundFinders.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "TerrainPanel/Library/FTerrainStrokes.h"
#include "TerrainPanel/UI/STerrainPanel.h"
#include "TerrainPieces/Library/FTerrainPieces.h"
#include "TerrainPieces/MTerrainPieces.h"

// The Terrain panel: brushes that sculpt and paint the ground in the viewport, and the pieces that are put on it
class MTerrainEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FTerrainPieces::RegisterPieces(Registries.AddRegistry<MTerrainPieces>());
        FGroundFinderDesc Ground;
        Ground.Id = "Terrain";
        Ground.Find = FTerrainStrokes::FindGroundPlace;
        Registries.GetRegistry<MGroundFinders>().Register(MoveTemp(Ground));
        FEditorToolDesc Desc;
        Desc.Id = STerrainPanel::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<STerrainPanel>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Desc));
        FEditorModeDesc Mode;
        Mode.Id = STerrainPanel::ModeId;
        Mode.Name = "Terrain";
        Mode.Description = "Makes ground: sculpts and paints it, and puts hills, roads and water on it.";
        Mode.Drawing = "M 2 20 L 9.5 4 L 14 13 L 16.5 9 L 22 20 Z M 6.5 10.5 L 9 12.5 L 12.5 10";
        Mode.Panel = STerrainPanel::ToolId;
        Mode.Order = 10;
        Registries.GetRegistry<MEditorModes>().Register(MoveTemp(Mode));
    }
};

IMPLEMENT_MODULE(MTerrainEditorModule)
