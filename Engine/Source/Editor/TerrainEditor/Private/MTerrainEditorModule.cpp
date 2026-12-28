#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGroundFinderRegistry.h"
#include "Terrain/Components/CAreaComponent.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "TerrainEditor/TerrainPanel/Libraries/LTerrainStrokesLibrary.h"
#include "TerrainEditor/TerrainPanel/Tools/MTerrainTool.h"
#include "TerrainEditor/TerrainPieces/Libraries/LTerrainPiecesLibrary.h"
#include "TerrainEditor/TerrainPieces/Registries/MTerrainPieceRegistry.h"
#include "World/Objects/MWorld.h"

// The Terrain panel: brushes that sculpt and paint the ground in the viewport, and the pieces that are put on it
class MTerrainEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        LTerrainPiecesLibrary::RegisterPieces(Registries.AddRegistry<MTerrainPieceRegistry>());
        FGroundFinderDesc Ground;
        Ground.Id = "Terrain";
        Ground.Find = LTerrainStrokesLibrary::FindGroundPlace;
        Registries.GetRegistry<MGroundFinderRegistry>().Register(MoveTemp(Ground));
        MEntityKindRegistry& Kinds = Registries.GetRegistry<MEntityKindRegistry>();
        FEntityKindDesc Terrain = FEntityKindDesc::Of<CTerrainComponent>("Terrain", 30);
        Terrain.Color = &FUIColors::EntityTerrain;
        Terrain.bOutlinesHover = false;
        Kinds.Register(MoveTemp(Terrain));
        FEntityKindDesc Area = FEntityKindDesc::Of<CAreaComponent>("Area", 50);
        Area.Color = &FUIColors::EntityArea;
        Kinds.Register(MoveTemp(Area));
        FEditorToolDesc Desc;
        Desc.Id = MTerrainTool::ToolId;
        Desc.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MTerrainTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Desc));
        FEditorModeDesc Mode;
        Mode.Id = MTerrainMode::ModeId;
        Mode.Name = "Terrain";
        Mode.Description = "Makes ground: sculpts and paints it, and puts hills, roads and water on it.";
        Mode.Icon = "TerrainEditor.Terrain";
        Mode.Panel = MTerrainTool::ToolId;
        Mode.Order = 10;
        Registries.GetRegistry<MEditorModeRegistry>().Register(MoveTemp(Mode));
    }
};

IMPLEMENT_MODULE(MTerrainEditorModule)
